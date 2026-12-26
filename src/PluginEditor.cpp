#include "PluginEditor.h"

namespace
{
constexpr int kTopBar = 48, kStatus = 26, kPageHeader = 44;

struct PageInfo { const char* name; const char* tagline; const char* title; const char* blurb; };

const PageInfo& pageInfo (int i)
{
    static const PageInfo infos[] = {
        { "Compose", "Layers, scene & media", "Compose", "Stack layers, pick one to edit it. The top of the list is drawn on top." },
        { "Style", "Effects & colour", "Style", "Effects and colour for the whole picture." },
        { "Animate", "Make it react", "Animate", "Sound, MIDI, LFOs and more move the settings. Shortcut: right-click any slider." },
        { "Patch", "Node graph (advanced)", "Patch", "Drag from an output dot to an input dot to connect. Right-click an input to disconnect." },
        { "Library", "Presets & saving", "Library", "Click a preset to load it. Save your own on the right." },
    };
    return infos[juce::jlimit (0, 4, i)];
}
} // namespace

AVEditor::AVEditor (AVProcessor& p)
    : AudioProcessorEditor (p),
      proc (p),
      engine (p.engine),
      navBtns { NavButton (pageInfo (0).name, pageInfo (0).tagline), NavButton (pageInfo (1).name, pageInfo (1).tagline),
                NavButton (pageInfo (2).name, pageInfo (2).tagline), NavButton (pageInfo (3).name, pageInfo (3).tagline),
                NavButton (pageInfo (4).name, pageInfo (4).tagline) },
      preview (p.engine),
      layersPanel (p.engine),
      effectsPanel (p.engine),
      modPanel (p.engine, [this] { openFloatingModWindow(); }),
      graphPanel (p.engine),
      presetPanel (p.engine)
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);
    const auto left = engine.window; // resized() writes to it
    setResizable (true, true);
    setResizeLimits (1120, 680, 2560, 1600);

    for (int i = 0; i < 16; ++i)
        bandIdx[i] = engine.bus.find ("band." + juce::String (i));
    transientIdx = engine.bus.find ("audio.transient");
    midiGateIdx  = engine.bus.find ("midi.gate");
    camActiveIdx = engine.bus.find ("cam.active");

    // ---- Top bar ----
    for (auto* b : { &undoBtn, &redoBtn, &prevPresetBtn, &nextPresetBtn, &saveBtn, &initBtn,
                     &pinBtn, &openOutBtn, &fullscreenBtn, &exportBtn, &helpBtn, &aboutBtn })
        addAndMakeVisible (b);
    aboutBtn.setTooltip ("About AudioVisualizer by mtyas: website, Ko-fi, source code and credits");
    aboutBtn.onClick = [this] { showAbout(); };
    addAndMakeVisible (presetCombo);

    undoBtn.setTooltip ("Undo the last change (" + avtext::shortcut ("Z") + ")");
    redoBtn.setTooltip ("Redo (" + avtext::shortcut ("Y") + ")");
    prevPresetBtn.setTooltip ("Previous preset");
    nextPresetBtn.setTooltip ("Next preset");
    presetCombo.setTooltip ("Choose a preset. Browse and search them all on the Library page.");
    saveBtn.setTooltip ("Save the current look as your own preset (opens the Library page)");
    initBtn.setTooltip ("Reset everything to defaults: parameters, modulation matrix and node graph");
    openOutBtn.setTooltip ("Show the picture in its own window");
    fullscreenBtn.setTooltip ("Fill the screen with the picture (F11 in its window)");
    pinBtn.setTooltip ("Keep the picture's window above all others, including your DAW (T in its window)");
    exportBtn.setTooltip ("Make a video file: any size, perfectly smooth, with sound, and transparent if you like");
    helpBtn.setTooltip ("How AudioVisualizer works");

    undoBtn.onClick = [this] { if (engine.undoManager.canUndo()) engine.undoManager.undo(); };
    redoBtn.onClick = [this] { if (engine.undoManager.canRedo()) engine.undoManager.redo(); };
    prevPresetBtn.onClick = [this] { engine.presets.prevPreset(); };
    nextPresetBtn.onClick = [this] { engine.presets.nextPreset(); };
    saveBtn.onClick = [this] { selectPage (Library); };
    initBtn.onClick = [this]
    {
        engine.performUndoable ("Initialize Patch", [this]
        {
            engine.visual.resetAllToDefaults();
            engine.modulation.resetToDefaultRoutes();
            engine.graph.loadDefault();
        });
        engine.setStatus ("Patch reset to defaults (Undo brings it back)");
    };

    rebuildPresetCombo();
    presetCombo.onChange = [this]
    {
        const int idx = presetCombo.getSelectedId() - 1;
        if (idx >= 0 && idx != engine.presets.getCurrentIndex())
            engine.presets.loadPreset (idx);
    };

    pinBtn.setClickingTogglesState (true);
    pinBtn.setToggleState (engine.outputPinned.load(), juce::dontSendNotification);
    pinBtn.onClick = [this]
    {
        engine.outputPinned = pinBtn.getToggleState();
        if (output != nullptr)
            output->setPinned (pinBtn.getToggleState());
        engine.setStatus (pinBtn.getToggleState() ? "Output window stays on top" : "Output window no longer stays on top");
    };
    openOutBtn.onClick = [this]
    {
        ensureOutput();
        output->setVisible (true);
        output->toFront (true);
    };
    fullscreenBtn.onClick = [this]
    {
        ensureOutput();
        output->setVisible (true);
        output->toggleFullscreen();
    };
    exportBtn.onClick = [this] { proc.showExportWindow(); };
    helpBtn.onClick = [this]
    {
        juce::CallOutBox::launchAsynchronously (std::make_unique<HelpContent>(), helpBtn.getScreenBounds(), nullptr);
    };

    // ---- Search ----
    searchBox.setTextToShowWhenEmpty ("Find any setting (" + avtext::shortcut ("F") + ")", avtheme::textMuted);
    searchBox.setFont (avtheme::font (13.0f));
    searchBox.setIndents (10, 0);
    searchBox.setBorder ({ 0, 0, 0, 0 });
    searchBox.setJustification (juce::Justification::centredLeft);
    searchBox.setEscapeAndReturnKeysConsumed (true);
    searchBox.onTextChange = [this] { updateSearch(); };
    searchBox.onEscapeKey  = [this] { closeSearch(); };
    searchBox.onFocusLost  = [this] { searchResults.setVisible (false); };
    searchBox.onReturnKey  = [this]
    {
        if (auto* e = searchResults.getSelected())
            pickSearchResult (*e);
    };
    searchBox.onArrow = [this] (int d) { searchResults.moveSelection (d); };
    searchResults.onPick = [this] (const SearchEntry& e) { pickSearchResult (e); };
    addAndMakeVisible (searchBox);
    buildSearchIndex();

    // ---- Left rail ----
    for (int i = 0; i < numPages; ++i)
    {
        navBtns[i].setTooltip (juce::String (pageInfo (i).title) + " - " + pageInfo (i).blurb);
        navBtns[i].onClick = [this, i] { selectPage (i); };
        addAndMakeVisible (navBtns[i]);
    }

    for (int i = 0; i < 8; ++i)
    {
        auto& s = macroSliders[i];
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 50, 15);
        s.setScrollWheelEnabled (true);
        s.setRange (0.0, 1.0, 0.005);
        s.setDoubleClickReturnValue (true, 0.5);
        s.textFromValueFunction = [] (double v) { return avtext::valueText (avtext::Unit::Percent, v); };
        s.valueFromTextFunction = [] (const juce::String& t) { return avtext::textValue (avtext::Unit::Percent, t); };
        s.getProperties().set ("number", i + 1);
        s.setValue (engine.modulation.macros[(size_t) i].load(), juce::dontSendNotification);
        s.updateText();
        s.onRightClick = [this, i] { showMacroMenu (i); };
        s.onValueChange = [this, i]
        {
            auto& macro = proc.macros[i];
            const bool dragging = macroSliders[i].isMouseButtonDown();
            if (! dragging) macro.beginChangeGesture(); // mouse wheel, double-click
            macro.setValueNotifyingHost ((float) macroSliders[i].getValue());
            if (! dragging) macro.endChangeGesture();
        };
        s.onDragStart = [this, i] { proc.macros[i].beginChangeGesture(); };
        s.onDragEnd   = [this, i] { proc.macros[i].endChangeGesture(); };
        addAndMakeVisible (s);
    }

    // ---- Pages ----
    pages[Compose] = &layersPanel;
    pages[Style]   = &effectsPanel;
    pages[Animate] = &modPanel;
    pages[Patch]   = &graphPanel;
    pages[Library] = &presetPanel;
    for (auto* pg : pages)
        addChildComponent (pg);

    preview.selectedLayer = [this] { return layersPanel.getSelectedLayer(); };
    preview.onFullScreen = [this] { fullscreenBtn.onClick(); };
    addAndMakeVisible (preview);
    addAndMakeVisible (levels);
    levels.setTooltip ("What the plugin hears, low to high. Click for the input settings.");
    levels.onClick = [this] { selectPage (Animate); modPanel.selectSourceTab (4); };
    addAndMakeVisible (status);
    updateMacroTips();

    addChildComponent (searchResults); // last child => drawn above the pages

    selectPage (left.page);
    setSize (left.width >= 1120 ? left.width : 1300, left.height >= 680 ? left.height : 800);
    lastEditorTickTime = juce::Time::getMillisecondCounterHiRes() * 0.001;
    startTimerHz (30);
}

AVEditor::~AVEditor()
{
    stopTimer();
    if (floatingModWindow != nullptr)
        floatingModWindow->setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void AVEditor::showAbout()
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<AboutContent>(), aboutBtn.getScreenBounds(), nullptr);
}

// What a macro moves, and a quick way to give it something to move
void AVEditor::showMacroMenu (int macro)
{
    const juce::String source = "macro." + juce::String (macro + 1);
    juce::PopupMenu m;
    const auto routes = engine.modulation.getRoutes();
    bool any = false;
    for (int i = 0; i < (int) routes.size(); ++i)
        if (routes[(size_t) i].source == source)
        {
            if (! std::exchange (any, true))
                m.addSectionHeader ("Macro " + juce::String (macro + 1) + " moves (choose one to stop it)");
            m.addItem (1000 + i, avtext::destinationName (engine, routes[(size_t) i].destination) + "  " + avtext::number (routes[(size_t) i].amount * 100.0, 0) + " %");
        }
    m.addSectionHeader ("Let macro " + juce::String (macro + 1) + " move");
    std::vector<std::pair<juce::String, juce::PopupMenu>> groups;
    for (int i = 0; i < engine.visual.getNumParams(); ++i)
    {
        if (! engine.visual.isParamAvailable (i))
            continue;
        const auto& info = engine.visual.getParamInfo (i);
        if (groups.empty() || groups.back().first != info.category)
            groups.emplace_back (info.category, juce::PopupMenu());
        groups.back().second.addItem (10000 + i, info.name);
    }
    for (auto& g : groups)
        m.addSubMenu (g.first == "Post FX" ? juce::String ("Style") : g.first, g.second);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&macroSliders[macro]).withMousePosition(), [self = juce::Component::SafePointer<AVEditor> (this), source] (int res)
    {
        if (self == nullptr || res <= 0)
            return;
        auto& e = self->engine;
        if (res >= 10000)
        {
            ModRoute r;
            r.source = source;
            r.destination = e.visual.getParamInfo (res - 10000).id;
            e.performUndoable (avtext::sourceName (source) + " moves " + avtext::destinationName (e, r.destination), [&] { e.modulation.addRoute (r); });
        }
        else
            e.performUndoable ("Free " + avtext::sourceName (source), [&] { e.modulation.removeRoute (res - 1000); });
        self->updateMacroTips();
    });
}

void AVEditor::updateMacroTips()
{
    const auto routes = engine.modulation.getRoutes();
    for (int i = 0; i < 8; ++i)
    {
        juce::StringArray moves;
        for (const auto& r : routes)
            if (r.enabled && r.source == "macro." + juce::String (i + 1))
                moves.add (avtext::destinationName (engine, r.destination));
        macroSliders[i].setTooltip ("Macro " + juce::String (i + 1) + (moves.isEmpty() ? juce::String (" moves nothing yet.") : " moves " + moves.joinIntoString (", ") + ".")
                                    + "\nYour DAW can automate it. Right-click to choose what it moves.");
        macroSliders[i].getProperties().set ("idle", moves.isEmpty());
        macroSliders[i].repaint();
    }
}

void AVEditor::mouseDown (const juce::MouseEvent& e)
{
    // The logo / name in the top-left corner opens the About card too
    if (e.position.x < (float) rail * scale && e.position.y < (float) kTopBar * scale)
        showAbout();
}

void AVEditor::ensureOutput()
{
    if (output == nullptr)
        output = std::make_unique<OutputWindow> (engine);
}

void AVEditor::openFloatingModWindow()
{
    if (floatingModWindow == nullptr)
    {
        floatingModWindow = std::make_unique<FloatingModulationWindow> (engine);
        floatingModWindow->setLookAndFeel (&lookAndFeel); // top-level window: doesn't inherit ours
    }
    floatingModWindow->setVisible (true);
    floatingModWindow->toFront (true);
}

void AVEditor::rebuildPresetCombo()
{
    presetCombo.clear (juce::dontSendNotification);
    const auto& list = engine.presets.getPresets();
    for (const auto& category : engine.presets.getCategories())
    {
        presetCombo.addSectionHeading (category);
        for (int i = 0; i < (int) list.size(); ++i)
            if (list[(size_t) i].category == category)
                presetCombo.addItem (list[(size_t) i].name, i + 1);
    }
    presetCombo.setSelectedId (engine.presets.getCurrentIndex() + 1, juce::dontSendNotification);
}

void AVEditor::selectPage (int page)
{
    activePage = juce::jlimit (0, numPages - 1, page);
    for (int i = 0; i < numPages; ++i)
    {
        navBtns[i].setToggleState (i == activePage, juce::dontSendNotification);
        pages[i]->setVisible (i == activePage);
    }
    engine.window.page = activePage;
    if (activePage == Compose) layersPanel.syncAll();
    if (activePage == Style)   effectsPanel.syncAll();
    if (activePage == Animate) modPanel.syncAll();
    repaint();
}

// ---------------------------------------------------------------------------------------------
// Search: every parameter plus the main areas of the app
// ---------------------------------------------------------------------------------------------
void AVEditor::buildSearchIndex()
{
    searchIndex.clear();
    for (int i = 0; i < engine.visual.getNumParams(); ++i)
    {
        const auto& info = engine.visual.getParamInfo (i);
        SearchEntry e;
        e.title = info.name;
        e.subtitle = info.category == "Post FX" ? juce::String ("Style") : info.category;
        e.paramId = info.id;
        e.haystack = (info.name + " " + info.id + " " + info.category + " " + e.subtitle + (info.id == "post.pixelate" ? " pixelate" : info.id == "post.kaleidoscope" ? " kaleidoscope" : info.id == "post.rgbSplit" ? " rgb" : "")).toLowerCase();
        searchIndex.push_back (std::move (e));
    }

    auto page = [this] (const char* title, const char* where, int tab, int sub, const char* keywords)
    {
        SearchEntry e;
        e.title = title;
        e.subtitle = where;
        e.tab = tab;
        e.subTab = sub;
        e.haystack = (juce::String (title) + " " + where + " " + keywords).toLowerCase();
        searchIndex.push_back (std::move (e));
    };
    page ("Layer stack, order & blend modes", "Compose", Compose, -1, "layers opacity reorder blend mix visibility");
    page ("Add a layer (3D scene, shader, spectrum, gradient, text...)", "Compose", Compose, -1, "add new layer extra more kinds spectrum analyzer gradient fill");
    page ("Fonts for text layers", "Compose > Text layer", Compose, -1, "font typeface text family bold italic");
    page ("Custom GLSL shader editor", "Compose > 2D Shader", Compose, -1, "glsl shadertoy code custom isf");
    page ("Post effects", "Style", Style, -1, "effects fx post processing");
    page ("Modulation matrix (routing table)", "Animate", Animate, -1, "route assign connect source destination amount");
    page ("Envelopes", "Animate", Animate, 0, "adsr attack decay sustain release trigger");
    page ("LFOs", "Animate", Animate, 1, "oscillator sine tempo sync rate");
    page ("Chaos attractors", "Animate", Animate, 2, "lorenz rossler duffing random drift");
    page ("Step sequencers", "Animate", Animate, 3, "steps pattern glide");
    page ("Audio input, source & filter", "Animate", Animate, 4, "sidechain mid side left right filter cutoff attack release transient sensitivity");
    page ("Beat & key detection: clocks follow the music", "Animate", Animate, 4, "tempo bpm detect beat tracking key chroma notes sync live");
    page ("OSC & lights (Art-Net DMX)", "Animate", Animate, 5, "osc touchdesigner resolume touchosc dmx artnet lighting network remote control");
    page ("Node graph", "Patch", Patch, -1, "nodes patch script wasm remap smooth math");
    page ("Presets & saving", "Library", Library, -1, "preset save load import export browse factory user");
    page ("MIDI program changes pick presets", "Library", Library, -1, "scenes switch automate midi program change");
    page ("Export video", "Top bar", numPages, -1, "render video file mp4 prores transparent alpha 4k vertical record movie");
}

void AVEditor::updateSearch()
{
    const auto q = searchBox.getText().trim().toLowerCase();
    if (q.isEmpty())
    {
        searchResults.setVisible (false);
        return;
    }
    const auto tokens = juce::StringArray::fromTokens (q, " ", "");
    std::vector<SearchEntry> hits;
    for (const auto& e : searchIndex)
    {
        bool all = true;
        for (const auto& t : tokens)
            if (! e.haystack.contains (t)) { all = false; break; }
        if (! all)
            continue;
        if (e.paramId.isNotEmpty() && ! engine.visual.isParamAvailable (engine.visual.findParam (e.paramId)))
            continue; // belongs to a layer that doesn't exist right now
        hits.push_back (e);
        if (hits.size() >= 9)
            break;
    }
    // Names that start with the query first
    std::stable_sort (hits.begin(), hits.end(), [&] (const SearchEntry& a, const SearchEntry& b)
    {
        return a.title.toLowerCase().startsWith (q) && ! b.title.toLowerCase().startsWith (q);
    });

    if (hits.empty())
    {
        SearchEntry none;
        none.title = "No matching setting";
        none.subtitle = "try another word";
        hits.push_back (none);
    }
    searchResults.setResults (std::move (hits));
    const auto sb = searchBox.getBounds();
    searchResults.setBounds (sb.getX(), sb.getBottom() + 4, juce::jmax (sb.getWidth(), 360),
                             juce::jmin (9, searchResults.size()) * 36 + 12);
    searchResults.setVisible (true);
    searchResults.toFront (false);
}

void AVEditor::pickSearchResult (const SearchEntry& e)
{
    if (e.paramId.isEmpty() && e.tab < 0)
        return;
    closeSearch();
    if (e.tab == numPages)
        return proc.showExportWindow();
    if (e.paramId.isNotEmpty())
    {
        const bool isPost = e.paramId.startsWith ("post.") || e.paramId.startsWith ("global.");
        selectPage (isPost ? Style : Compose);
        if (isPost) effectsPanel.revealParam (e.paramId);
        else        layersPanel.revealParam (e.paramId);
        engine.setStatus ("Showing: " + e.title);
    }
    else
    {
        selectPage (e.tab);
        if (e.tab == Animate && e.subTab >= 0)
            modPanel.selectSourceTab (e.subTab);
    }
    grabKeyboardFocus();
}

void AVEditor::closeSearch()
{
    searchBox.clear();
    searchResults.setVisible (false);
    grabKeyboardFocus();
}

// ---------------------------------------------------------------------------------------------

bool AVEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
    {
        if (engine.undoManager.canUndo()) engine.undoManager.undo();
        return true;
    }
    if (k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)
        || k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0))
    {
        if (engine.undoManager.canRedo()) engine.undoManager.redo();
        return true;
    }
    if (k == juce::KeyPress ('f', juce::ModifierKeys::commandModifier, 0))
    {
        searchBox.grabKeyboardFocus();
        return true;
    }
    return false;
}

void AVEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    const float dt = (float) juce::jlimit (0.001, 0.1, now - lastEditorTickTime);
    lastEditorTickTime = now;

    // Whoever draws the picture also moves the modulation. When nobody does (live picture off, no graphics card), it is done here
    const bool outputOpen = output != nullptr && output->isVisible();
    preview.update (outputOpen);
    if (juce::Time::getMillisecondCounter() - engine.modulation.lastTick.load() > 150)
        engine.modulation.tick (dt);

    undoBtn.setEnabled (engine.undoManager.canUndo());
    redoBtn.setEnabled (engine.undoManager.canRedo());
    if (pinBtn.getToggleState() != engine.outputPinned.load())
        pinBtn.setToggleState (engine.outputPinned.load(), juce::dontSendNotification); // changed with T in the output window

    for (int i = 0; i < 8; ++i) // follows host automation too
        if (! macroSliders[i].isMouseButtonDown())
            macroSliders[i].setValue (engine.modulation.macros[(size_t) i].load(), juce::dontSendNotification);

    const int curRev = engine.uiRevision.load();
    if (curRev != seenUiRev)
    {
        seenUiRev = curRev;
        rebuildPresetCombo();
        updateMacroTips();
        layersPanel.syncAll();
        effectsPanel.syncAll();
        graphPanel.syncAll();
        modPanel.syncAll();
        presetPanel.syncAll();
    }
    else
    {
        switch (activePage)
        {
            case Compose: layersPanel.syncAll(); break;
            case Style:   effectsPanel.syncAll(); break;
            case Animate: modPanel.syncAll(); break;
            case Patch:   graphPanel.tick(); break;
            default: break;
        }
    }

    if (floatingModWindow != nullptr && floatingModWindow->isVisible())
        floatingModWindow->syncAll();

    float bands[16];
    for (int i = 0; i < 16; ++i)
        bands[i] = engine.bus.get (bandIdx[i]);
    levels.show (bands, engine.bus.get (transientIdx));

    const float bpm = engine.bus.get (engine.sBpm);
    const bool drawing = outputOpen || engine.window.preview;
    status.show (engine.getStatus(),
                 { { drawing ? juce::String ((int) std::round (engine.measuredFps.load (std::memory_order_relaxed))) + " fps" : juce::String ("Picture off"), drawing },
                   { "Camera", engine.bus.get (camActiveIdx) > 0.5f },
                   { "MIDI", engine.bus.get (midiGateIdx) > 0.5f },
                   { avtext::number (bpm > 1.0f ? bpm : 120.0f, 1) + " BPM", bpm > 1.0f } });
}

void AVEditor::paint (juce::Graphics& g)
{
    using namespace avtheme;
    g.fillAll (bgDark);
    g.addTransform (juce::AffineTransform::scale (scale));
    const auto area = scaledBounds();

    // ---- Top bar and rail ----
    g.setColour (bgHeader);
    g.fillRect (0, 0, area.getWidth(), kTopBar);
    g.setColour (bgPanel);
    g.fillRect (0, kTopBar, rail, area.getHeight() - kTopBar - kStatus);
    g.setColour (border);
    g.drawHorizontalLine (kTopBar - 1, 0.0f, (float) area.getWidth());
    g.drawVerticalLine (rail - 1, (float) kTopBar, (float) (area.getHeight() - kStatus));

    drawLogo (g, { 14.0f, 10.0f, 28.0f, 28.0f });
    g.setColour (textBright);
    g.setFont (font (15.0f, true));
    g.drawText ("AudioVisualizer", 52, 8, 180, 18, juce::Justification::centredLeft);
    g.setColour (textMuted);
    g.setFont (font (11.0f));
    g.drawText ("by mtyas", 52, 25, 180, 14, juce::Justification::centredLeft);

    g.setFont (font (11.0f, true));
    g.drawText ("Input", 14, levels.getY() - 18, 100, 16, juce::Justification::centredLeft);
    g.drawText ("Macros", 14, macroSliders[0].getY() - 20, 100, 16, juce::Justification::centredLeft);

    // ---- Page header ----
    const auto& pi = pageInfo (activePage);
    const auto title = font (18.0f, true);
    const int w = juce::GlyphArrangement::getStringWidthInt (title, pi.title) + 14;
    auto head = juce::Rectangle<int> (rail + 12, kTopBar, area.getWidth() - rail - 24, kPageHeader);
    g.setColour (textBright);
    g.setFont (title);
    g.drawText (pi.title, head.removeFromLeft (w), juce::Justification::centredLeft);
    g.setColour (textMuted);
    g.setFont (font (12.5f));
    g.drawText (pi.blurb, head.translated (0, 1), juce::Justification::centredLeft, true);
}

void AVEditor::resized()
{
    engine.window.width = getWidth();
    engine.window.height = getHeight();

    // Beyond this size everything grows, text included
    scale = juce::jlimit (1.0f, 2.0f, juce::jmin ((float) getWidth() / 1400.0f, (float) getHeight() / 860.0f));
    for (auto* c : getChildren())
        if (c != &tooltipWindow && dynamic_cast<juce::ResizableCornerComponent*> (c) == nullptr)
            c->setTransform (juce::AffineTransform::scale (scale));
    const int W = scaledBounds().getWidth(), H = scaledBounds().getHeight();

    // A bigger window means a bigger picture, as far as its height allows
    rail = juce::jlimit (240, 480, juce::jmin (240 + (W - 1300) * 45 / 100, 240 + (H - 760) * 3 / 4));

    // ---- Top bar ----
    auto row = juce::Rectangle<int> (rail + 10, 9, W - rail - 20, 30);
    const auto place = [&row] (juce::Component& c, int w, int gap) { c.setBounds (row.removeFromLeft (w)); row.removeFromLeft (gap); };
    place (undoBtn, 50, 4);
    place (redoBtn, 50, 14);
    aboutBtn.setBounds (row.removeFromRight (58));
    row.removeFromRight (4);
    helpBtn.setBounds (row.removeFromRight (50));
    row.removeFromRight (4);
    exportBtn.setBounds (row.removeFromRight (104));
    row.removeFromRight (14);
    place (prevPresetBtn, 28, 3);
    place (presetCombo, juce::jlimit (200, 330, row.getWidth() - 28 - 58 - 46 - 24 - 170), 3);
    place (nextPresetBtn, 28, 6);
    place (saveBtn, 58, 4);
    place (initBtn, 46, 14);
    searchBox.setBounds (row.withWidth (juce::jmin (row.getWidth(), 420)).withRightX (row.getRight()));
    if (searchResults.isVisible())
        updateSearch();

    // ---- Left rail: the picture, the pages, what comes in, the macros ----
    auto side = juce::Rectangle<int> (0, kTopBar, rail, H - kTopBar - kStatus).reduced (12, 0);
    side.removeFromTop (12);
    preview.setBounds (side.removeFromTop (juce::roundToInt ((float) side.getWidth() * 9.0f / 16.0f)));
    side.removeFromTop (6);
    auto buttons = side.removeFromTop (24);
    openOutBtn.setBounds (buttons.removeFromLeft (76));
    buttons.removeFromLeft (4);
    pinBtn.setBounds (buttons.removeFromRight (56));
    buttons.removeFromRight (4);
    fullscreenBtn.setBounds (buttons);
    side.removeFromTop (8);

    int spare = juce::jmax (0, side.getHeight() - (numPages * 40 + 24 + 40 + 26 + 2 * 56 + 6));
    const int navExtra = juce::jmin (spare / 2, numPages * 12) / numPages;
    spare -= navExtra * numPages;
    for (auto& b : navBtns)
        b.setBounds (side.removeFromTop (40 + navExtra).expanded (4, 0));
    const int levelExtra = juce::jmin (spare * 2 / 3, 70), gap = juce::jmin (12, (spare - levelExtra) / 3);
    side.removeFromTop (24 + gap);
    levels.setBounds (side.removeFromTop (40 + levelExtra));
    side.removeFromTop (26 + gap);
    for (int i = 0; i < 8; ++i)
        macroSliders[i].setBounds (side.getX() + (i % 4) * side.getWidth() / 4, side.getY() + (i / 4) * (56 + gap), side.getWidth() / 4, 56);

    status.setBounds (0, H - kStatus, W, kStatus);

    // ---- Page area ----
    const auto content = juce::Rectangle<int> (rail, kTopBar + kPageHeader, W - rail, H - kTopBar - kPageHeader - kStatus)
                             .reduced (10, 0).withTrimmedBottom (10);
    for (auto* pg : pages)
        if (pg != nullptr) // resized() can run during construction, before the pages are registered
            pg->setBounds (content);
}
