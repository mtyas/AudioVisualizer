#pragma once
#include "PluginProcessor.h"
#include <future>

// The beat and the key, heard in made-up music
struct MusicTests
{
    std::function<void (bool, const juce::String&)> check;

    struct Song
    {
        double bpm = 120.0;
        int tonic = 0;
        bool minor = false, drums = true, chords = true;
        float noise = 0.0f;
    };

    static std::vector<float> make (const Song& song, double sampleRate, double seconds, double firstBeat = 0.13)
    {
        std::vector<float> out ((size_t) (sampleRate * seconds));
        juce::Random random (7);
        const double beat = 60.0 / song.bpm;
        // I V vi IV, or i iv V i
        static const int major[4][3] = { { 0, 4, 7 }, { 7, 11, 14 }, { 9, 12, 16 }, { 5, 9, 12 } };
        static const int minor[4][3] = { { 0, 3, 7 }, { 5, 8, 12 }, { 7, 11, 14 }, { 0, 3, 7 } };
        for (size_t i = 0; i < out.size(); ++i)
        {
            const double t = (double) i / sampleRate - firstBeat, b = t / beat;
            double v = song.noise * (random.nextDouble() * 2.0 - 1.0);
            if (song.drums && b >= 0.0)
            {
                const double inBeat = (b - std::floor (b)) * beat, inHalf = std::fmod (b, 0.5) * beat;
                const bool backbeat = ((int) std::floor (b) & 1) != 0;
                v += 0.5 * std::sin (juce::MathConstants<double>::twoPi * (50.0 * inBeat + 4.0 * (1.0 - std::exp (-inBeat * 30.0)))) * std::exp (-inBeat * 12.0);
                if (backbeat) v += 0.25 * (random.nextDouble() * 2.0 - 1.0) * std::exp (-inBeat * 18.0);
                v += 0.08 * (random.nextDouble() * 2.0 - 1.0) * std::exp (-inHalf * 60.0);
            }
            if (song.chords)
            {
                const int bar = (int) std::floor (juce::jmax (0.0, b) / 4.0) & 3;
                for (int n = 0; n < 4; ++n)
                {
                    const int note = 48 + song.tonic + (n == 3 ? -12 : 0) + (song.minor ? minor : major)[bar][n % 3];
                    const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
                    for (int h = 1; h <= 6; ++h)
                        v += 0.05 / h * std::sin (juce::MathConstants<double>::twoPi * f * h * t);
                }
            }
            out[i] = (float) v;
        }
        return out;
    }

    static void play (Analyzer& a, const std::vector<float>& x, int block = 256)
    {
        for (size_t i = 0; i < x.size(); i += (size_t) block)
            a.process (x.data() + i, nullptr, nullptr, nullptr, nullptr, nullptr, (int) juce::jmin ((size_t) block, x.size() - i));
    }

    struct Ear
    {
        explicit Ear (double rate) { analyzer.prepare (rate); }
        SignalBus bus;
        Analyzer analyzer { bus };
    };
    struct Result { bool ok; juce::String what; };

    void run() const
    {
        auto engine = std::make_unique<Engine>();
        auto& music = engine->analyzer.music;

        std::vector<std::future<Result>> tempos;
        for (const double rate : { 44100.0, 48000.0, 96000.0 })
            for (const double bpm : { 82.0, 100.0, 124.5, 140.0 })
            {
                Song song;
                song.bpm = bpm;
                tempos.push_back (std::async (std::launch::async, [song, rate, bpm]
                {
                    Ear ear (rate);
                    play (ear.analyzer, make (song, rate, 16.0));
                    const auto& heard = ear.analyzer.music;
                    double late = heard.getBeats() - (16.0 - 0.13) * bpm / 60.0;
                    late = (late - std::round (late)) * 60000.0 / bpm;
                    return Result { heard.hasBeat() && std::abs (heard.getBpm() / bpm - 1.0) < 0.004 && std::abs (late) < 25.0,
                                    juce::String (bpm) + " BPM at " + juce::String (rate / 1000.0) + " kHz: heard " + juce::String (heard.getBpm(), 2)
                                        + ", beats " + juce::String (-late, 1) + " ms late" };
                }));
            }
        for (auto& t : tempos)
        {
            const auto result = t.get();
            check (result.ok, result.what);
        }

        // The beat goes on through a change of tempo, and never runs backwards
        {
            Song song;
            engine->analyzer.prepare (48000.0);
            play (engine->analyzer, make (song, 48000.0, 12.0));
            song.bpm = 97.0;
            const auto x = make (song, 48000.0, 20.0);
            double before = music.getBeats();
            bool forwards = true;
            for (size_t i = 0; i + 256 <= x.size(); i += 256)
            {
                engine->analyzer.process (x.data() + i, nullptr, nullptr, nullptr, nullptr, nullptr, 256);
                forwards = forwards && music.getBeats() >= before;
                before = music.getBeats();
            }
            check (std::abs (music.getBpm() - 97.0) < 0.5, "a new tempo is found: " + juce::String (music.getBpm(), 2) + " for 97");
            check (forwards, "beats never run backwards");
        }

        // No beat, no guesses
        {
            Song hiss { 120.0, 0, false, false, false, 0.2f }, pad;
            pad.drums = false;
            pad.bpm = 20.0;
            engine->analyzer.prepare (48000.0);
            play (engine->analyzer, make (hiss, 48000.0, 14.0));
            check (! music.hasBeat(), "noise has no beat");
            check (music.heardKey.load() < 0, "nor a key");
            engine->analyzer.prepare (48000.0);
            play (engine->analyzer, make (pad, 48000.0, 14.0));
            check (! music.hasBeat(), "nor has a slow pad");
            play (engine->analyzer, make (Song(), 48000.0, 12.0));
            const bool heard = music.hasBeat();
            play (engine->analyzer, std::vector<float> (48000 * 14));
            check (heard && ! music.hasBeat(), "the beat is let go when the music stops");
            const float phase = engine->bus.get (engine->bus.find ("beat.phase"));
            check (phase >= 0.0f && phase <= 1.0f && std::isfinite (phase), "and everything stays in range");
        }

        int right = 0;
        juce::String wrong;
        std::vector<std::future<int>> keys;
        for (int k = 0; k < 24; ++k)
            keys.push_back (std::async (std::launch::async, [k]
            {
                const double rate = k % 3 == 0 ? 44100.0 : 48000.0;
                Ear ear (rate);
                play (ear.analyzer, make ({ 120.0, k % 12, k >= 12, (k & 1) != 0, true, 0.002f }, rate, 18.0));
                return ear.analyzer.music.heardKey.load();
            }));
        for (int k = 0; k < 24; ++k)
        {
            const int heard = keys[(size_t) k].get();
            if (heard == k) ++right;
            else wrong << " " << k << "->" << heard;
        }
        check (right == 24, "all 24 keys are told apart" + wrong);

        // A single note shows up as itself
        {
            engine->analyzer.prepare (48000.0);
            std::vector<float> a (48000 * 2);
            for (size_t i = 0; i < a.size(); ++i)
                a[i] = 0.2f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * (double) i / 48000.0);
            play (engine->analyzer, a);
            float others = 0.0f;
            for (int i = 0; i < 12; ++i)
                if (i != 9) others = juce::jmax (others, engine->bus.get (engine->bus.find (juce::String ("chroma.") + MusicTracker::noteName (i))));
            check (engine->bus.get (engine->bus.find ("chroma.A")) > 0.95f && others < 0.05f, "an A is an A");
        }

        // Clocks follow the music when asked to, and the host again afterwards
        {
            engine->analyzer.prepare (48000.0);
            Song song;
            song.bpm = 132.0;
            play (engine->analyzer, make (song, 48000.0, 14.0));
            const int bpm = engine->sBpm;
            engine->setHost (90.0f, 3.25, false);
            const bool byHost = engine->bus.get (bpm) == 90.0f && engine->modulation.hostPpq.load() < 0.0;
            engine->followMusic = true;
            engine->setHost (90.0f, 3.25, false);
            const bool byEar = std::abs (engine->bus.get (bpm) - 132.0f) < 0.6f && engine->modulation.hostPpq.load() == music.getBeats();
            engine->followMusic = false;
            engine->setHost (90.0f, 3.25, false);
            check (byHost && byEar && engine->bus.get (bpm) == 90.0f && engine->modulation.hostPpq.load() < 0.0, "clocks follow the music when asked to");
        }

        AVProcessor plugin;
        juce::MemoryBlock state;
        plugin.engine.followMusic = true;
        plugin.getStateInformation (state);
        AVProcessor reopened;
        reopened.setStateInformation (state.getData(), (int) state.getSize());
        check (reopened.engine.followMusic.load(), "the project remembers to follow the music");
    }
};
