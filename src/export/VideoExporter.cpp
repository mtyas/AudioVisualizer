#include "VideoExporter.h"

using namespace juce::gl;

VideoExporter::VideoExporter (const juce::var& look, bool programChanges, bool followMusic, std::unique_ptr<PerformanceSource> s, const juce::File& file, const VideoSettings& v)
    : source (std::move (s)), settings (v), renderer (engine, context)
{
    engine.loadFullState (look);
    engine.programChanges = programChanges;
    engine.followMusic = followMusic;
    engine.modulation.setSeed (1);
    engine.analyzer.prepare (source->getSampleRate());
    engine.midi.prepare (source->getSampleRate());
    totalFrames = (int) std::ceil ((double) source->getLength() / source->getSampleRate() * settings.fps);
    pixels.resize ((size_t) settings.width * (size_t) settings.height * 4);
    renderer.setOffline (settings.width, settings.height, 1.0 / settings.fps, settings.transparent);

    writer = VideoWriter::create (file, settings, error);
    if (writer == nullptr)
    {
        finished = true;
        return;
    }
    context.setOpenGLVersionRequired (juce::OpenGLContext::openGL3_2);
    context.setRenderer (this);
    context.setContinuousRepainting (true);
    context.setComponentPaintingEnabled (false);
    context.attachTo (*this);
}

VideoExporter::~VideoExporter()
{
    finished = true;
    {
        const juce::ScopedLock sl (errorLock);
        if (writer != nullptr)
            writer->abort();
    }
    context.detach();
}

void VideoExporter::newOpenGLContextCreated()
{
    context.setSwapInterval (0);
    renderer.newOpenGLContextCreated();
}

void VideoExporter::end (const juce::String& message)
{
    {
        const juce::ScopedLock sl (errorLock);
        error = message;
        writer.reset();
    }
    finished = true;
}

void VideoExporter::renderOpenGL()
{
    GLint viewport[4];
    glGetIntegerv (GL_VIEWPORT, viewport);
    const auto start = juce::Time::getMillisecondCounterHiRes();

    // The video layer loads its file in the background
    if (! finished && engine.videoDecoder.getLoadedPath().isNotEmpty() && ! engine.videoDecoder.isLoaded())
    {
        if (waitedForVideoSince == 0.0) waitedForVideoSince = start;
        if (start - waitedForVideoSince < 15000.0)
        {
            glClearColor (0, 0, 0, 1);
            glClear (GL_COLOR_BUFFER_BIT);
            return;
        }
    }

    while (! finished && juce::Time::getMillisecondCounterHiRes() - start < 100.0)
    {
        if (frame < totalFrames)
        {
            renderFrame();
            progress = (float) frame / (float) juce::jmax (1, totalFrames);
        }
        else if (writer->finish())
            end ({});
        else
            end (writer->getError());
    }
    renderer.drawOutput (viewport[0], viewport[1], viewport[2], viewport[3]);
}

bool VideoExporter::readAhead()
{
    const auto endOfFrame = [this] (int f)
    {
        return juce::jmin (source->getLength(), (juce::int64) std::llround ((double) (f + 1) / settings.fps * source->getSampleRate()));
    };
    for (int f = blocks.empty() ? frame : blocks.back().frame; f < juce::jmin (totalFrames, frame + settings.fps * 3 / 2); ++f)
        while (samplesRead < endOfFrame (f))
        {
            // The same small steps as in a host
            const int n = (int) juce::jmin (endOfFrame (f) - samplesRead, (juce::int64) Recording::kGrid - samplesRead % Recording::kGrid);
            auto& b = blocks.emplace_back();
            b.frame = f;
            b.audio.setSize (4, n);
            source->read (samplesRead, n, b.audio, b.midi, b.host);
            if (! writer->writeAudio (b.audio.getReadPointer (0), b.audio.getReadPointer (1), n))
                return false;
            samplesRead += n;
            if (samplesRead >= source->getLength())
                writer->allAudioWritten();
        }
    return true;
}

void VideoExporter::renderFrame()
{
    if (! readAhead())
        return end (writer->getError());

    // The sound of this frame first
    for (; ! blocks.empty() && blocks.front().frame <= frame; blocks.pop_front())
    {
        const auto& [audio, midi, host, blockFrame] = blocks.front();
        const int n = audio.getNumSamples();
        const auto* s1 = source->hasSidechain (0) ? audio.getReadPointer (2) : nullptr;
        const auto* s2 = source->hasSidechain (1) ? audio.getReadPointer (3) : nullptr;
        engine.analyzer.process (audio.getReadPointer (0), audio.getReadPointer (1), s1, s1, s2, s2, n);
        engine.midi.process (midi, n);
        engine.readProgramChanges (midi);
        if (const int program = engine.requestedPreset.exchange (-1); juce::isPositiveAndBelow (program, engine.presets.getPresets().size()))
            engine.loadFullState (engine.presets.getPresets()[(size_t) program].stateData);
        engine.setHost (host.bpm, host.ppq, host.playing);
        if (host.hasMacros)
            for (size_t i = 0; i < host.macros.size(); ++i)
                engine.modulation.macros[i] = host.macros[i];
        juce::ignoreUnused (blockFrame);
    }

    renderer.renderOpenGL();
    renderer.readOutput (pixels.data()); // the bottom row comes first
    const auto stride = (std::ptrdiff_t) settings.width * 4;
    if (! writer->writeFrame (pixels.data() + stride * (settings.height - 1), -stride))
        return end (writer->getError());
    ++frame;
}
