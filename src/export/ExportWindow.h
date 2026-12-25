#pragma once
#include "VideoExporter.h"
#include "../PluginProcessor.h"
#include "../ui/Theme.h"

// Choose what to render, how, and where to; then watch it being made
class ExportPanel final : public juce::Component, private juce::Timer
{
public:
    explicit ExportPanel (AVProcessor& p) : proc (p)
    {
        sourceBox.addItemList ({ "What I record from the DAW or input", "An audio file" }, 1);
        sourceBox.setSelectedId (1, juce::dontSendNotification);
        sourceBox.onChange = [this] { refresh(); };

        recordBtn.setTooltip ("Records the sound, sidechains, MIDI, song position and macro moves that reach the plugin, up to "
                              + juce::String (PerformanceRecorder::kMaxMinutes) + " minutes. Press it, then play your song.");
        recordBtn.onClick = [this]
        {
            if (proc.recorder.isRecording()) proc.recorder.stop();
            else                             proc.startRecording();
            refresh();
        };
        fileBtn.onClick = [this] { chooseAudio(); };
        tempo.setSliderStyle (juce::Slider::LinearBar);
        tempo.setRange (40.0, 240.0, 0.1);
        tempo.setValue (120.0, juce::dontSendNotification);
        tempo.setTextValueSuffix (" BPM");
        tempo.setTooltip ("The tempo of the audio file, for looks that move with the beat");

        for (const auto& s : sizes())
            sizeBox.addItem (s.name, sizeBox.getNumItems() + 1);
        sizeBox.setSelectedId (1, juce::dontSendNotification);
        for (int f : { 24, 25, 30, 50, 60 })
            fpsBox.addItem (juce::String (f) + " frames per second", f);
        fpsBox.setSelectedId (30, juce::dontSendNotification);

        const char* names[] = { "MP4 (H.264): plays everywhere", "MP4 (HEVC): smaller files", "QuickTime (ProRes 422 HQ): for editing",
                                "QuickTime (ProRes 4444): for editing, can be transparent", "PNG images + WAV: can be transparent" };
        for (int i = 0; i < 5; ++i)
            if (VideoSettings::isAvailable ((VideoSettings::Format) i))
                formatBox.addItem (names[i], i + 1);
        formatBox.setSelectedItemIndex (0, juce::dontSendNotification);
        formatBox.onChange = [this] { refresh(); };
        transparentBtn.setTooltip ("Leaves the empty parts of the picture see-through, so you can lay it over other footage");

        exportBtn.onClick = [this] { if (exporter != nullptr) cancel(); else chooseTarget(); };
        showBtn.onClick = [this] { target.revealToUser(); };

        for (auto* c : std::initializer_list<juce::Component*> { &sourceBox, &recordBtn, &fileBtn, &tempo, &sizeBox, &fpsBox, &formatBox,
                                                                 &transparentBtn, &exportBtn, &showBtn, &info, &message })
            addAndMakeVisible (c);
        info.setColour (juce::Label::textColourId, avtheme::textMuted);
        message.setMinimumHorizontalScale (0.8f);
        setSize (620, 610);
        refresh();
        startTimerHz (10);
    }

    void setAudioFile (const juce::File& f) { audioFile = f; sourceBox.setSelectedId (2, juce::dontSendNotification); refresh(); }
    bool isExporting() const { return exporter != nullptr; }

    void paint (juce::Graphics& g) override
    {
        using namespace avtheme;
        g.fillAll (bgDark);
        g.setFont (font (12.5f));
        g.setColour (textMuted);
        const char* labels[] = { "Sound", nullptr, "Size", "Speed", "Format" };
        for (int i = 0; i < 5; ++i)
            if (labels[i] != nullptr)
                g.drawText (labels[i], 20, 16 + i * 38, 80, 30, juce::Justification::centredLeft);
        const auto p = previewBounds();
        g.setColour (juce::Colours::black);
        g.fillRect (p);
        if (exporter == nullptr)
        {
            g.setColour (textMuted);
            g.drawFittedText ("The video is made frame by frame, so it is smooth at any size, however fast this computer is.\n"
                              "The webcam and mouse movements can't be included.", p.reduced (30), juce::Justification::centred, 5);
        }
        else
        {
            const auto bar = juce::Rectangle<int> (p.getX(), p.getBottom() + 6, p.getWidth(), 6).toFloat();
            g.setColour (bgRaised);
            g.fillRoundedRectangle (bar, 3.0f);
            g.setColour (accentMain);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * exporter->getProgress()), 3.0f);
        }
    }

    void resized() override
    {
        auto row = [this] (int i) { return juce::Rectangle<int> (100, 16 + i * 38, getWidth() - 120, 30); };
        sourceBox.setBounds (row (0));
        auto r = row (1);
        recordBtn.setBounds (r.withWidth (130));
        fileBtn.setBounds (r.removeFromLeft (130));
        r.removeFromLeft (8);
        tempo.setBounds (r.removeFromRight (100));
        info.setBounds (sourceBox.getSelectedId() == 1 ? r.withRight (row (1).getRight()) : r.withTrimmedRight (6));
        sizeBox.setBounds (row (2));
        fpsBox.setBounds (row (3));
        r = row (4);
        transparentBtn.setBounds (r.removeFromRight (120));
        formatBox.setBounds (r.withTrimmedRight (8));
        auto foot = getLocalBounds().reduced (20, 14).removeFromBottom (32);
        exportBtn.setBounds (foot.removeFromRight (120));
        foot.removeFromRight (8);
        showBtn.setBounds (foot.removeFromRight (110));
        message.setBounds (foot.withTrimmedRight (8));
        if (exporter != nullptr)
            exporter->setBounds (previewBounds());
    }

private:
    struct Size { const char* name; int w, h; };
    static const std::vector<Size>& sizes()
    {
        static const std::vector<Size> s {
            { "Full HD (1920 x 1080)", 1920, 1080 }, { "4K (3840 x 2160)", 3840, 2160 }, { "1440p (2560 x 1440)", 2560, 1440 },
            { "720p (1280 x 720)", 1280, 720 }, { "Vertical (1080 x 1920)", 1080, 1920 }, { "Vertical 4K (2160 x 3840)", 2160, 3840 },
            { "Square (1080 x 1080)", 1080, 1080 }, { "Portrait 4:5 (1080 x 1350)", 1080, 1350 } };
        return s;
    }
    juce::Rectangle<int> previewBounds() const { return { 20, 212, getWidth() - 40, getHeight() - 212 - 74 }; }
    VideoSettings::Format format() const { return (VideoSettings::Format) (formatBox.getSelectedId() - 1); }
    static juce::String time (double seconds)
    {
        const int s = (int) seconds;
        return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
    }

    void refresh()
    {
        const bool busy = exporter != nullptr, live = sourceBox.getSelectedId() == 1, recording = proc.recorder.isRecording();
        for (auto* c : std::initializer_list<juce::Component*> { &sourceBox, &recordBtn, &fileBtn, &tempo, &sizeBox, &fpsBox, &formatBox })
            c->setEnabled (! busy);
        recordBtn.setVisible (live);
        fileBtn.setVisible (! live);
        tempo.setVisible (! live);
        recordBtn.setButtonText (recording ? "Stop" : "Record");
        recordBtn.setToggleState (recording, juce::dontSendNotification);
        const double seconds = proc.recorder.getSeconds();
        info.setText (live ? (recording ? "Recording " + time (seconds) : seconds > 0.0 ? time (seconds) + " recorded" : juce::String ("Press Record, then play your song"))
                           : audioFile != juce::File() ? audioFile.getFileName() : juce::String ("WAV, AIFF, FLAC, MP3..."), juce::dontSendNotification);
        transparentBtn.setEnabled (! busy && VideoSettings::canBeTransparent (format()));
        if (! VideoSettings::canBeTransparent (format()))
            transparentBtn.setToggleState (false, juce::dontSendNotification);
        exportBtn.setButtonText (busy ? "Cancel" : "Export...");
        exportBtn.setEnabled (busy || (live ? seconds > 0.0 && ! recording : audioFile != juce::File()));
        showBtn.setVisible (! busy && target != juce::File());
        resized();
        repaint();
    }

    void chooseAudio()
    {
        chooser = std::make_unique<juce::FileChooser> ("Choose the sound for the video", audioFile, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.m4a;*.ogg");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
        {
            if (fc.getResult() != juce::File())
                setAudioFile (fc.getResult());
        });
    }

    void chooseTarget()
    {
        const auto ext = juce::String (VideoSettings::getExtension (format()));
        const auto folder = juce::File::getSpecialLocation (juce::File::userMoviesDirectory);
        chooser = std::make_unique<juce::FileChooser> (ext.isEmpty() ? "Name a folder for the images" : "Save the video",
                                                       folder.getChildFile ("AudioVisualizer" + ext), ext.isEmpty() ? "*" : "*" + ext);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
            [this, ext] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f == juce::File())
                    return;
                if (ext.isEmpty())
                    f = f.exists() ? f.getNonexistentSibling() : f; // never mixes with other images
                else if (! f.hasFileExtension (ext))
                    f = f.getSiblingFile (f.getFileName() + ext).getNonexistentSibling(); // the dialog didn't ask about this name
                start (f);
            });
    }

    void start (const juce::File& f)
    {
        std::unique_ptr<PerformanceSource> source;
        if (sourceBox.getSelectedId() == 1)
        {
            if (auto r = proc.recorder.get())
                source = std::make_unique<RecordingSource> (std::move (r));
        }
        else
            source = AudioFileSource::open (audioFile, (float) tempo.getValue());
        if (source == nullptr)
            return say ("This audio file can't be read", true);

        const auto& size = sizes()[(size_t) sizeBox.getSelectedItemIndex()];
        VideoSettings s;
        s.width = size.w;
        s.height = size.h;
        s.fps = fpsBox.getSelectedId();
        s.format = format();
        s.transparent = transparentBtn.getToggleState();
        s.sampleRate = source->getSampleRate();
        target = f;
        started = juce::Time::getMillisecondCounterHiRes();
        exporter = std::make_unique<VideoExporter> (proc.engine.saveFullState(), proc.engine.programChanges, proc.engine.followMusic, std::move (source), f, s);
        addAndMakeVisible (*exporter);
        say ("Starting...");
        refresh();
    }

    void cancel()
    {
        const bool images = target.isDirectory();
        exporter.reset();
        say (images ? "Cancelled. The images made so far are still there." : "Cancelled");
        if (! images)
            target = juce::File();
        refresh();
    }

    void say (const juce::String& text, bool isError = false)
    {
        message.setColour (juce::Label::textColourId, isError ? avtheme::accentWarn : avtheme::textNormal);
        message.setText (text, juce::dontSendNotification);
    }

    void timerCallback() override
    {
        if (exporter == nullptr)
        {
            const bool recording = proc.recorder.isRecording();
            if (recording || wasRecording)
                refresh();
            wasRecording = recording;
            return;
        }
        if (exporter->isFinished())
        {
            const auto error = exporter->getError();
            const int frames = exporter->getNumFrames();
            exporter.reset();
            if (error.isEmpty())
                say ("Done: " + target.getFileName() + " (" + juce::String (frames) + " frames)");
            else
            {
                target = juce::File();
                say (error, true);
            }
            refresh();
            return;
        }
        const float done = exporter->getProgress();
        const double spent = (juce::Time::getMillisecondCounterHiRes() - started) / 1000.0;
        say (juce::String ((int) (done * 100.0f)) + "%" + (done > 0.02f && spent > 3.0 ? ", about " + time (spent / done - spent) + " left" : juce::String()));
        repaint (previewBounds().expanded (0, 14));
    }

    AVProcessor& proc;
    juce::ComboBox sourceBox, sizeBox, fpsBox, formatBox;
    juce::TextButton recordBtn { "Record" }, fileBtn { "Choose file..." }, exportBtn { "Export..." }, showBtn { "Show file" };
    juce::ToggleButton transparentBtn { "Transparent" };
    juce::Slider tempo;
    juce::Label info, message;
    juce::File audioFile, target;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<VideoExporter> exporter;
    double started = 0.0;
    bool wasRecording = false;
};

// Belongs to the processor, so closing the plugin's window doesn't stop an export
class ExportWindow final : public juce::DocumentWindow
{
public:
    explicit ExportWindow (AVProcessor& p)
        : DocumentWindow ("Export video", avtheme::bgDark, closeButton | minimiseButton)
    {
        setLookAndFeel (&lookAndFeel);
        setUsingNativeTitleBar (true);
        setContentOwned (new ExportPanel (p), true);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }
    ~ExportWindow() override
    {
        clearContentComponent();
        setLookAndFeel (nullptr);
    }
    void closeButtonPressed() override
    {
        // Hiding the window would pause its picture and with it the export
        if (! static_cast<ExportPanel*> (getContentComponent())->isExporting())
            setVisible (false);
    }

private:
    AVLookAndFeel lookAndFeel;
};
