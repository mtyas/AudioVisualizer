#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

// Everything the visuals react to, sample by sample, so that a video can be rendered from it later at any size.

struct HostInfo
{
    double ppq = 0.0;
    float bpm = 120.0f;
    bool playing = false;
    bool hasMacros = false;
    std::array<float, 8> macros {};
};

class PerformanceSource
{
public:
    virtual ~PerformanceSource() = default;
    virtual double getSampleRate() const = 0;
    virtual juce::int64 getLength() const = 0;
    // Fills channels 0/1 (main left/right) and 2/3 (sidechain 1/2, mono). n is at most 512.
    virtual void read (juce::int64 start, int n, juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi, HostInfo& host) = 0;
    virtual bool hasSidechain (int) const { return false; }
};

// An audio file, played at a fixed tempo
class AudioFileSource final : public PerformanceSource
{
public:
    static std::unique_ptr<AudioFileSource> open (const juce::File& file, float bpm)
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (file));
        if (r == nullptr || r->lengthInSamples <= 0 || r->sampleRate <= 0.0)
            return {};
        return std::unique_ptr<AudioFileSource> (new AudioFileSource (std::move (r), bpm));
    }

    double getSampleRate() const override { return reader->sampleRate; }
    juce::int64 getLength() const override { return reader->lengthInSamples; }

    void read (juce::int64 start, int n, juce::AudioBuffer<float>& audio, juce::MidiBuffer&, HostInfo& host) override
    {
        audio.clear();
        reader->read (&audio, 0, n, start, true, true);
        host.bpm = bpm;
        host.ppq = (double) start / reader->sampleRate * bpm / 60.0;
        host.playing = true;
    }

private:
    AudioFileSource (std::unique_ptr<juce::AudioFormatReader> r, float tempo) : reader (std::move (r)), bpm (tempo) {}
    std::unique_ptr<juce::AudioFormatReader> reader;
    const float bpm;
};

// What the host sent while the recorder was on: audio, sidechains, MIDI, song position and macros
class Recording final
{
public:
    static constexpr int kGrid = 512, kChunk = kGrid * 480; // about 5 seconds
    static constexpr int kMaxMidi = 8192;

    struct Midi { int position = 0; juce::uint8 data[3] {}; };
    struct Chunk
    {
        explicit Chunk (int numChannels) : audio (numChannels, kChunk), midi ((size_t) kMaxMidi), host ((size_t) (kChunk / kGrid)) { audio.clear(); }
        juce::AudioBuffer<float> audio;
        std::vector<Midi> midi;
        std::vector<HostInfo> host;
        int numMidi = 0;
    };

    Recording (double rate, bool withSidechains, int maxChunks)
        : sampleRate (rate), sidechains (withSidechains), limit (maxChunks)
    {
        chunks.reserve ((size_t) limit); // so that adding one never moves the others
        addChunk();
        addChunk();
    }

    // Message thread: keeps memory ready ahead of the audio thread
    void prepareAhead()
    {
        while (ready.load() < limit && (juce::int64) (ready.load() - 1) * kChunk < length.load() + kChunk)
            addChunk();
    }

    // Audio thread. Returns false when the recording is full. The visuals only use the sidechains in mono.
    bool append (const float* const* channels, const juce::MidiBuffer& midi, int n, HostInfo host)
    {
        const auto start = length.load (std::memory_order_relaxed);
        if (start + n > (juce::int64) ready.load (std::memory_order_acquire) * kChunk)
            return false;

        const auto startPpq = host.ppq;
        for (auto g = (start + kGrid - 1) / kGrid; g * kGrid < start + n; ++g)
        {
            host.ppq = startPpq + (double) (g * kGrid - start) / sampleRate * host.bpm / 60.0;
            chunkAt (g * kGrid).host[(size_t) (g % (kChunk / kGrid))] = host;
        }
        for (int done = 0; done < n;)
        {
            auto& c = chunkAt (start + done);
            const int offset = (int) ((start + done) % kChunk), count = juce::jmin (n - done, kChunk - offset);
            for (int ch = 0; ch < 2; ++ch)
                if (channels[ch] != nullptr)
                    c.audio.copyFrom (ch, offset, channels[ch] + done, count);
            for (int sc = 0; sidechains && sc < 2; ++sc)
                if (const auto *l = channels[2 + 2 * sc], *r = channels[3 + 2 * sc]; l != nullptr && r != nullptr)
                {
                    c.audio.copyFrom (2 + sc, offset, l + done, count, 0.5f);
                    c.audio.addFrom (2 + sc, offset, r + done, count, 0.5f);
                }
            done += count;
        }
        for (const auto meta : midi)
        {
            const auto at = start + juce::jlimit (0, n - 1, meta.samplePosition);
            auto& c = chunkAt (at);
            if (meta.numBytes > 3 || c.numMidi >= kMaxMidi)
                continue;
            auto& m = c.midi[(size_t) c.numMidi++];
            m.position = (int) (at % kChunk);
            std::copy (meta.data, meta.data + meta.numBytes, m.data);
        }
        length.store (start + n, std::memory_order_release);
        return true;
    }

    const double sampleRate;
    const bool sidechains;
    juce::int64 getLength() const noexcept { return length.load (std::memory_order_acquire); }
    const Chunk& getChunk (juce::int64 sample) const { return *chunks[(size_t) (sample / kChunk)]; }

private:
    Chunk& chunkAt (juce::int64 sample) { return *chunks[(size_t) (sample / kChunk)]; }
    void addChunk()
    {
        chunks.push_back (std::make_unique<Chunk> (sidechains ? 4 : 2));
        ready.store ((int) chunks.size(), std::memory_order_release);
    }

    const int limit;
    std::vector<std::unique_ptr<Chunk>> chunks;
    std::atomic<int> ready { 0 };
    std::atomic<juce::int64> length { 0 };
};

class RecordingSource final : public PerformanceSource
{
public:
    explicit RecordingSource (std::shared_ptr<const Recording> r) : recording (std::move (r)), length (recording->getLength()) {}
    double getSampleRate() const override { return recording->sampleRate; }
    juce::int64 getLength() const override { return length; }
    bool hasSidechain (int) const override { return recording->sidechains; }

    void read (juce::int64 start, int n, juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi, HostInfo& host) override
    {
        audio.clear();
        n = (int) juce::jlimit ((juce::int64) 0, (juce::int64) n, length - start);
        for (int done = 0; done < n;)
        {
            const auto at = start + done;
            const auto& c = recording->getChunk (at);
            const int offset = (int) (at % Recording::kChunk), count = juce::jmin (n - done, Recording::kChunk - offset);
            for (int ch = 0; ch < juce::jmin (audio.getNumChannels(), c.audio.getNumChannels()); ++ch)
                audio.copyFrom (ch, done, c.audio, ch, offset, count);
            // The events are in time order
            const auto end = c.midi.begin() + c.numMidi;
            for (auto m = std::lower_bound (c.midi.begin(), end, offset, [] (const auto& e, int p) { return e.position < p; });
                 m != end && m->position < offset + count; ++m)
                midi.addEvent (m->data, 3, done + m->position - offset);
            done += count;
        }
        if (start < length)
        {
            host = recording->getChunk (start).host[(size_t) ((start % Recording::kChunk) / Recording::kGrid)];
            host.ppq += (double) (start % Recording::kGrid) / recording->sampleRate * host.bpm / 60.0;
        }
    }

private:
    std::shared_ptr<const Recording> recording;
    const juce::int64 length;
};

class PerformanceRecorder final : private juce::Timer
{
public:
    static constexpr int kMaxMinutes = 10;

    // Message thread
    void start (double sampleRate, bool withSidechains)
    {
        if (sampleRate <= 0.0)
            return;
        auto fresh = std::make_shared<Recording> (sampleRate, withSidechains, (int) (sampleRate * 60.0 * kMaxMinutes / Recording::kChunk) + 1);
        {
            const juce::SpinLock::ScopedLockType sl (lock);
            std::swap (current, fresh);
        }
        recording = true;
        startTimer (200);
    }
    void stop()
    {
        recording = false;
        const juce::SpinLock::ScopedLockType sl (lock); // the audio thread has finished its last block
        stopTimer();
    }
    bool isRecording() const noexcept { return recording.load(); }
    std::shared_ptr<const Recording> get() const { return current; }
    double getSeconds() const { return current != nullptr ? (double) current->getLength() / current->sampleRate : 0.0; }

    // Audio thread. channels: left and right of the main input and the two sidechains (null if not connected)
    void process (const float* const* channels, const juce::MidiBuffer& midi, int n, const HostInfo& host, double sampleRate) noexcept
    {
        if (! recording.load (std::memory_order_relaxed))
            return;
        const juce::SpinLock::ScopedTryLockType sl (lock);
        if (sl.isLocked() && current != nullptr)
            if (current->sampleRate != sampleRate || ! current->append (channels, midi, n, host))
                recording = false;
    }

private:
    void timerCallback() override { if (current != nullptr) current->prepareAhead(); }
    juce::SpinLock lock;
    std::shared_ptr<Recording> current;
    std::atomic<bool> recording { false };
};
