#pragma once
#include "Performance.h"
#include "VideoWriter.h"
#include "../render/Renderer.h"
#include <juce_opengl/juce_opengl.h>
#include <deque>

// Renders a performance to a video, frame by frame and as fast as the computer can, with its own copy of the
// engine: the live picture carries on undisturbed. The component shows the frames as they are made.
class VideoExporter final : public juce::Component, private juce::OpenGLRenderer
{
public:
    VideoExporter (const juce::var& look, bool programChanges, bool followMusic, std::unique_ptr<PerformanceSource>, const juce::File&, const VideoSettings&);
    ~VideoExporter() override;

    float getProgress() const noexcept { return progress.load(); }
    bool isFinished() const noexcept { return finished.load(); }
    juce::String getError() const { const juce::ScopedLock sl (errorLock); return error; } // empty if all went well
    int getNumFrames() const noexcept { return totalFrames; }

private:
    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override { renderer.openGLContextClosing(); }
    void renderFrame();
    void end (const juce::String& message);

    Engine engine;
    std::unique_ptr<PerformanceSource> source;
    const VideoSettings settings;
    std::unique_ptr<VideoWriter> writer;
    juce::OpenGLContext context;
    Renderer renderer;

    int frame = 0, totalFrames = 0;
    // Read (and written to the file) a second and a half before its picture, as video files want it
    struct Block { juce::AudioBuffer<float> audio; juce::MidiBuffer midi; HostInfo host; int frame = 0; };
    std::deque<Block> blocks;
    juce::int64 samplesRead = 0;
    bool readAhead();
    std::vector<juce::uint8> pixels;
    double waitedForVideoSince = 0.0;

    std::atomic<float> progress { 0.0f };
    std::atomic<bool> finished { false };
    juce::CriticalSection errorLock; // also guards deleting the writer
    juce::String error;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VideoExporter)
};
