#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "export/ExportWindow.h"
#include <cmath>

AVProcessor::AVProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Main", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain 1", juce::AudioChannelSet::stereo(), false)
                          .withInput ("Sidechain 2", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Main", juce::AudioChannelSet::stereo(), true))
{
    startTimerHz (30);
}

void AVProcessor::prepareToPlay (double sampleRate, int)
{
    engine.analyzer.prepare (sampleRate);
    engine.midi.prepare (sampleRate);
}

bool AVProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    for (auto& in : l.inputBuses)
        if (! in.isDisabled() && in != juce::AudioChannelSet::stereo())
            return false;
    return true;
}

void AVProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    auto channels = [&] (int bus, const float*& l, const float*& r)
    {
        l = r = nullptr;
        auto* b = getBus (true, bus);
        if (b == nullptr || ! b->isEnabled() || b->getNumberOfChannels() < 1)
            return;
        l = buffer.getReadPointer (getChannelIndexInProcessBlockBuffer (true, bus, 0));
        r = b->getNumberOfChannels() > 1 ? buffer.getReadPointer (getChannelIndexInProcessBlockBuffer (true, bus, 1)) : l;
    };

    const float *mL, *mR, *aL, *aR, *bL, *bR;
    channels (0, mL, mR);
    channels (1, aL, aR);
    channels (2, bL, bR);
    engine.analyzer.process (mL, mR, aL, aR, bL, bR, n);
    engine.midi.process (midi, n);
    engine.readProgramChanges (midi);

    HostInfo host;
    bool hasHost = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            host.bpm = (float) pos->getBpm().orFallback (120.0);
            host.ppq = pos->getPpqPosition().orFallback (0.0);
            host.playing = pos->getIsPlaying();
            hasHost = true;
        }
    const bool follow = engine.followMusic.load (std::memory_order_relaxed);
    if (hasHost || follow || wasFollowing) // once more after following, to let the clocks go
        engine.setHost (host.bpm, host.ppq, host.playing);
    wasFollowing = follow;

    if (recorder.isRecording())
    {
        host.hasMacros = true;
        for (size_t i = 0; i < host.macros.size(); ++i)
            host.macros[i] = engine.modulation.macros[i].load (std::memory_order_relaxed);
        const float* channelsToRecord[] = { mL, mR, aL, aR, bL, bR };
        recorder.process (channelsToRecord, midi, n, host, getSampleRate());
    }
    // Audio passes through untouched.
}

void AVProcessor::timerCallback()
{
    if (const int program = engine.requestedPreset.exchange (-1); program >= 0)
        engine.presets.loadPreset (program);
    engine.remote.tick();
}

void AVProcessor::startRecording()
{
    const auto connected = [this] (int bus) { auto* b = getBus (true, bus); return b != nullptr && b->isEnabled(); };
    recorder.start (getSampleRate(), connected (1) || connected (2));
}

void AVProcessor::showExportWindow()
{
    if (exportWindow == nullptr)
        exportWindow = std::make_unique<ExportWindow> (*this);
    exportWindow->setVisible (true);
    exportWindow->toFront (true);
}

juce::AudioProcessorEditor* AVProcessor::createEditor() { return new AVEditor (*this); }

void AVProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    const auto state = engine.saveFullState();
    // These belong to the project, not to a preset
    state.getDynamicObject()->setProperty ("programChanges", engine.programChanges.load());
    state.getDynamicObject()->setProperty ("followMusic", engine.followMusic.load());
    state.getDynamicObject()->setProperty ("remote", engine.remote.getSettings().toVar());
    auto* window = new juce::DynamicObject();
    window->setProperty ("width", engine.window.width);
    window->setProperty ("height", engine.window.height);
    window->setProperty ("page", engine.window.page);
    window->setProperty ("preview", engine.window.preview);
    state.getDynamicObject()->setProperty ("window", juce::var (window));
    const auto s = juce::JSON::toString (state, true);
    dest.append (s.toRawUTF8(), s.getNumBytesAsUTF8());
}

void AVProcessor::setStateInformation (const void* data, int size)
{
    const auto v = juce::JSON::parse (juce::String::fromUTF8 (static_cast<const char*> (data), size));
    engine.loadFullState (v);
    engine.programChanges = (bool) v.getProperty ("programChanges", false);
    engine.followMusic = (bool) v.getProperty ("followMusic", false);
    engine.remote.setSettings (RemoteSettings::fromVar (v.getProperty ("remote", {})));
    if (const auto w = v.getProperty ("window", {}); w.isObject())
    {
        engine.window.width = (int) w.getProperty ("width", 0);
        engine.window.height = (int) w.getProperty ("height", 0);
        engine.window.page = (int) w.getProperty ("page", 0);
        engine.window.preview = (bool) w.getProperty ("preview", true);
    }
    macros.hostHasLoadedState();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AVProcessor(); }
