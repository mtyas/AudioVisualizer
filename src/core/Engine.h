#pragma once
#include "SignalBus.h"
#include "VisualState.h"
#include "../audio/Analyzer.h"
#include "../midi/MidiTracker.h"
#include "../graph/ModGraph.h"
#include "../modulation/ModulationSystem.h"
#include "../video/CameraInput.h"
#include "../video/VideoDecoder.h"
#include "../presets/PresetManager.h"
#include "../remote/Remote.h"
#include <juce_data_structures/juce_data_structures.h>
#include <juce_graphics/juce_graphics.h>
#include <atomic>
#include <functional>
#include <utility>

// Central state shared between processor (audio thread), editor (message thread),
// and renderer (GL thread). Includes UndoManager for full undo/redo support.
class Engine
{
public:
    Engine()
        : analyzer (bus),
          midi (bus),
          graph (bus),
          camera (bus),
          videoDecoder (bus),
          modulation (bus, visual, graph),
          presets (*this),
          remote (bus, visual, modulation, presets)
    {
        graph.loadDefault();
        presets.initialise();
        if (! presets.getPresets().empty())
            loadFullState (presets.getPresets()[0].stateData);
        undoManager.clearUndoHistory();
    }

    SignalBus bus;

    // Host/loop signals are registered here, before the subsystems below, because ModGraph and
    // ModulationSystem resolve "host.*" indices in their constructors.
    int sBpm     = bus.add ("host.bpm");
    int sBeat    = bus.add ("host.beat");
    int sPlaying = bus.add ("host.playing");
    int sLoopPos = bus.add ("loop.pos");
    int sLoopRec = bus.add ("loop.recording");
    int sMouseX  = bus.add ("mouse.x");
    int sMouseY  = bus.add ("mouse.y");
    int sMouseDown = bus.add ("mouse.down");

    VisualState visual;
    Analyzer analyzer;
    MidiTracker midi;
    ModGraph graph;
    CameraInput camera;
    VideoDecoder videoDecoder;
    ModulationSystem modulation;
    PresetManager presets;
    Remote remote; // OSC and lights; off unless the project asks for it
    juce::UndoManager undoManager { 100, 30 };

    // Live-loop commands, consumed by the renderer: 0 none, 1 toggle record, 2 clear
    std::atomic<int> loopCommand { 0 };
    std::atomic<float> measuredFps { 60.0f };

    // Output window "always on top" (pinned). Lives here so the choice survives the editor being closed/reopened.
    std::atomic<bool> outputPinned { true };

    std::atomic<int> shaderVersion { 0 }, modelVersion { 0 }, uiRevision { 1 };

    void setShaderPath (const juce::String& p) { { const juce::ScopedLock l (lock); shaderPath = p; } ++shaderVersion; }
    void setModelPath (const juce::String& p) { { const juce::ScopedLock l (lock); modelPath = p; } ++modelVersion; }
    juce::String getShaderPath() const { const juce::ScopedLock l (lock); return shaderPath; }
    juce::String getModelPath() const { const juce::ScopedLock l (lock); return modelPath; }
    void setStatus (const juce::String& s) { const juce::ScopedLock l (lock); status = s; }
    juce::String getStatus() const { const juce::ScopedLock l (lock); return status; }

    // Tempo clocks, synced LFOs and so on follow the beat heard in the sound instead of the host's
    std::atomic<bool> followMusic { false };

    // Song position from the host (audio thread) or the video export, after the sound has been analysed
    void setHost (float bpm, double ppq, bool playing) noexcept
    {
        bool counting = playing;
        if (followMusic.load (std::memory_order_relaxed) && analyzer.music.hasBeat())
        {
            bpm = (float) analyzer.music.getBpm();
            ppq = analyzer.music.getBeats();
            counting = true;
        }
        bus.set (sBpm, bpm);
        bus.set (sBeat, (float) (ppq - std::floor (ppq)));
        bus.set (sPlaying, playing ? 1.0f : 0.0f);
        modulation.hostPpq = counting ? ppq : -1.0;
    }

    // Presets picked by MIDI program changes, if wanted: program 1 is the first preset in the list
    std::atomic<bool> programChanges { false };
    std::atomic<int> requestedPreset { -1 };
    void readProgramChanges (const juce::MidiBuffer& messages) noexcept
    {
        if (programChanges.load (std::memory_order_relaxed))
            for (const auto m : messages)
                if (m.numBytes == 2 && (m.data[0] & 0xf0) == 0xc0)
                    requestedPreset = m.data[1];
    }

    // Full state snapshot for presets, DAW state saving, and Undo/Redo
    juce::var saveFullState() const
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("visual", visual.toVar());
        o->setProperty ("modulation", modulation.toVar());
        o->setProperty ("graph", graph.toVar());
        o->setProperty ("shader", getShaderPath());
        o->setProperty ("model", getModelPath());
        o->setProperty ("videoFile", videoDecoder.getLoadedPath());
        o->setProperty ("source", analyzer.source.load());
        o->setProperty ("filterType", analyzer.filterType.load());
        o->setProperty ("cutoff", analyzer.cutoffHz.load());
        o->setProperty ("attack", analyzer.attackMs.load());
        o->setProperty ("release", analyzer.releaseMs.load());
        o->setProperty ("sensitivity", analyzer.transientSensitivity.load());
        return juce::var (o);
    }

    void loadFullState (const juce::var& v)
    {
        if (! v.isObject())
            return;
        if (v.hasProperty ("visual"))
            visual.fromVar (v.getProperty ("visual", juce::var()));
        if (v.hasProperty ("modulation"))
            modulation.fromVar (v.getProperty ("modulation", juce::var()));
        // Only rebuild what actually changed: reloading the graph recompiles scripts and reloads
        // WASM files, and the path setters trigger shader recompiles / glTF / video decodes.
        if (v.hasProperty ("graph"))
        {
            const auto g = v.getProperty ("graph", juce::var());
            if (juce::JSON::toString (g, true) != juce::JSON::toString (graph.toVar(), true))
                graph.fromVar (g);
        }
        if (v.hasProperty ("shader"))
        {
            const auto sp = v.getProperty ("shader", "").toString();
            if (sp != getShaderPath()) setShaderPath (sp);
        }
        if (v.hasProperty ("model"))
        {
            const auto mp = v.getProperty ("model", "").toString();
            if (mp != getModelPath()) setModelPath (mp);
        }
        if (v.hasProperty ("videoFile"))
        {
            const auto vp = v.getProperty ("videoFile", "").toString();
            if (vp.isNotEmpty() && vp != videoDecoder.getLoadedPath()) videoDecoder.loadFile (vp);
        }
        analyzer.source               = (int) v.getProperty ("source", analyzer.source.load());
        analyzer.filterType           = (int) v.getProperty ("filterType", analyzer.filterType.load());
        analyzer.cutoffHz             = (float) (double) v.getProperty ("cutoff", analyzer.cutoffHz.load());
        analyzer.attackMs             = (float) (double) v.getProperty ("attack", analyzer.attackMs.load());
        analyzer.releaseMs            = (float) (double) v.getProperty ("release", analyzer.releaseMs.load());
        analyzer.transientSensitivity = (float) (double) v.getProperty ("sensitivity", analyzer.transientSensitivity.load());
        ++uiRevision;
    }

    // Undoable action helper for any state transition
    class StateTransaction final : public juce::UndoableAction
    {
    public:
        StateTransaction (Engine& e, juce::var beforeState, juce::var afterState, const juce::String& label)
            : eng (e), before (std::move (beforeState)), after (std::move (afterState)), desc (label) {}

        bool perform() override
        {
            // UndoManager::perform() calls this immediately, but the mutator has already applied
            // the new state, so only reload it on redo.
            if (std::exchange (firstPerform, false))
                return true;
            eng.loadFullState (after);
            eng.setStatus (desc);
            return true;
        }
        bool undo() override
        {
            eng.loadFullState (before);
            eng.setStatus ("Undo: " + desc);
            return true;
        }
        int getSizeInUnits() override { return 1; }

    private:
        Engine& eng;
        juce::var before, after;
        juce::String desc;
        bool firstPerform = true;
    };

    void performUndoable (const juce::String& actionName, const std::function<void()>& mutator)
    {
        undoManager.beginNewTransaction (actionName);
        auto before = saveFullState();
        mutator();
        auto after = saveFullState();
        ++uiRevision;
        undoManager.perform (new StateTransaction (*this, std::move (before), std::move (after), actionName));
    }

    // One undo step for a whole drag: beginEdit() when it starts, endEdit() when it is let go
    void beginEdit()
    {
        if (! editing)
            beforeEdit = saveFullState();
        editing = true;
    }
    void endEdit (const juce::String& actionName)
    {
        if (! std::exchange (editing, false))
            return;
        auto before = std::exchange (beforeEdit, juce::var());
        auto after = saveFullState();
        if (juce::JSON::toString (before, true) == juce::JSON::toString (after, true))
            return;
        undoManager.beginNewTransaction (actionName);
        undoManager.perform (new StateTransaction (*this, std::move (before), std::move (after), actionName));
    }

    // The latest picture, small, for the main window
    struct Preview { juce::CriticalSection lock; juce::Image image; std::atomic<int> version { 0 };     std::atomic<bool> large { false }; // the pane is big enough to deserve more detail
    } preview;

    // How the window was left. Belongs to the project, not to a preset
    struct WindowState { int width = 0, height = 0, page = 0; bool preview = true; } window;

private:
    juce::var beforeEdit;
    bool editing = false;
    mutable juce::CriticalSection lock;
    juce::String shaderPath, modelPath, status { "Ready" };
};
