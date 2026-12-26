// Checks that a host can automate the macros. Prints one line per check; returns 1 if any fail.
#include "../src/PluginProcessor.h"
#include "VideoExportTests.h"
#include "MusicTests.h"
#include "RemoteTests.h"
#include "PresetTests.h"
#include <iostream>

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::cout << (ok ? "PASS " : "FAIL ") << what << std::endl;
    failures += ok ? 0 : 1;
}

struct FakeHost final : juce::AudioProcessorListener
{
    void audioProcessorParameterChanged (juce::AudioProcessor*, int i, float v) override { ++edits; lastIndex = i; lastValue = v; }
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    int edits = 0, lastIndex = -1;
    float lastValue = 0.0f;
};

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    VideoExportTests video { [] (bool ok, const char* what) { check (ok, what); } };
    const juce::String mode (argc == 3 ? argv[1] : "");
    if (mode == "--export-images" || mode == "--export-videos")
    {
        const juce::File folder (juce::String::fromUTF8 (argv[2]));
        if (mode == "--export-images") video.testImages (folder);
        else                           video.testVideos (folder);
        std::cout << (failures == 0 ? "ALL PASSED" : "SOME FAILED") << std::endl;
        return failures == 0 ? 0 : 1;
    }
    video.testRecorder();
    MusicTests { [] (bool ok, const juce::String& what) { check (ok, what.toRawUTF8()); } }.run();
    RemoteTests { [] (bool ok, const juce::String& what) { check (ok, what.toRawUTF8()); } }.run();
    PresetTests { [] (bool ok, const juce::String& what) { check (ok, what.toRawUTF8()); } }.run();
    AVProcessor plugin;
    FakeHost host;
    plugin.addListener (&host);
    auto& macros = plugin.engine.modulation.macros;
    const auto& params = plugin.getParameters();

    check (params.size() == 8, "the host sees eight parameters");
    check (params[2]->getName (64) == "Macro 3", "they are named after the macros");

    params[2]->setValue (0.8f);
    check (macros[2].load() == 0.8f, "host automation moves the macro");
    plugin.macros.reportChanges();
    check (host.edits == 0, "automation isn't echoed back to the host");
    check (std::abs (params[2]->getValueForText (params[2]->getText (0.8f, 64)) - 0.8f) < 0.001f, "typed values read back");

    // The whole way through to the picture: macro 3 drives bloom
    auto& visual = plugin.engine.visual;
    ModRoute route;
    route.source = "macro.3";
    route.destination = "post.bloom";
    route.amount = 1.0f;
    plugin.engine.modulation.setRoutes ({ route });
    const int bloom = visual.findParam ("post.bloom");
    check (bloom >= 0, "bloom exists");
    visual.setBase (bloom, visual.getParamInfo (bloom).minVal);
    params[2]->setValue (0.0f);
    plugin.engine.modulation.tick (0.02f);
    const float low = visual.getModulated (bloom);
    params[2]->setValue (1.0f);
    plugin.engine.modulation.tick (0.02f);
    check (visual.getModulated (bloom) > low + 0.5f * (visual.getParamInfo (bloom).maxVal - low), "automation changes the picture");

    juce::MemoryBlock state;
    params[5]->setValue (0.123f);
    plugin.getStateInformation (state);
    AVProcessor reopened;
    FakeHost otherHost;
    reopened.addListener (&otherHost);
    reopened.setStateInformation (state.getData(), (int) state.getSize());
    reopened.macros.reportChanges();
    check (reopened.getParameters()[5]->getValue() == params[5]->getValue(), "projects keep automated values");
    check (otherHost.edits == 0, "opening a project isn't reported as an edit");
    reopened.removeListener (&otherHost);

    // Presets and undo write to the macro behind the parameter's back
    plugin.engine.performUndoable ("Edit", [&] { macros[0] = 0.9f; });
    plugin.macros.reportChanges();
    check (host.edits == 1 && host.lastIndex == 0 && host.lastValue == 0.9f, "a preset's macro change reaches the host once");
    plugin.engine.undoManager.undo();
    plugin.macros.reportChanges();
    check (host.edits == 2 && host.lastValue != 0.9f, "so does undoing it");

    plugin.removeListener (&host);
    std::cout << (failures == 0 ? "ALL PASSED" : "SOME FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
