#pragma once
#include "../core/SignalBus.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

// Listens for the beat and the key of the music, for playing without a DAW (or with one that doesn't know the tempo):
//   beat.phase (rises 0..1 over each beat), beat.pulse (1 on the beat, then falls), beat.bpm, beat.confidence
//   key.tonic (C = 0, C# = 1/12 ... B = 11/12), key.minor (0 or 1), key.confidence
//   chroma.C ... chroma.B: how strongly each of the twelve notes sounds right now, in any octave
// Everything runs on the audio thread and never allocates.
class MusicTracker
{
public:
    explicit MusicTracker (SignalBus& b) : bus (b), keyFft (keyOrder)
    {
        sPhase = b.add ("beat.phase");
        sPulse = b.add ("beat.pulse");
        sBpm = b.add ("beat.bpm");
        sBeatConf = b.add ("beat.confidence");
        sTonic = b.add ("key.tonic");
        sMinor = b.add ("key.minor");
        sKeyConf = b.add ("key.confidence");
        for (int i = 0; i < 12; ++i)
            sChroma[(size_t) i] = b.add (juce::String ("chroma.") + noteName (i));
        for (int i = 0; i < keySize; ++i)
            keyWindow[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) keySize);
    }

    static const char* noteName (int pitchClass)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return names[juce::jlimit (0, 11, pitchClass)];
    }

    void prepare (double sr, int hop, int fftSize)
    {
        sampleRate = sr;
        hopsPerFrame = juce::jmax (1, (int) std::lround (sr / hop / 90.0));
        frameRate = sr / hop / hopsPerFrame;
        // An attack is heard as strongest when it has come this far into the analysis window
        latencyFrames = (0.40 * fftSize / hop) / hopsPerFrame - 0.5 * (hopsPerFrame - 1) / hopsPerFrame;
        onsets.fill (0.0f);
        onsetPos = framesHeard = hopCount = 0;
        onsetSum = 0.0f;
        framesToEstimate = (int) (frameRate * 0.5);
        bpm = 120.0;
        beats = 0.0;
        pending = 0.0;
        beatConfidence = 0.0f;
        differentTempo = differentPhase = 0;
        locked = false;

        decimation = juce::jmax (1, (int) std::lround (sr / 6000.0));
        keyRate = sr / decimation;
        for (int i = 0; i < 3; ++i) // sixth-order Butterworth
            lowpass[(size_t) i].set (sr, juce::jmin (2000.0, sr * 0.4), 0.5 / std::cos (juce::MathConstants<double>::pi * (2 * i + 1) / 12.0));
        keyFifo.fill (0.0f);
        keyPos = keyCount = decimationCount = 0;
        now.fill (0.0f);
        heard.fill (0.0f);
        key = -1;
        challenger = -1;
        challengerFor = 0;
        keyConfidence = 0.0f;
        publish();
    }

    // Every sample of the sound under analysis
    void sample (float x) noexcept
    {
        beats += beatsPerSample;
        if (pendingSamples > 0)
        {
            beats += pending;
            --pendingSamples;
        }
        for (auto& f : lowpass)
            x = f.tick (x);
        if (++decimationCount < decimation)
            return;
        decimationCount = 0;
        keyFifo[(size_t) keyPos] = x;
        keyPos = (keyPos + 1) & (keySize - 1);
        if (++keyCount >= keySize / 4)
        {
            keyCount = 0;
            listenForKey();
        }
    }

    // After every spectrum: how much louder the sixteen bands got
    void onset (float strength) noexcept
    {
        onsetSum += strength;
        if (++hopCount < hopsPerFrame)
            return;
        hopCount = 0;
        onsets[(size_t) onsetPos] = onsetSum;
        onsetSum = 0.0f;
        onsetPos = (onsetPos + 1) % maxFrames;
        ++framesHeard;
        if (--framesToEstimate <= 0)
        {
            framesToEstimate = (int) (frameRate * 0.5);
            listenForBeat();
        }
    }

    // Once per block
    void publish() noexcept
    {
        beatsPerSample = sampleRate > 0.0 ? bpm / 60.0 / sampleRate : 0.0;
        const float phase = (float) (beats - std::floor (beats));
        bus.set (sPhase, phase);
        bus.set (sPulse, locked ? std::exp (-phase * 6.0f) : 0.0f);
        bus.set (sBpm, (float) bpm);
        bus.set (sBeatConf, beatConfidence);
        bus.set (sTonic, key >= 0 ? (float) (key % 12) / 12.0f : 0.0f);
        bus.set (sMinor, key >= 12 ? 1.0f : 0.0f);
        bus.set (sKeyConf, keyConfidence);
        for (int i = 0; i < 12; ++i)
            bus.set (sChroma[(size_t) i], now[(size_t) i]);
        heardBeat.store (locked, std::memory_order_relaxed);
        heardKey.store (key, std::memory_order_relaxed);
    }

    // The tempo and the count of beats so far; only when a steady beat is heard. Audio thread.
    bool hasBeat() const noexcept { return locked; }
    double getBpm() const noexcept { return bpm; }
    double getBeats() const noexcept { return beats; }

    // For the window
    std::atomic<bool> heardBeat { false };
    std::atomic<int> heardKey { -1 }; // 0-11 major, 12-23 minor, -1 not known yet

private:
    static constexpr int maxFrames = 1024; // about ten seconds
    static constexpr int keyOrder = 12, keySize = 1 << keyOrder;

    struct Lowpass
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void set (double fs, double f, double q)
        {
            const double w = juce::MathConstants<double>::twoPi * f / fs, c = std::cos (w), alpha = std::sin (w) / (2.0 * q), a0 = 1.0 + alpha;
            b1 = (float) ((1.0 - c) / a0);
            b0 = b2 = 0.5f * b1;
            a1 = (float) (-2.0 * c / a0);
            a2 = (float) ((1.0 - alpha) / a0);
            z1 = z2 = 0.0f;
        }
        float tick (float x) noexcept
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    //==============================================================================================
    void listenForBeat() noexcept
    {
        const int window = juce::jmin (maxFrames, (int) (frameRate * 9.0));
        const int n = juce::jmin (window, framesHeard);
        if (n < (int) (frameRate * 3.0))
            return;

        // Oldest first, without the slow changes in loudness
        std::array<float, maxFrames> o;
        const int smoothing = juce::jmax (1, (int) (frameRate * 0.5));
        const auto at = [&] (int i) { return onsets[(size_t) ((onsetPos - n + i + 2 * maxFrames) % maxFrames)]; };
        double run = 0.0, energy = 0.0;
        int first = 0, last = -1;
        for (int i = 0; i < n; ++i)
        {
            while (last < juce::jmin (n - 1, i + smoothing)) run += at (++last);
            while (first < i - smoothing) run -= at (first++);
            o[(size_t) i] = juce::jmax (0.0f, at (i) - (float) (run / (last - first + 1)));
            energy += (double) o[(size_t) i] * o[(size_t) i];
        }
        double mean = 0.0;
        for (int i = 0; i < n; ++i) mean += o[(size_t) i];
        mean /= n;
        const double variance = energy / n - mean * mean;

        float found = 0.0f;
        if (variance > 1.0e-7)
        {
            // How well the attacks line up with themselves, some time later
            const int maxLag = juce::jmin (n - (int) frameRate, (int) (frameRate * 5.0));
            std::array<float, maxFrames> r {};
            for (int lag = 0; lag <= maxLag; ++lag)
            {
                double sum = 0.0;
                for (int i = lag; i < n; ++i)
                    sum += (double) o[(size_t) i] * o[(size_t) (i - lag)];
                r[(size_t) lag] = (float) ((sum / (n - lag) - mean * mean) / variance);
            }
            const auto readR = [&] (double lag)
            {
                const int i = (int) lag;
                const float f = (float) (lag - i);
                return i < maxLag ? r[(size_t) i] + (r[(size_t) i + 1] - r[(size_t) i]) * f : 0.0f;
            };
            const auto match = [&] (double tempo, int multiples)
            {
                const double period = frameRate * 60.0 / tempo;
                float sum = 0.0f;
                int count = 0;
                for (int k = 1; k <= multiples && period * k < maxLag; ++k, ++count)
                    sum += readR (period * k);
                return count > 0 ? sum / (float) count : 0.0f;
            };
            double best = 0.0;
            float bestScore = -1.0f;
            for (double t = 60.0; t <= 200.0; t *= 1.004)
            {
                const double octaves = std::log2 (t / 120.0);
                const float score = match (t, 4) * (float) std::exp (-0.5 * octaves * octaves / (0.7 * 0.7));
                if (score > bestScore) { bestScore = score; best = t; }
            }
            double fine = best;
            float fineScore = -1.0f;
            for (double t = best * 0.985; t <= best * 1.015; t *= 1.0005)
                if (const float score = match (t, 64); score > fineScore) { fineScore = score; fine = t; }
            // The slow shimmer of a held chord repeats as well, but it has no attacks to speak of
            const float attacks = juce::jlimit (0.0f, 1.0f, ((float) std::sqrt (variance) - 0.06f) / 0.06f);
            found = attacks * juce::jlimit (0.0f, 1.0f, (match (fine, 4) - 0.08f) / 0.42f);

            if (found > 0.2f)
            {
                if (! locked && beatConfidence < 0.2f) bpm = fine;
                else if (std::abs (fine / bpm - 1.0) < 0.03) { bpm += (fine - bpm) * 0.35; differentTempo = 0; }
                else if (++differentTempo >= 4)              { bpm = fine; differentTempo = 0; }

                if (differentTempo == 0)
                    findPhase (o.data(), n);
            }
        }
        beatConfidence += (found - beatConfidence) * (found > beatConfidence ? 0.5f : 0.2f);
        if (beatConfidence > 0.4f) locked = true;
        else if (beatConfidence < 0.15f) locked = false;
        beatsPerSample = bpm / 60.0 / sampleRate;
    }

    // Where the beats fall, from the newest attacks backwards
    void findPhase (const float* o, int n) noexcept
    {
        const double period = frameRate * 60.0 / bpm;
        const int steps = 48;
        std::array<float, steps> score {};
        int best = 0;
        for (int s = 0; s < steps; ++s)
        {
            double at = n - 1 - period * s / steps;
            for (float weight = 1.0f; at > 1.0; at -= period, weight *= 0.9f)
            {
                const int i = (int) at;
                const float f = (float) (at - i);
                score[(size_t) s] += weight * (o[i] + (i + 1 < n ? (o[i + 1] - o[i]) * f : 0.0f));
            }
            if (score[(size_t) s] > score[(size_t) best]) best = s;
        }
        const float before = score[(size_t) ((best + steps - 1) % steps)], after = score[(size_t) ((best + 1) % steps)];
        const float bend = before - 2.0f * score[(size_t) best] + after;
        const double peak = best + (bend < -1.0e-6f ? 0.5 * (before - after) / bend : 0.0);

        const double measured = peak / steps + latencyFrames / period; // beats since the last one
        double error = measured - beats;
        error -= std::round (error);
        const bool sure = std::abs (error) < 0.2;
        differentPhase = sure ? 0 : differentPhase + 1;
        if (sure)
        {
            // Glide there, always forwards
            pendingSamples = (int) (sampleRate * 0.4);
            pending = error * 0.6 / pendingSamples;
        }
        else if (! locked || differentPhase >= 4)
        {
            beats += error < 0.0 ? error + 1.0 : error;
            pendingSamples = 0;
            differentPhase = 0;
        }
    }

    //==============================================================================================
    void listenForKey() noexcept
    {
        for (int i = 0; i < keySize; ++i)
            keyData[(size_t) i] = keyFifo[(size_t) ((keyPos + i) & (keySize - 1))] * keyWindow[(size_t) i];
        std::fill (keyData.begin() + keySize, keyData.end(), 0.0f);
        keyFft.performFrequencyOnlyForwardTransform (keyData.data());

        const double binHz = keyRate / keySize;
        const int lo = juce::jmax (2, (int) (60.0 / binHz)), hi = juce::jmin (keySize / 2 - 2, (int) (1800.0 / binHz));
        float loudest = 0.0f;
        for (int k = lo; k < hi; ++k)
            loudest = juce::jmax (loudest, keyData[(size_t) k]);

        std::array<float, 12> chroma {};
        const bool audible = loudest > 0.0005f * keySize * 0.25f;
        if (audible)
        {
            const float limit = loudest * 0.03f;
            for (int k = lo; k < hi; ++k)
            {
                const float m = keyData[(size_t) k], l = keyData[(size_t) k - 1], r = keyData[(size_t) k + 1];
                if (m < limit || m < l || m <= r)
                    continue;
                const double f = (k + 0.5 * (l - r) / (l - 2.0f * m + r)) * binHz;
                const double pitch = 69.0 + 12.0 * std::log2 (f / 440.0);
                const double nearest = std::round (pitch);
                float weight = std::sqrt (m / loudest) * (float) (1.0 - 1.6 * std::abs (pitch - nearest));
                // The third and fifth harmonics of a lower note would pass for a fifth and a major third
                for (int h : { 3, 5 })
                {
                    const int root = (int) std::lround ((double) k / h);
                    if (root >= lo / 2 && root > 2 && juce::jmax (keyData[(size_t) root - 1], keyData[(size_t) root], keyData[(size_t) root + 1]) > m)
                        weight *= 0.25f;
                }
                chroma[(size_t) (((int) nearest % 12 + 12) % 12)] += juce::jmax (0.0f, weight);
            }
        }

        const float top = juce::jmax (1.0e-6f, *std::max_element (chroma.begin(), chroma.end()));
        const float step = (float) (keySize / 4 / keyRate); // seconds
        const float quick = 1.0f - std::exp (-step / 0.25f), slow = 1.0f - std::exp (-step / 14.0f);
        for (size_t i = 0; i < 12; ++i)
        {
            const float v = audible ? chroma[i] / top : 0.0f;
            now[i] += (v - now[i]) * quick;
            if (audible)
                heard[i] += (v - heard[i]) * slow;
        }
        if (audible)
            decideKey (step);
    }

    void decideKey (float step) noexcept
    {
        // How often each note of the scale turns up in pieces in a major and in a minor key
        // (Albrecht & Shanahan, 2013)
        static constexpr float profiles[2][12] = {
            { 0.238f, 0.006f, 0.111f, 0.006f, 0.137f, 0.094f, 0.016f, 0.214f, 0.009f, 0.080f, 0.008f, 0.081f },
            { 0.220f, 0.006f, 0.104f, 0.123f, 0.019f, 0.103f, 0.012f, 0.214f, 0.062f, 0.022f, 0.061f, 0.052f } };

        float mean = 0.0f;
        for (float v : heard) mean += v / 12.0f;
        float energy = 0.0f;
        for (float v : heard) energy += (v - mean) * (v - mean);
        if (energy < 1.0e-6f)
            return;

        std::array<float, 24> score {};
        int best = 0;
        for (int k = 0; k < 24; ++k)
        {
            const auto& p = profiles[k / 12];
            float sum = 0.0f, size = 0.0f;
            for (int i = 0; i < 12; ++i)
            {
                const float q = p[i] - 1.0f / 12.0f;
                sum += q * (heard[(size_t) ((i + k) % 12)] - mean);
                size += q * q;
            }
            score[(size_t) k] = sum / std::sqrt (size * energy);
            if (score[(size_t) k] > score[(size_t) best]) best = k;
        }
        const float current = key >= 0 ? score[(size_t) key] : 0.0f;
        keyConfidence = juce::jlimit (0.0f, 1.0f, (current - 0.4f) / 0.5f);

        // Change only for something clearly better, and only after a while
        if (best == key || score[(size_t) best] < juce::jmax (0.55f, current + 0.04f))
        {
            challenger = -1;
            return;
        }
        if (best != challenger)
        {
            challenger = best;
            challengerFor = 0.0f;
        }
        challengerFor += step;
        if (challengerFor > (key < 0 ? 1.5f : 3.0f))
        {
            key = best;
            challenger = -1;
        }
    }

    //==============================================================================================
    SignalBus& bus;
    int sPhase, sPulse, sBpm, sBeatConf, sTonic, sMinor, sKeyConf;
    std::array<int, 12> sChroma {};
    double sampleRate = 0.0;

    // Beat
    std::array<float, maxFrames> onsets {};
    int onsetPos = 0, framesHeard = 0, hopsPerFrame = 1, hopCount = 0, framesToEstimate = 0;
    float onsetSum = 0.0f, beatConfidence = 0.0f;
    double frameRate = 90.0, latencyFrames = 0.0;
    double bpm = 120.0, beats = 0.0, beatsPerSample = 0.0, pending = 0.0;
    int pendingSamples = 0, differentTempo = 0, differentPhase = 0;
    bool locked = false;

    // Key
    juce::dsp::FFT keyFft;
    std::array<Lowpass, 3> lowpass;
    std::array<float, keySize> keyFifo {}, keyWindow {};
    std::array<float, 2 * keySize> keyData {};
    int decimation = 8, decimationCount = 0, keyPos = 0, keyCount = 0;
    double keyRate = 6000.0;
    std::array<float, 12> now {}, heard {};
    int key = -1, challenger = -1;
    float challengerFor = 0.0f, keyConfidence = 0.0f;
};
