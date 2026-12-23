#pragma once
#include "MacroParameters.h"
#include "core/Engine.h"
#include <juce_audio_processors/juce_audio_processors.h>

class AVProcessor final : public juce::AudioProcessor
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

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AVProcessor)
};
