#pragma once
#include "export/ExportWindow.h"
#include <iostream>
#if JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>
#endif

// Recorder and video export. The rendering parts need a screen, so they only run when asked for:
// --export-images <empty folder> and --export-videos <empty folder>
struct VideoExportTests
{
    std::function<void (bool, const char*)> check;

    // Lets timers and windows work for a moment (the plugin is built without JUCE's own way to do this)
    static void runMessages()
    {
       #if JUCE_MAC
        CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.02, false);
       #endif
    }

    static std::shared_ptr<const Recording> makeRecording (AVProcessor& plugin, double seconds, int blockSize)
    {
        struct Head final : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo p;
                p.setBpm (150.0);
                p.setPpqPosition (samples / 48000.0 * 2.5);
                p.setIsPlaying (true);
                return p;
            }
            double samples = 0.0;
        } head;
        plugin.setPlayHead (&head);
        plugin.setRateAndBufferSizeDetails (48000.0, blockSize);
        plugin.prepareToPlay (48000.0, blockSize);
        plugin.startRecording();
        juce::AudioBuffer<float> audio (plugin.getTotalNumInputChannels(), blockSize);
        for (int at = 0; at < (int) (seconds * 48000.0); at += blockSize)
        {
            juce::MidiBuffer midi;
            for (int i = 0; i < blockSize; ++i)
            {
                const float beat = (float) ((at + i) % 19200) / 48000.0f;
                for (int ch = 0; ch < 2; ++ch)
                    audio.setSample (ch, i, 0.8f * std::exp (-beat * 12.0f) * std::sin (beat * 380.0f) + 0.1f * std::sin ((float) (at + i) * 0.2f * (float) (ch + 1)));
                if ((at + i) % 19200 == 100)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 60 + (at + i) / 19200, 0.7f), i);
            }
            head.samples = at;
            plugin.engine.modulation.macros[2] = (float) at / 480000.0f;
            plugin.processBlock (audio, midi);
        }
        plugin.recorder.stop();
        plugin.setPlayHead (nullptr);
        return plugin.recorder.get();
    }

    void testRecorder()
    {
        AVProcessor plugin;
        const auto recording = makeRecording (plugin, 3.0, 441);
        check (recording != nullptr && recording->getLength() >= 144000 && recording->getLength() < 144000 + 441, "the recorder keeps every sample");
        RecordingSource source (recording);
        juce::AudioBuffer<float> audio (4, 512);
        int notes = 0;
        float worst = 0.0f, worstPpq = 0.0f;
        bool placed = true;
        for (juce::int64 at = 0; at < source.getLength(); at += 512)
        {
            juce::MidiBuffer midi;
            HostInfo host;
            source.read (at, 512, audio, midi, host);
            for (int i = 0; i < 512 && at + i < source.getLength(); ++i)
            {
                const float beat = (float) ((at + i) % 19200) / 48000.0f;
                worst = juce::jmax (worst, std::abs (audio.getSample (0, i) - 0.8f * std::exp (-beat * 12.0f) * std::sin (beat * 380.0f)
                                                                            - 0.1f * std::sin ((float) (at + i) * 0.2f)));
            }
            worstPpq = juce::jmax (worstPpq, (float) std::abs (host.ppq - (double) at / 48000.0 * 2.5));
            for (const auto m : midi)
            {
                ++notes;
                placed = placed && (at + m.samplePosition) % 19200 == 100 && m.getMessage().getNoteNumber() == 60 + (at + m.samplePosition) / 19200;
            }
        }
        check (worst < 1.0e-6f, "the recording plays back exactly");
        check (worstPpq < 1.0e-4f, "the recorded song position is right");
        check (notes == 8 && placed, "recorded notes are where they were played");

        plugin.engine.programChanges = true;
        juce::MidiBuffer change;
        change.addEvent (juce::MidiMessage::programChange (1, 6), 0);
        juce::AudioBuffer<float> silence (plugin.getTotalNumInputChannels(), 64);
        silence.clear();
        plugin.processBlock (silence, change);
        check (plugin.engine.requestedPreset == 6, "a program change asks for a preset");
       #if JUCE_MAC
        for (int i = 0; i < 20 && plugin.engine.presets.getCurrentIndex() != 6; ++i)
            runMessages();
        check (plugin.engine.presets.getCurrentIndex() == 6, "which is then loaded");
       #endif
        juce::MemoryBlock state;
        plugin.getStateInformation (state);
        AVProcessor reopened;
        reopened.setStateInformation (state.getData(), (int) state.getSize());
        check (reopened.engine.programChanges.load(), "the project remembers that program changes pick presets");
    }

    // Returns the seconds it took, or -1
    double render (const juce::var& look, std::unique_ptr<PerformanceSource> source, const juce::File& file, const VideoSettings& settings)
    {
        const auto start = juce::Time::getMillisecondCounterHiRes();
        VideoExporter exporter (look, false, false, std::move (source), file, settings);
        exporter.setSize (160, 90);
        exporter.setTopLeftPosition (0, 0);
        exporter.addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresMouseClicks);
        exporter.setVisible (true);
        while (! exporter.isFinished() && juce::Time::getMillisecondCounterHiRes() - start < 25000.0)
            runMessages();
        if (! exporter.isFinished() || exporter.getError().isNotEmpty())
        {
            std::cout << "  " << file.getFileName() << ": " << exporter.getError() << " at " << exporter.getProgress() << std::endl;
            return -1.0;
        }
        return (juce::Time::getMillisecondCounterHiRes() - start) / 1000.0;
    }

    void testImages (const juce::File& folder)
    {
        AVProcessor plugin;
        const auto recording = makeRecording (plugin, 2.0, 512);
        auto& presets = plugin.engine.presets;
        auto look = [&] (int i) { return presets.getPresets()[(size_t) i].stateData; };
        const auto source = [&] { return std::make_unique<RecordingSource> (recording); };

        VideoSettings s;
        s.width = 640; s.height = 360; s.fps = 30; s.format = VideoSettings::PngSequence;
        const auto a = folder.getChildFile ("first"), b = folder.getChildFile ("second");
        check (render (look (0), source(), a, s) > 0.0 && render (look (0), source(), b, s) > 0.0, "images are made");
        const int expected = (int) std::ceil ((double) recording->getLength() / 48000.0 * 30.0);
        auto images = a.findChildFiles (juce::File::findFiles, false, "*.png");
        images.sort();
        check (images.size() == expected, "one image per frame");
        bool same = true, lit = false, moving = false;
        for (const auto& f : images)
            same = same && f.hasIdenticalContentTo (b.getChildFile (f.getFileName()));
        check (same, "exporting twice gives the same pictures");
        const auto one = juce::ImageFileFormat::loadFrom (images[10]), other = juce::ImageFileFormat::loadFrom (images[40]);
        for (int y = 0; y < one.getHeight(); y += 7)
            for (int x = 0; x < one.getWidth(); x += 7)
            {
                lit = lit || one.getPixelAt (x, y).getBrightness() > 0.3f;
                moving = moving || one.getPixelAt (x, y) != other.getPixelAt (x, y);
            }
        check (lit && moving && one.getWidth() == 640 && one.getHeight() == 360, "the pictures show something that moves");
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> wav (formats.createReaderFor (a.getChildFile ("audio.wav")));
        check (wav != nullptr && wav->lengthInSamples == recording->getLength(), "the sound is complete");

        // A single layer on nothing
        s.transparent = true;
        const auto c = folder.getChildFile ("transparent");
        check (render (oneShape(), source(), c, s) > 0.0, "transparent images are made");
        const auto clear = juce::ImageFileFormat::loadFrom (c.getChildFile ("frame_000030.png"));
        int empty = 0, solid = 0;
        for (int y = 0; y < clear.getHeight(); ++y)
            for (int x = 0; x < clear.getWidth(); ++x)
            {
                empty += clear.getPixelAt (x, y).getAlpha() == 0;
                solid += clear.getPixelAt (x, y).getAlpha() > 240;
            }
        std::cout << "  transparent picture: " << empty << " empty, " << solid << " solid of " << clear.getWidth() * clear.getHeight() << std::endl;
        check (empty > 1000 && solid > 1000, "empty parts are see-through and shapes are not");
    }

    static juce::var oneShape()
    {
        AVProcessor simple;
        auto& v = simple.engine.visual;
        for (int i = 0; i < v.getNumParams(); ++i)
            if (v.getParamInfo (i).id.endsWith (".enabled"))
                v.setBase (i, v.getParamInfo (i).id.startsWith ("scene.") ? 1.0f : 0.0f);
        v.setBase (v.findParam ("post.bloom"), 0.0f); // glow and trails would reach into the empty parts
        v.setBase (v.findParam ("post.feedback"), 0.0f);
        return simple.engine.saveFullState();
    }

    void testVideos (const juce::File& folder)
    {
        juce::ignoreUnused (folder);
       #if JUCE_MAC
        AVProcessor plugin;
        const auto recording = makeRecording (plugin, 2.0, 512);
        const char* names[] = { "h264.mp4", "hevc.mp4", "prores422.mov", "prores4444.mov" };
        for (int f = 0; f < 4; ++f)
        {
            VideoSettings m;
            m.width = f == 0 ? 3840 : 1080; m.height = f == 0 ? 2160 : 1920; m.fps = 60;
            m.format = (VideoSettings::Format) f;
            m.transparent = f == 3;
            const auto file = folder.getChildFile (names[f]);
            const double seconds = render (f == 3 ? oneShape() : plugin.engine.presets.getPresets()[3].stateData, std::make_unique<RecordingSource> (recording), file, m);
            std::cout << "  " << names[f] << ": " << m.width << " x " << m.height << ", 2 s at 60 fps took " << seconds << " s, " << file.getSize() / 1024 << " KB" << std::endl;
            check (seconds > 0.0 && file.getSize() > 10000, names[f]);
        }

        // Video files can be loaded into a layer too
        auto& decoder = plugin.engine.videoDecoder;
        decoder.loadFile (folder.getChildFile (names[0]).getFullPathName());
        for (int i = 0; i < 500 && ! decoder.isLoaded(); ++i)
            juce::Thread::sleep (20);
        std::shared_ptr<const std::vector<uint8_t>> picture;
        int last = -1, w = 0, h = 0;
        check (decoder.fetchFrameAt (0.5, last, picture, w, h) && w == 480 && h == 270 && last == 60
                   && *std::max_element (picture->begin(), picture->end()) == 255, "a video file loads into the video layer");
       #endif
    }
};
