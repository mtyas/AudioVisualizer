#pragma once
#include "MacroParameters.h"
#include "core/Engine.h"
#include "export/Performance.h"
#include <juce_audio_processors/juce_audio_processors.h>

class AVProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    AVProcessor();
    ~AVProcessor() override = default;

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "AudioVisualizer"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    Engine engine;
    MacroParameters macros { *this, engine.modulation };
    PerformanceRecorder recorder; // for video export
    void startRecording();
    void showExportWindow();

private:
    void timerCallback() override;
    bool wasFollowing = false; // audio thread
    std::unique_ptr<juce::Component> exportWindow; // here rather than in the editor, so an export survives closing the plugin's window

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AVProcessor)
};
