#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_graphics/juce_graphics.h>
#include <atomic>
#include <memory>

struct VideoSettings
{
    enum Format { H264 = 0, Hevc, ProRes422, ProRes4444, PngSequence };

    int width = 1920, height = 1080, fps = 30;
    Format format = H264;
    bool transparent = false;
    double sampleRate = 48000.0;

    static bool isAvailable (Format f)
    {
       #if JUCE_MAC
        juce::ignoreUnused (f);
        return true;
       #else
        return f == PngSequence;
       #endif
    }
    static bool canBeTransparent (Format f) { return f == ProRes4444 || f == PngSequence; }
    static const char* getExtension (Format f) { return f == PngSequence ? "" : f == H264 || f == Hevc ? ".mp4" : ".mov"; }
};

class VideoWriter
{
public:
    virtual ~VideoWriter() = default;
    // Rows of 8-bit BGRA, colours multiplied by alpha. bytesPerRow is negative if the picture is stored bottom to top.
    virtual bool writeFrame (const juce::uint8* topRow, std::ptrdiff_t bytesPerRow) = 0;
    // Sound may come ahead of the picture; video files need about a second of it (see VideoExporter)
    virtual bool writeAudio (const float* left, const float* right, int numSamples) = 0;
    virtual void allAudioWritten() {} // the picture may go on for a moment
    virtual bool finish() = 0;
    virtual void abort() {} // any thread: stops a call above that is waiting
    virtual juce::String getError() const = 0;

    // Returns null and sets the error if the file can't be made
    static std::unique_ptr<VideoWriter> create (const juce::File&, const VideoSettings&, juce::String& error);
};

#if JUCE_MAC
std::unique_ptr<VideoWriter> createMacVideoWriter (const juce::File&, const VideoSettings&, juce::String& error);
#endif

// A folder of numbered PNG images and a WAV file. Every video editor can open it, and it keeps transparency.
class ImageSequenceWriter final : public VideoWriter
{
public:
    ImageSequenceWriter (const juce::File& f, const VideoSettings& s) : folder (f), settings (s)
    {
        if (! folder.createDirectory())
            return;
        juce::WavAudioFormat wav;
        if (auto stream = folder.getChildFile ("audio.wav").createOutputStream())
        {
            stream->setPosition (0);
            stream->truncate();
            audio.reset (wav.createWriterFor (stream.get(), settings.sampleRate, 2, 24, {}, 0));
            if (audio != nullptr)
                stream.release();
        }
    }
    ~ImageSequenceWriter() override { pool.removeAllJobs (false, -1); }

    bool isOpen() const { return audio != nullptr; }

    bool writeFrame (const juce::uint8* row, std::ptrdiff_t stride) override
    {
        juce::Image image (juce::Image::ARGB, settings.width, settings.height, false, juce::SoftwareImageType());
        {
            const juce::Image::BitmapData d (image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < settings.height; ++y, row += stride)
                for (int x = 0; x < settings.width; ++x)
                {
                    const auto* p = row + x * 4;
                    reinterpret_cast<juce::PixelARGB*> (d.getPixelPointer (x, y))->setARGB (p[3], p[2], p[1], p[0]);
                }
        }
        while (pool.getNumJobs() > pool.getNumThreads() * 2)
            juce::Thread::sleep (2);
        const auto file = folder.getChildFile ("frame_" + juce::String (index++).paddedLeft ('0', 6) + ".png");
        pool.addJob ([this, file, image]
        {
            juce::PNGImageFormat png;
            auto stream = file.createOutputStream();
            if (stream != nullptr)
            {
                stream->setPosition (0);
                stream->truncate();
            }
            if (stream == nullptr || ! png.writeImageToStream (image, *stream) || stream->getStatus().failed())
                failed = true;
        });
        return ! failed;
    }

    bool writeAudio (const float* left, const float* right, int n) override
    {
        const float* channels[] = { left, right };
        return audio->writeFromFloatArrays (channels, 2, n);
    }

    bool finish() override
    {
        while (pool.getNumJobs() > 0)
            juce::Thread::sleep (5);
        audio.reset();
        return ! failed;
    }
    juce::String getError() const override { return "Could not write the images. Is the disk full?"; }

private:
    const juce::File folder;
    const VideoSettings settings;
    std::unique_ptr<juce::AudioFormatWriter> audio;
    std::atomic<bool> failed { false };
    int index = 0;
    juce::ThreadPool pool { juce::jlimit (1, 8, juce::SystemStats::getNumCpus() - 2) };
};

inline std::unique_ptr<VideoWriter> VideoWriter::create (const juce::File& file, const VideoSettings& s, juce::String& error)
{
    if (s.format == VideoSettings::PngSequence)
    {
        auto w = std::make_unique<ImageSequenceWriter> (file, s);
        if (w->isOpen())
            return w;
        error = "Could not write to " + file.getFullPathName();
        return {};
    }
   #if JUCE_MAC
    return createMacVideoWriter (file, s, error);
   #else
    error = "This format needs macOS";
    return {};
   #endif
}
