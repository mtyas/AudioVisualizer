#pragma once
#include "modulation/ModulationSystem.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

// The eight macros as host parameters. The macro itself holds the value, so the host, the window,
// presets and the modulation matrix always agree.
class MacroParameter final : public juce::HostedAudioProcessorParameter
{
public:
    MacroParameter (ModulationSystem& m, int macroIndex) : modulation (m), index (macroIndex) {}

    juce::String getParameterID() const override      { return "macro" + juce::String (index + 1); }
    juce::String getName (int maxLen) const override  { return ("Macro " + juce::String (index + 1)).substring (0, maxLen); }
    juce::String getLabel() const override            { return {}; }
    float getDefaultValue() const override            { return 0.5f; }
    float getValue() const override                   { return macro().load (std::memory_order_relaxed); }

    void setValue (float v) override
    {
        v = juce::jlimit (0.0f, 1.0f, v);
        macro().store (v, std::memory_order_relaxed);
        reported.store (v, std::memory_order_relaxed);
    }

    juce::String getText (float v, int maxLen) const override
    {
        const auto text = juce::String (v * 100.0f, 1) + " %";
        return maxLen > 0 ? text.substring (0, maxLen) : text;
    }
    float getValueForText (const juce::String& t) const override { return juce::jlimit (0.0f, 1.0f, t.getFloatValue() / 100.0f); }

    // Presets and undo write to the macro directly. Returns true if the host doesn't know the value yet.
    bool takeUnreportedChange()
    {
        const float now = getValue();
        return reported.exchange (now, std::memory_order_relaxed) != now;
    }

private:
    std::atomic<float>& macro() const noexcept { return modulation.macros[(size_t) index]; }

    ModulationSystem& modulation;
    const int index;
    std::atomic<float> reported { 0.5f };
};

class MacroParameters final : private juce::Timer
{
public:
    MacroParameters (juce::AudioProcessor& p, ModulationSystem& m)
    {
        for (int i = 0; i < (int) params.size(); ++i)
            p.addParameter (params[(size_t) i] = new MacroParameter (m, i)); // owned by the processor
        hostHasLoadedState();
        startTimerHz (30);
    }

    MacroParameter& operator[] (int i) noexcept { return *params[(size_t) i]; }

    // After the host has loaded a project it reads the values by itself
    void hostHasLoadedState()
    {
        for (auto* p : params)
            p->takeUnreportedChange();
    }

    void reportChanges()
    {
        for (auto* p : params)
            if (p->takeUnreportedChange())
                p->sendValueChangedMessageToListeners (p->getValue());
    }

private:
    void timerCallback() override { reportChanges(); }

    std::array<MacroParameter*, 8> params {};
};
