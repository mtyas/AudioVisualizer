#pragma once
#include "ModulationStudio.h"

class NodeGraphPanel final : public juce::Component
{
public:
    explicit NodeGraphPanel (Engine& e) : engine (e)
    {
        setWantsKeyboardFocus (true);
        auto makeAddBtn = [this] (juce::TextButton& b, ModGraph::Type t, const char* defaultName = "")
        {
            addAndMakeVisible (b);
            b.onClick = [this, t, defaultName]
            {
                ModGraph::Node n;
                n.type = t;
                n.name = defaultName;
                n.posX = 120.0f + (float) ((engine.graph.getNodes().size() * 47) % 360);
                n.posY = 80.0f  + (float) ((engine.graph.getNodes().size() * 63) % 240);
                if (t == ModGraph::Type::Smooth) { n.a = 0.02f; n.b = 0.18f; }
                if (t == ModGraph::Type::Lfo)    { n.a = 0.5f;  n.b = 0.0f; }
                engine.performUndoable ("Add node", [this, n]
                {
                    selectedNode = engine.graph.addNode (n);
                });
                syncInspector();
            };
        };

        makeAddBtn (addSrcBtn,    ModGraph::Type::Source,   "audio.env");
        makeAddBtn (addRemapBtn,  ModGraph::Type::Remap);
        makeAddBtn (addSmoothBtn, ModGraph::Type::Smooth);
        makeAddBtn (addMathBtn,   ModGraph::Type::Math);
        makeAddBtn (addLfoBtn,    ModGraph::Type::Lfo);
        makeAddBtn (addScriptBtn, ModGraph::Type::Script);
        makeAddBtn (addWasmBtn,   ModGraph::Type::Wasm);
        makeAddBtn (addSinkBtn,   ModGraph::Type::Sink,     "scene.pulse");

        for (auto* b : { &delBtn, &resetBtn, &saveBtn, &loadBtn })
            addAndMakeVisible (b);

        delBtn.onClick = [this] { deleteSelected(); };
        resetBtn.onClick = [this]
        {
            engine.performUndoable ("Default node graph", [this] { engine.graph.loadDefault(); });
            selectedNode = 0;
            syncInspector();
        };
        saveBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Export Node Graph JSON", juce::File(), "*.json");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                [this] (const juce::FileChooser& fc)
                {
                    if (fc.getResult() != juce::File())
                        fc.getResult().replaceWithText (juce::JSON::toString (engine.graph.toVar(), true));
                });
        };
        loadBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Import Node Graph JSON", juce::File(), "*.json");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this] (const juce::FileChooser& fc)
                {
                    if (fc.getResult() != juce::File())
                    {
                        const auto v = juce::JSON::parse (fc.getResult());
                        engine.performUndoable ("Import Node Graph", [this, v] { engine.graph.fromVar (v); });
                        syncInspector();
                    }
                });
        };

        // Inspector widgets
        addAndMakeVisible (inspTitle);
        inspTitle.setFont (avtheme::font (13.5f, true));
        inspTitle.setColour (juce::Label::textColourId, avtheme::textBright);
        for (auto* l : { &lName, &lOp, &lParam[0], &lParam[1], &lParam[2], &lParam[3], &lParam[4] })
        {
            l->setFont (avtheme::font (12.0f));
            l->setColour (juce::Label::textColourId, avtheme::textMuted);
            l->setBorderSize ({ 0, 2, 0, 0 });
        }
        addChildComponent (lName);
        addChildComponent (nameBox);
        addChildComponent (lOp);
        addChildComponent (opBox);
        nameBox.fill = [this] (juce::PopupMenu& m) { fillNameMenu (m); };
        nameBox.onPick = [this] (int res)
        {
            const auto n = selected();
            pickedName = n.type == ModGraph::Type::Sink ? engine.visual.getParamInfo (res - 1).id : engine.modulation.getAllSourceNames()[res - 1];
            engine.performUndoable ("Change node", [this] { commitInspectorChange(); });
            syncInspector();
        };
        opBox.onChange = [this] { if (! syncing) engine.performUndoable ("Change node", [this] { commitInspectorChange(); }); };

        scriptBox.setMultiLine (true);
        scriptBox.setReturnKeyStartsNewLine (true);
        scriptBox.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.5f, juce::Font::plain));
        addChildComponent (scriptBox);
        addChildComponent (compileScriptBtn);
        addChildComponent (loadWasmBtn);

        compileScriptBtn.onClick = [this] { engine.performUndoable ("Change script", [this] { commitInspectorChange(); }); };
        loadWasmBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Select Sandboxed WebAssembly (.wasm) Node Module", juce::File(), "*.wasm");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this] (const juce::FileChooser& fc)
                {
                    if (fc.getResult() != juce::File() && selectedNode >= 0)
                    {
                        auto nodes = engine.graph.getNodes();
                        if (selectedNode < (int) nodes.size())
                        {
                            auto n = nodes[(size_t) selectedNode];
                            n.wasmPath = fc.getResult().getFullPathName();
                            juce::String err;
                            engine.graph.updateNode (selectedNode, n, &err);
                            engine.setStatus (err.isEmpty() ? ("Loaded WASM node: " + fc.getResult().getFileName())
                                                            : ("WASM error: " + err));
                            syncInspector();
                        }
                    }
                });
        };

        for (int i = 0; i < 5; ++i)
        {
            addChildComponent (lParam[i]);
            sParam[i].setRange (-4.0, 4.0, 0.005);
            sParam[i].onDragStart = [this] { engine.beginEdit(); dragging = true; };
            sParam[i].onDragEnd = [this] { dragging = false; engine.endEdit ("Change node"); };
            sParam[i].onValueChange = [this]
            {
                if (syncing) return;
                if (dragging) commitInspectorChange();
                else          engine.performUndoable ("Change node", [this] { commitInspectorChange(); });
            };
            addChildComponent (sParam[i]);
        }
        syncInspector();
    }

    void syncAll()
    {
        syncInspector();
        repaint();
    }

    // 30 times a second while the page is open: repaints only what moved
    void tick()
    {
        const auto nodes = engine.graph.getNodes();
        std::vector<int> now;
        for (const auto& n : nodes)
            now.push_back (juce::roundToInt (n.value * 200.0f));
        if (now != shownValues)
        {
            shownValues = now;
            repaint (canvasRect);
        }
        if (selectedNode >= 0 && selectedNode < (int) nodes.size())
        {
            history[(size_t) historyAt] = nodes[(size_t) selectedNode].value;
            historyAt = (historyAt + 1) % (int) history.size();
            repaint (scopeRect);
        }
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (selectedNode < 0 || (k != juce::KeyPress::deleteKey && k != juce::KeyPress::backspaceKey))
            return false;
        deleteSelected();
        return true;
    }

    void paint (juce::Graphics& g) override
    {
        updateFit();
        avtheme::drawCard (g, canvasRect);
        avtheme::drawCard (g, inspectorRect);
        if (selectedNode >= 0)
            drawScope (g);

        const auto clip = canvasRect.reduced (2);
        g.saveState();
        g.reduceClipRegion (clip);

        g.setColour (avtheme::border.withAlpha (0.6f));
        for (int x = clip.getX() + 14; x < clip.getRight(); x += 28)
            for (int y = clip.getY() + 14; y < clip.getBottom(); y += 28)
                g.fillRect (x, y, 1, 1);

        const auto nodes = engine.graph.getNodes();

        // Draw Bezier patch cables
        for (int i = 0; i < (int) nodes.size(); ++i)
        {
            const auto& dst = nodes[(size_t) i];
            const int numIn = getInputPinCount (dst.type);
            for (int p = 0; p < numIn; ++p)
            {
                const int srcIdx = dst.in[(size_t) p];
                if (srcIdx >= 0 && srcIdx < (int) nodes.size())
                {
                    const auto p0 = getOutputPinPos (nodes[(size_t) srcIdx]);
                    const auto p1 = getInputPinPos (dst, p);
                    drawCable (g, p0, p1, avtheme::accentMain.withAlpha (0.35f + 0.65f * juce::jlimit (0.0f, 1.0f, std::abs (nodes[(size_t) srcIdx].value))));
                }
            }
        }

        if (draggingCable && cableSrcNode >= 0 && cableSrcNode < (int) nodes.size())
            drawCable (g, getOutputPinPos (nodes[(size_t) cableSrcNode]), cableMousePos, avtheme::accentMod);

        // Draw Nodes
        for (int i = 0; i < (int) nodes.size(); ++i)
            drawNode (g, i, nodes[(size_t) i]);

        g.restoreState();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto pt = e.position;
        grabKeyboardFocus();
        if (! canvasRect.toFloat().contains (pt))
            return;

        const auto nodes = engine.graph.getNodes();

        // Check output pins first (start cable drag)
        for (int i = (int) nodes.size() - 1; i >= 0; --i)
        {
            if (nodes[(size_t) i].type != ModGraph::Type::Sink)
            {
                if (getOutputPinPos (nodes[(size_t) i]).getDistanceFrom (pt) < 10.0f)
                {
                    draggingCable = true;
                    cableSrcNode  = i;
                    cableMousePos = pt;
                    selectedNode  = i;
                    syncInspector();
                    return;
                }
            }
            const int numIn = getInputPinCount (nodes[(size_t) i].type);
            for (int p = 0; p < numIn; ++p)
            {
                if (getInputPinPos (nodes[(size_t) i], p).getDistanceFrom (pt) < 10.0f)
                {
                    if (e.mods.isPopupMenu())
                    {
                        engine.performUndoable ("Disconnect", [this, i, p] { engine.graph.disconnect (i, p); });
                        repaint();
                        return;
                    }
                }
            }
        }

        // Check node body hit
        for (int i = (int) nodes.size() - 1; i >= 0; --i)
        {
            const auto nr = getNodeBounds (nodes[(size_t) i]);
            if (nr.contains (pt))
            {
                selectedNode = i;
                draggingNode = true;
                engine.beginEdit();
                dragOffset   = pt - nr.getTopLeft();
                syncInspector();
                repaint();
                return;
            }
        }

        selectedNode = -1;
        syncInspector();
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (draggingCable)
        {
            cableMousePos = e.position;
            repaint();
        }
        else if (draggingNode && selectedNode >= 0)
        {
            auto nodes = engine.graph.getNodes();
            if (selectedNode < (int) nodes.size())
            {
                auto n = nodes[(size_t) selectedNode];
                n.posX = juce::jlimit (10.0f, (float) canvasRect.getWidth() / fit - nodeW - 10.0f, (e.position.x - (float) canvasRect.getX() - dragOffset.x) / fit);
                n.posY = juce::jlimit (8.0f, (float) canvasRect.getHeight() - nodeH - 8.0f, e.position.y - (float) canvasRect.getY() - dragOffset.y);
                engine.graph.updateNode (selectedNode, n);
                repaint();
            }
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (draggingCable)
        {
            const auto nodes = engine.graph.getNodes();
            for (int i = 0; i < (int) nodes.size(); ++i)
            {
                const int numIn = getInputPinCount (nodes[(size_t) i].type);
                for (int p = 0; p < numIn; ++p)
                {
                    if (getInputPinPos (nodes[(size_t) i], p).getDistanceFrom (e.position) < 14.0f)
                    {
                        const int src = cableSrcNode;
                        engine.performUndoable ("Connect nodes", [this, src, i, p]
                        {
                            engine.graph.connect (src, i, p);
                        });
                        break;
                    }
                }
            }
        }
        if (draggingNode)
            engine.endEdit ("Move node");
        draggingCable = false;
        draggingNode  = false;
        cableSrcNode  = -1;
        repaint();
    }

    void resized() override
    {
        auto b = getLocalBounds();
        auto top = b.removeFromTop (28);
        b.removeFromTop (8);
        for (auto* btn : { &loadBtn, &saveBtn, &resetBtn, &delBtn })
        {
            btn->setBounds (top.removeFromRight (btn == &delBtn ? 96 : 76));
            top.removeFromRight (6);
        }
        juce::TextButton* const adds[] = { &addSrcBtn, &addRemapBtn, &addSmoothBtn, &addMathBtn, &addLfoBtn, &addScriptBtn, &addWasmBtn, &addSinkBtn };
        top.removeFromRight (10);
        const int each = juce::jmin (92, (top.getWidth() + 6) / 8 - 6);
        for (auto* btn : adds)
        {
            btn->setBounds (top.removeFromLeft (each));
            top.removeFromLeft (6);
        }

        inspectorRect = b.removeFromRight (264);
        b.removeFromRight (8);
        canvasRect = b;
        auto insp = inspectorRect.reduced (12, 6);
        if (selectedNode >= 0)
        {
            scopeRect = insp.removeFromBottom (juce::jlimit (90, 170, insp.getHeight() / 3)).withTrimmedBottom (6);
            insp.removeFromBottom (24);
        }
        else
            scopeRect = {};
        inspTitle.setBounds (insp.removeFromTop (24));
        insp.removeFromTop (6);
        if (nameBox.isVisible())
        {
            lName.setBounds (insp.removeFromTop (18));
            nameBox.setBounds (insp.removeFromTop (26));
            insp.removeFromTop (6);
        }
        if (opBox.isVisible())
        {
            lOp.setBounds (insp.removeFromTop (18));
            opBox.setBounds (insp.removeFromTop (26));
            insp.removeFromTop (6);
        }
        for (int i = 0; i < 5; ++i)
        {
            if (sParam[i].isVisible())
            {
                lParam[i].setBounds (insp.removeFromTop (18));
                sParam[i].setBounds (insp.removeFromTop (24));
                insp.removeFromTop (4);
            }
        }
        if (scriptBox.isVisible())
        {
            scriptBox.setBounds (insp.removeFromTop (juce::jlimit (60, 260, insp.getHeight() - 34)));
            insp.removeFromTop (4);
            compileScriptBtn.setBounds (insp.removeFromTop (26));
        }
        if (loadWasmBtn.isVisible())
            loadWasmBtn.setBounds (insp.removeFromTop (28));
    }

private:
    static constexpr float nodeW = 164.0f, nodeH = 66.0f;
    float fit = 1.0f; // held still during a drag
    void updateFit()
    {
        if (draggingNode)
            return;
        float right = 0.0f;
        for (const auto& n : engine.graph.getNodes())
            right = juce::jmax (right, n.posX + nodeW + 10.0f);
        fit = juce::jlimit (0.5f, 1.0f, (float) canvasRect.getWidth() / juce::jmax (1.0f, right));
    }


    juce::Rectangle<float> getNodeBounds (const ModGraph::Node& n) const
    {
        // Nodes placed in a larger window move closer together, and get narrower, in a smaller one
        return { (float) canvasRect.getX() + juce::jmax (8.0f, n.posX * fit),
                 (float) canvasRect.getY() + juce::jlimit (6.0f, juce::jmax (6.0f, (float) canvasRect.getHeight() - nodeH - 6.0f), n.posY), nodeW * fit, nodeH };
    }

    static int getInputPinCount (ModGraph::Type t)
    {
        switch (t)
        {
            case ModGraph::Type::Source:
            case ModGraph::Type::Constant:
            case ModGraph::Type::Lfo:    return 0;
            case ModGraph::Type::Math:
            case ModGraph::Type::Script:
            case ModGraph::Type::Wasm:   return 2;
            default:                     return 1;
        }
    }

    juce::Point<float> getInputPinPos (const ModGraph::Node& n, int pin) const
    {
        const auto r = getNodeBounds (n);
        const int count = getInputPinCount (n.type);
        const float y = count == 1 ? r.getCentreY() + 4.0f : (r.getY() + 30.0f + (float) pin * 20.0f);
        return { r.getX(), y };
    }

    juce::Point<float> getOutputPinPos (const ModGraph::Node& n) const
    {
        const auto r = getNodeBounds (n);
        return { r.getRight(), r.getCentreY() + 4.0f };
    }

    static void drawCable (juce::Graphics& g, juce::Point<float> p0, juce::Point<float> p1, juce::Colour col)
    {
        juce::Path path;
        path.startNewSubPath (p0);
        const float dx = juce::jmax (40.0f, std::abs (p1.x - p0.x) * 0.5f);
        path.cubicTo (p0.x + dx, p0.y, p1.x - dx, p1.y, p1.x, p1.y);
        g.setColour (col.withAlpha (0.25f));
        g.strokePath (path, juce::PathStrokeType (5.0f));
        g.setColour (col);
        g.strokePath (path, juce::PathStrokeType (2.2f));
    }

    void drawNode (juce::Graphics& g, int idx, const ModGraph::Node& n) const
    {
        const auto r = getNodeBounds (n);
        const bool sel = (idx == selectedNode);

        // Blue-grey: where signals start. Amber: the settings they move. Plain: what happens on the way
        const bool starts = n.type == ModGraph::Type::Source || n.type == ModGraph::Type::Lfo || n.type == ModGraph::Type::Constant;
        const auto hdrCol = starts ? avtheme::accentMain : n.type == ModGraph::Type::Sink ? avtheme::accentMod : avtheme::textMuted;
        const auto typeTitle = typeName (n.type);

        g.setColour (avtheme::bgDark);
        g.fillRoundedRectangle (r, 6.0f);
        juce::Path top;
        top.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), 20.0f, 6.0f, 6.0f, true, true, false, false);
        g.setColour (hdrCol.withAlpha (0.2f));
        g.fillPath (top);
        g.setColour (sel ? avtheme::textBright : hdrCol.withAlpha (0.5f));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, sel ? 1.6f : 1.0f);

        g.setColour (avtheme::textBright);
        g.setFont (avtheme::font (11.5f, true));
        g.drawText (typeTitle, r.withHeight (20.0f).reduced (8.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);

        juce::String sub = n.type == ModGraph::Type::Sink ? avtext::destinationName (engine, n.name) : avtext::sourceName (n.name);
        if (n.type == ModGraph::Type::Math)
        {
            static const char* ops[] = { "A + B", "A - B", "A x B", "the smaller of A, B", "the larger of A, B" };
            sub = ops[(int) n.op];
        }
        else if (n.type == ModGraph::Type::Remap)
            sub = avtext::number (n.a, 1) + " - " + avtext::number (n.b, 1) + "  to  " + avtext::number (n.c, 1) + " - " + avtext::number (n.d, 1);
        else if (n.type == ModGraph::Type::Smooth)
            sub = "up " + avtext::timeText (n.a) + ", down " + avtext::timeText (n.b);
        else if (n.type == ModGraph::Type::Lfo)
            sub = avtext::hertzText (n.a);
        else if (n.type == ModGraph::Type::Constant)
            sub = avtext::number (n.a, 2);
        else if (n.type == ModGraph::Type::Script)
            sub = "a = " + avtext::number (n.a, 1) + ", b = " + avtext::number (n.b, 1);
        else if (n.type == ModGraph::Type::Wasm)
            sub = n.wasmPath.isNotEmpty() ? juce::File (n.wasmPath).getFileName() : "no file yet";

        g.setColour (avtheme::textMuted);
        g.setFont (avtheme::font (11.5f));
        g.drawText (sub, juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 22.0f, r.getWidth() - 22.0f, 20.0f).toNearestInt(),
                    juce::Justification::centredLeft, true);

        // Live signal bar
        avtheme::drawMeter (g, { r.getX() + 9.0f, r.getBottom() - 15.0f, r.getWidth() - 18.0f, 6.0f }, std::abs (n.value), avtheme::accentMod);

        // Input pins
        const int numIn = getInputPinCount (n.type);
        for (int p = 0; p < numIn; ++p)
        {
            const auto pos = getInputPinPos (n, p);
            g.setColour (avtheme::bgDark);
            g.fillEllipse (pos.x - 5.0f, pos.y - 5.0f, 10.0f, 10.0f);
            g.setColour (avtheme::accentMain);
            g.drawEllipse (pos.x - 5.0f, pos.y - 5.0f, 10.0f, 10.0f, 2.0f);
        }

        // Output pin
        if (n.type != ModGraph::Type::Sink)
        {
            const auto pos = getOutputPinPos (n);
            g.setColour (hdrCol);
            g.fillEllipse (pos.x - 5.0f, pos.y - 5.0f, 10.0f, 10.0f);
        }
    }

    void syncInspector()
    {
        syncing = true;
        lName.setVisible (false); nameBox.setVisible (false);
        lOp.setVisible (false);   opBox.setVisible (false);
        scriptBox.setVisible (false); compileScriptBtn.setVisible (false); loadWasmBtn.setVisible (false);
        for (int i = 0; i < 5; ++i) { lParam[i].setVisible (false); sParam[i].setVisible (false); }

        const auto nodes = engine.graph.getNodes();
        if (selectedNode < 0 || selectedNode >= (int) nodes.size())
        {
            inspTitle.setText ("Click a node to edit it", juce::dontSendNotification);
            delBtn.setEnabled (false);
            syncing = false;
            resized();
            return;
        }

        const auto& n = nodes[(size_t) selectedNode];
        inspTitle.setText (typeName (n.type), juce::dontSendNotification);
        delBtn.setEnabled (true);
        if (std::exchange (historyOf, selectedNode) != selectedNode)
            history.fill (0.0f);

        auto showSlider = [this] (int idx, const juce::String& title, float val, float lo, float hi, std::function<juce::String (double)> text = {},
                                  std::function<double (const juce::String&)> parse = {})
        {
            sParam[idx].textFromValueFunction = text ? text : [] (double v) { return avtext::number (v, 2); };
            sParam[idx].valueFromTextFunction = parse ? parse : [] (const juce::String& t) { return t.replaceCharacter (',', '.').getDoubleValue(); };
            lParam[idx].setText (title, juce::dontSendNotification);
            lParam[idx].setVisible (true);
            sParam[idx].setRange (lo, hi, 0.005);
            sParam[idx].setValue (val, juce::dontSendNotification);
            sParam[idx].updateText();
            sParam[idx].setVisible (true);
        };

        if (n.type == ModGraph::Type::Source)
        {
            lName.setText ("Which source", juce::dontSendNotification);
            lName.setVisible (true);
            pickedName = n.name;
            nameBox.setText (avtext::sourceName (n.name));
            nameBox.setVisible (true);
        }
        else if (n.type == ModGraph::Type::Sink)
        {
            lName.setText ("The setting it moves", juce::dontSendNotification);
            lName.setVisible (true);
            pickedName = n.name;
            nameBox.setText (avtext::destinationName (engine, n.name));
            nameBox.setVisible (true);
        }
        else if (n.type == ModGraph::Type::Constant)
        {
            showSlider (0, "Value", n.a, -2.0f, 2.0f);
        }
        else if (n.type == ModGraph::Type::Remap)
        {
            showSlider (0, "From: lowest",  n.a, -2.0f, 2.0f);
            showSlider (1, "From: highest",  n.b, -2.0f, 2.0f);
            showSlider (2, "To: lowest", n.c, -3.0f, 3.0f);
            showSlider (3, "To: highest", n.d, -3.0f, 3.0f);
            showSlider (4, "Bend",  n.curve, 0.2f, 4.0f);
        }
        else if (n.type == ModGraph::Type::Smooth)
        {
            showSlider (0, "Going up",  n.a, 0.001f, 1.5f, avtext::timeText, avtext::textTime);
            showSlider (1, "Going down", n.b, 0.005f, 2.5f, avtext::timeText, avtext::textTime);
        }
        else if (n.type == ModGraph::Type::Math)
        {
            lOp.setText ("What to do with A and B", juce::dontSendNotification);
            lOp.setVisible (true);
            setChoices ({ "Add: A + B", "Subtract: A - B", "Multiply: A x B", "Take the smaller", "Take the larger" });
            opBox.setSelectedId ((int) n.op + 1, juce::dontSendNotification);
            opBox.setVisible (true);
        }
        else if (n.type == ModGraph::Type::Lfo)
        {
            showSlider (0, "Rate", n.a, 0.02f, 12.0f, avtext::hertzText, avtext::textHertz);
            lOp.setText ("Shape", juce::dontSendNotification);
            lOp.setVisible (true);
            setChoices ({ "Sine", "Triangle", "Rising saw", "Square" });
            opBox.setSelectedId (juce::jlimit (0, 3, (int) n.b) + 1, juce::dontSendNotification);
            opBox.setVisible (true);
        }
        else if (n.type == ModGraph::Type::Script)
        {
            showSlider (0, "a in the script", n.a, -4.0f, 4.0f);
            showSlider (1, "b in the script", n.b, -4.0f, 4.0f);
            scriptBox.setText (n.scriptCode, false);
            scriptBox.setVisible (true);
            compileScriptBtn.setVisible (true);
        }
        else if (n.type == ModGraph::Type::Wasm)
        {
            showSlider (0, "Parameter A (local 3)", n.a, -4.0f, 4.0f);
            showSlider (1, "Parameter B (local 4)", n.b, -4.0f, 4.0f);
            loadWasmBtn.setVisible (true);
        }

        syncing = false;
        resized();
    }

    static juce::String typeName (ModGraph::Type t)
    {
        switch (t)
        {
            case ModGraph::Type::Source:   return "Source";
            case ModGraph::Type::Constant: return "Fixed value";
            case ModGraph::Type::Remap:    return "Remap";
            case ModGraph::Type::Smooth:   return "Smooth";
            case ModGraph::Type::Math:     return "Math";
            case ModGraph::Type::Lfo:      return "LFO";
            case ModGraph::Type::Script:   return "Script";
            case ModGraph::Type::Wasm:     return "WASM module";
            case ModGraph::Type::Sink:     return "Setting";
        }
        return {};
    }

    ModGraph::Node selected() const
    {
        const auto nodes = engine.graph.getNodes();
        return selectedNode >= 0 && selectedNode < (int) nodes.size() ? nodes[(size_t) selectedNode] : ModGraph::Node();
    }

    void deleteSelected()
    {
        if (selectedNode < 0)
            return;
        const int idx = std::exchange (selectedNode, -1);
        engine.performUndoable ("Delete node", [this, idx] { engine.graph.removeNode (idx); });
        syncInspector();
        repaint();
    }

    void setChoices (const juce::StringArray& items)
    {
        opBox.clear (juce::dontSendNotification);
        opBox.addItemList (items, 1);
    }

    void fillNameMenu (juce::PopupMenu& m)
    {
        const auto n = selected();
        if (n.type != ModGraph::Type::Sink)
            return avtext::fillSourceMenu (m, engine.modulation.getAllSourceNames(), 1, n.name);
        std::vector<std::pair<juce::String, juce::PopupMenu>> groups;
        for (int i = 0; i < engine.visual.getNumParams(); ++i)
        {
            const auto& info = engine.visual.getParamInfo (i);
            if (! engine.visual.isParamAvailable (i))
                continue;
            if (groups.empty() || groups.back().first != info.category)
                groups.emplace_back (info.category, juce::PopupMenu());
            groups.back().second.addItem (i + 1, info.name, true, info.id == n.name);
        }
        for (auto& g : groups)
            m.addSubMenu (g.first == "Post FX" ? juce::String ("Style") : g.first, g.second);
    }

    // The value of the chosen node over the last seconds; a remap also shows how it bends what comes in
    void drawScope (juce::Graphics& g) const
    {
        const auto n = selected();
        const bool remap = n.type == ModGraph::Type::Remap;
        g.setColour (avtheme::textMuted);
        g.setFont (avtheme::font (12.0f));
        auto caption = scopeRect.withY (scopeRect.getY() - 20).withHeight (18);
        g.drawText (remap ? "In to out" : "The last seconds", caption, juce::Justification::centredLeft);
        g.setColour (avtheme::accentMod);
        g.drawText ("now " + avtext::number (n.value, 2), caption, juce::Justification::centredRight);
        const auto r = scopeRect.toFloat();
        avtheme::drawWell (g, r);
        const auto in = r.reduced (6.0f);
        if (remap)
        {
            const float lo = juce::jmin (n.c, n.d), span = juce::jmax (0.001f, std::abs (n.d - n.c));
            const auto bent = [&n] (float x) { return n.c + (n.d - n.c) * std::pow (x, juce::jmax (0.05f, n.curve)); };
            const auto line = avanimate::curve (in, 60, [&] (float x) { return (bent (x) - lo) / span; });
            avanimate::drawCurve (g, line, in, avtheme::accentMain);
            const auto nodes = engine.graph.getNodes();
            if (n.in[0] >= 0 && n.in[0] < (int) nodes.size() && std::abs (n.b - n.a) > 1.0e-4f)
            {
                const float x = juce::jlimit (0.0f, 1.0f, (nodes[(size_t) n.in[0]].value - n.a) / (n.b - n.a));
                avanimate::drawLive (g, { in.getX() + x * in.getWidth(), in.getBottom() - juce::jlimit (0.0f, 1.0f, (n.value - lo) / span) * in.getHeight() });
            }
            return;
        }
        float top = 1.0f;
        for (float v : history)
            top = juce::jmax (top, std::abs (v));
        const int size = (int) history.size();
        avanimate::drawCurve (g, avanimate::curve (in, size - 1, [&] (float x) { return std::abs (history[(size_t) ((historyAt + juce::roundToInt (x * (float) (size - 1))) % size)]) / top; }), in, avtheme::accentMod);
    }

    void commitInspectorChange()
    {
        if (syncing || selectedNode < 0)
            return;
        auto nodes = engine.graph.getNodes();
        if (selectedNode >= (int) nodes.size())
            return;
        auto n = nodes[(size_t) selectedNode];
        if (nameBox.isVisible())   n.name  = pickedName;
        if (opBox.isVisible() && n.type == ModGraph::Type::Math) n.op = (ModGraph::Op) juce::jlimit (0, 4, opBox.getSelectedId() - 1);
        if (opBox.isVisible() && n.type == ModGraph::Type::Lfo)  n.b = (float) juce::jlimit (0, 3, opBox.getSelectedId() - 1);
        if (sParam[0].isVisible()) n.a     = (float) sParam[0].getValue();
        if (sParam[1].isVisible()) n.b     = (float) sParam[1].getValue();
        if (sParam[2].isVisible()) n.c     = (float) sParam[2].getValue();
        if (sParam[3].isVisible()) n.d     = (float) sParam[3].getValue();
        if (sParam[4].isVisible()) n.curve = (float) sParam[4].getValue();
        if (scriptBox.isVisible()) n.scriptCode = scriptBox.getText();
        juce::String err;
        engine.graph.updateNode (selectedNode, n, &err);
        if (scriptBox.isVisible())
            engine.setStatus (err.isEmpty() ? "Script is running" : ("Script error: " + err));
        repaint();
    }

    Engine& engine;
    juce::Rectangle<int> canvasRect, inspectorRect, scopeRect;
    std::vector<int> shownValues;
    std::array<float, 120> history {};
    int historyAt = 0, historyOf = -2;
    juce::String pickedName;
    bool dragging = false;
    int selectedNode = 0;
    bool draggingNode = false, draggingCable = false, syncing = false;
    int cableSrcNode = -1;
    juce::Point<float> dragOffset, cableMousePos;

    juce::TextButton addSrcBtn { "+ Source" }, addRemapBtn { "+ Remap" }, addSmoothBtn { "+ Smooth" },
        addMathBtn { "+ Math" }, addLfoBtn { "+ LFO" }, addScriptBtn { "+ Script" }, addWasmBtn { "+ WASM" }, addSinkBtn { "+ Setting" },
        delBtn { "Delete node" }, resetBtn { "Defaults" }, saveBtn { "Export..." }, loadBtn { "Import..." };

    juce::Label inspTitle, lName, lOp, lParam[5];
    PickBox nameBox;
    juce::ComboBox opBox;
    ParamSlider sParam[5];
    juce::TextEditor scriptBox;
    juce::TextButton compileScriptBtn { "Compile Script" }, loadWasmBtn { "Load .wasm File..." };
    std::unique_ptr<juce::FileChooser> chooser;
};
