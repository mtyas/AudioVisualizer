#pragma once
#include "ValueBar.h"

namespace avanimate
{
inline juce::Path curve (juce::Rectangle<float> r, int points, const std::function<float (float)>& y)
{
    juce::Path p;
    for (int i = 0; i <= points; ++i)
    {
        const float x = (float) i / (float) points;
        const juce::Point<float> at (r.getX() + x * r.getWidth(), r.getBottom() - juce::jlimit (0.0f, 1.0f, y (x)) * r.getHeight());
        if (i == 0) p.startNewSubPath (at);
        else        p.lineTo (at);
    }
    return p;
}

inline void drawCurve (juce::Graphics& g, const juce::Path& line, juce::Rectangle<float> r, juce::Colour colour)
{
    auto area = line;
    area.lineTo (r.getRight(), r.getBottom());
    area.lineTo (r.getX(), r.getBottom());
    area.closeSubPath();
    g.setColour (colour.withAlpha (0.13f));
    g.fillPath (area);
    g.setColour (colour);
    g.strokePath (line, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
}

inline void drawHandle (juce::Graphics& g, juce::Point<float> p, bool hot)
{
    const float s = hot ? 5.5f : 4.5f;
    g.setColour (avtheme::bgDark);
    g.fillEllipse (p.x - s, p.y - s, s * 2.0f, s * 2.0f);
    g.setColour (hot ? avtheme::textBright : avtheme::accentMain);
    g.drawEllipse (p.x - s, p.y - s, s * 2.0f, s * 2.0f, 1.8f);
}

inline void drawLive (juce::Graphics& g, juce::Point<float> p)
{
    g.setColour (avtheme::accentMod.withAlpha (0.25f));
    g.fillEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f);
    g.setColour (avtheme::accentMod);
    g.fillEllipse (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f);
}
} // namespace avanimate

class ModulationStudioPanel final : public juce::Component
{
public:
    explicit ModulationStudioPanel (Engine& e, std::function<void()> onPopOut = {})
        : engine (e), popOutCallback (std::move (onPopOut)),
          envView (e), lfoView (e), chaosView (e), seqView (e), audioView (e), remoteView (e),
          views { &envView, &lfoView, &chaosView, &seqView, &audioView, &remoteView },
          matrixContent (e)
    {
        const char* tabNames[numSubTabs] = { "Envelopes", "LFOs", "Chaos", "Sequencers", "Audio input", "OSC & lights" };
        for (int i = 0; i < numSubTabs; ++i)
        {
            subTabBtns[i].setButtonText (tabNames[i]);
            subTabBtns[i].onClick = [this, i] { selectSourceTab (i); };
            addAndMakeVisible (subTabBtns[i]);
            addChildComponent (views[i]);
        }

        for (auto* b : { &addRouteBtn, &defaultRoutesBtn, &clearRoutesBtn })
            addAndMakeVisible (b);
        if (popOutCallback)
            addAndMakeVisible (popOutBtn);

        addRouteBtn.setTooltip ("Add a row, then choose what moves what");
        defaultRoutesBtn.setTooltip ("Replace the rows with the ones a new project starts with");
        clearRoutesBtn.setTooltip ("Remove every row: nothing moves by itself any more");
        popOutBtn.setTooltip ("Show this page in a window of its own, next to the others");
        addRouteBtn.onClick = [this]
        {
            ModRoute r;
            r.source      = "lfo.1";
            r.destination = engine.visual.getLayerPrefix (engine.visual.getLayerStack().ids[0]) + ".opacity";
            engine.performUndoable ("Add a modulation", [this, r] { engine.modulation.addRoute (r); });
            matrixContent.rebuildRows();
            matrixViewport.setViewPositionProportionately (0.0, 1.0);
        };
        defaultRoutesBtn.onClick = [this]
        {
            engine.performUndoable ("Default modulations", [this] { engine.modulation.resetToDefaultRoutes(); });
            matrixContent.rebuildRows();
        };
        clearRoutesBtn.onClick = [this]
        {
            engine.performUndoable ("Remove all modulations", [this] { engine.modulation.clearRoutes(); });
            matrixContent.rebuildRows();
        };
        popOutBtn.onClick = [this] { if (popOutCallback) popOutCallback(); };

        matrixViewport.setViewedComponent (&matrixContent, false);
        matrixViewport.setScrollBarsShown (true, false);
        matrixViewport.setScrollBarThickness (9);
        addAndMakeVisible (matrixViewport);

        selectSourceTab (0);
        matrixContent.rebuildRows();
    }

    void selectSourceTab (int idx)
    {
        activeSubTab = juce::jlimit (0, numSubTabs - 1, idx);
        for (int i = 0; i < numSubTabs; ++i)
        {
            subTabBtns[i].setToggleState (i == activeSubTab, juce::dontSendNotification);
            views[i]->setVisible (i == activeSubTab);
        }
        syncAll();
    }

    void syncAll()
    {
        switch (activeSubTab)
        {
            case 0:  envView.sync(); break;
            case 1:  lfoView.sync(); break;
            case 2:  chaosView.sync(); break;
            case 3:  seqView.sync(); break;
            case 4:  audioView.sync(); break;
            default: remoteView.sync(); break;
        }
        matrixContent.syncRows();
        const bool empty = matrixContent.isEmpty();
        if (std::exchange (shownEmpty, empty) != empty)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        avtheme::drawCard (g, matrixCard, "What moves what", "each row lets one source move one setting");
        g.setColour (avtheme::textMuted);
        if (shownEmpty)
        {
            g.setFont (avtheme::font (13.0f));
            g.drawFittedText ("Nothing moves yet. Add a row here, or right-click any slider on the Compose and Style pages.",
                              matrixViewport.getBounds(), juce::Justification::centred, 2);
            return;
        }
        g.setFont (avtheme::font (11.0f));
        const auto c = MatrixContent::columns ({ matHeader.getX(), 0, matrixContent.getWidth(), 20 });
        const auto cap = [&] (const char* t, juce::Rectangle<int> r) { g.drawText (t, r.withY (matHeader.getY()).withHeight (matHeader.getHeight()), juce::Justification::centredLeft, true); };
        cap ("Source", c.source);
        cap (c.via.getWidth() > 125 ? "Only while (optional)" : "Only while", c.via);
        cap ("Setting it moves", c.dest);
        cap ("Amount", c.amount);
        cap (c.curve.getWidth() > 60 ? "Response" : "Curve", c.curve);
        cap ("+ and -", c.both);
        cap ("Now", c.meter);
    }

    void resized() override
    {
        auto b = getLocalBounds();
        auto tabRow = b.removeFromTop (28);
        for (int i = 0; i < numSubTabs; ++i)
            subTabBtns[i].setBounds (juce::Rectangle<int>::leftTopRightBottom (tabRow.getX() + i * (tabRow.getWidth() + 6) / numSubTabs, tabRow.getY(),
                                                                               tabRow.getX() + (i + 1) * (tabRow.getWidth() + 6) / numSubTabs - 6, tabRow.getBottom()));
        b.removeFromTop (8);
        const auto source = b.removeFromTop (juce::jlimit (252, 400, juce::roundToInt ((float) b.getHeight() * 0.48f)));
        for (auto* v : views)
            v->setBounds (source);
        b.removeFromTop (8);
        matrixCard = b;

        auto r = b.reduced (10, 0).withTrimmedBottom (8);
        auto bar = r.removeFromTop (avtheme::cardHeader + 6);
        const auto place = [&bar] (juce::Component& c, int w) { c.setBounds (bar.removeFromRight (w).withSizeKeepingCentre (w, 24)); bar.removeFromRight (6); };
        if (popOutCallback)
            place (popOutBtn, 100);
        place (clearRoutesBtn, 84);
        place (defaultRoutesBtn, 74);
        place (addRouteBtn, 84);
        matHeader = r.removeFromTop (18);
        matrixViewport.setBounds (r);
        matrixContent.setRowWidth (r.getWidth() - 11);
    }

private:
    using Text = std::function<juce::String (double)>;

    // Everything here may be read by the thread that draws the picture, so changes are made under its lock
    template <typename Fn>
    static void change (Engine& e, Fn&& fn)
    {
        const juce::ScopedLock sl (e.modulation.getLock());
        fn (e.modulation);
    }

    static ValueBar::Setup percent (const char* name, float normal, const char* tip = "") { return { name, 0.0f, 1.0f, normal, 0.0f, {}, {}, 0.0f, tip }; }
    static ValueBar::Setup seconds (const char* name, float lo, float hi, float normal, float middle, const char* tip = "")
    {
        return { name, lo, hi, normal, middle, avtext::timeText, avtext::textTime, 0.0f, tip };
    }

    struct SubView : public juce::Component
    {
        explicit SubView (Engine& e) : engine (e) {}
        std::unique_ptr<ValueBar> bar (ValueBar::Setup s, std::function<float()> get, std::function<void (float)> put)
        {
            auto b = std::make_unique<ValueBar> (engine, std::move (s), std::move (get), [this, put = std::move (put)] (float v)
            {
                const juce::ScopedLock sl (engine.modulation.getLock());
                put (v);
            });
            addAndMakeVisible (*b);
            return b;
        }
        void choices (juce::ComboBox& box, const juce::StringArray& items, const juce::String& tip, std::function<void (int)> put)
        {
            box.addItemList (items, 1);
            box.setTooltip (tip);
            box.onChange = [this, &box, put, tip]
            {
                engine.performUndoable (tip, [&] { const juce::ScopedLock sl (engine.modulation.getLock()); put (box.getSelectedItemIndex()); });
                sync();
            };
            addAndMakeVisible (box);
        }
        void toggle (juce::ToggleButton& t, const juce::String& tip, std::function<void (bool)> put)
        {
            t.setTooltip (tip);
            t.onClick = [this, &t, put, tip]
            {
                engine.performUndoable (t.getButtonText(), [&] { const juce::ScopedLock sl (engine.modulation.getLock()); put (t.getToggleState()); });
                sync();
            };
            addAndMakeVisible (t);
        }
        virtual void sync() = 0;
        static juce::Rectangle<int> column (juce::Rectangle<int> r, int i, int n)
        {
            const int gap = 8, w = r.getWidth() + gap;
            return juce::Rectangle<int>::leftTopRightBottom (r.getX() + i * w / n, r.getY(), r.getX() + (i + 1) * w / n - gap, r.getBottom());
        }
        // Two bars next to each other, taken from the bottom
        static void pair (juce::Rectangle<int>& r, juce::Component* a, juce::Component* b)
        {
            auto row = r.removeFromBottom (24);
            r.removeFromBottom (4);
            if (b == nullptr) { a->setBounds (row); return; }
            a->setBounds (row.removeFromLeft ((row.getWidth() - 5) / 2));
            b->setBounds (row.withTrimmedLeft (5));
        }
        Engine& engine;
    };

    // ---------------- Envelopes ----------------
    // The picture has three grips: the top of the attack, the end of the decay (which is also the sustain level) and the end of the release
    struct EnvPicture final : public juce::Component, public juce::SettableTooltipClient
    {
        EnvPicture (Engine& e, int i) : engine (e), index (i)
        {
            setTooltip ("Drag the circles: attack, decay and sustain, release. Double-click one to reset it. The amber dot is where the envelope is now.");
        }

        struct Shape { float attack, decay, sustain, release, value; int stage; bool holds; };
        Shape read() const
        {
            const juce::ScopedLock sl (engine.modulation.getLock());
            const auto& v = engine.modulation.envs[(size_t) index];
            return { v.attack, v.decay, v.sustain, v.release, v.value, v.stage, v.triggerMode == 1 };
        }

        void sync()
        {
            const auto s = read();
            const float now[] = { s.attack, s.decay, s.sustain, s.release, std::round (s.value * 200.0f), (float) s.stage, s.holds ? 1.0f : 0.0f };
            if (! std::equal (std::begin (now), std::end (now), std::begin (seen)))
            {
                std::copy (std::begin (now), std::end (now), std::begin (seen));
                repaint();
            }
        }

        static constexpr float maxA = 1.5f, maxD = 2.0f, maxR = 2.5f;
        juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (8.0f, 9.0f); }
        struct Points { juce::Point<float> start, top, sustain, held, end; };
        Points points (const Shape& s) const
        {
            const auto r = area();
            const float w = r.getWidth();
            const float a = std::sqrt (s.attack / maxA) * w * 0.27f, d = std::sqrt (s.decay / maxD) * w * 0.27f,
                        h = s.holds ? w * 0.14f : 0.0f, e = std::sqrt (s.release / maxR) * w * 0.30f;
            const float y = r.getBottom() - s.sustain * r.getHeight();
            return { r.getBottomLeft(), { r.getX() + a, r.getY() }, { r.getX() + a + d, y }, { r.getX() + a + d + h, y }, { r.getX() + a + d + h + e, r.getBottom() } };
        }

        void paint (juce::Graphics& g) override
        {
            avtheme::drawWell (g, getLocalBounds().toFloat());
            const auto s = read();
            const auto p = points (s);
            const auto r = area();
            juce::Path line;
            line.startNewSubPath (p.start);
            for (auto q : { p.top, p.sustain, p.held, p.end })
                line.lineTo (q);
            auto fill = line;
            fill.closeSubPath();
            g.setColour (avtheme::accentMain.withAlpha (0.13f));
            g.fillPath (fill);
            g.setColour (avtheme::accentMain);
            g.strokePath (line, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
            const int near = isMouseOverOrDragging() ? grip : -1;
            avanimate::drawHandle (g, p.top, near == 0);
            avanimate::drawHandle (g, p.sustain, near == 1);
            avanimate::drawHandle (g, p.end, near == 2);
            if (s.stage != 0)
            {
                const float y = r.getBottom() - s.value * r.getHeight();
                const auto on = [y] (juce::Point<float> from, juce::Point<float> to)
                {
                    const float dy = to.y - from.y;
                    return juce::Point<float> (std::abs (dy) < 0.5f ? from.x : from.x + (to.x - from.x) * juce::jlimit (0.0f, 1.0f, (y - from.y) / dy), y);
                };
                avanimate::drawLive (g, s.stage == 1 ? on (p.start, p.top) : s.stage == 2 ? on (p.top, p.sustain)
                                      : s.stage == 3 ? juce::Point<float> ((p.sustain.x + p.held.x) * 0.5f, y) : on ({ p.held.x, juce::jmin (p.held.y, y) }, p.end));
            }
        }

        int nearest (juce::Point<float> m) const
        {
            const auto p = points (read());
            const float d[] = { m.getDistanceFrom (p.top), m.getDistanceFrom (p.sustain), m.getDistanceFrom (p.end) };
            return (int) std::distance (std::begin (d), std::min_element (std::begin (d), std::end (d)));
        }

        void mouseMove (const juce::MouseEvent& e) override { if (const int n = nearest (e.position); std::exchange (grip, n) != n) repaint(); }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            grip = nearest (e.position);
            const auto p = points (read());
            offset = (grip == 0 ? p.top : grip == 1 ? p.sustain : p.end) - e.position;
            engine.beginEdit();
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            const auto s = read();
            const auto p = points (s);
            const auto r = area();
            const auto m = e.position + offset;
            const float w = r.getWidth();
            const auto time = [] (float x, float share, float longest) { const float q = juce::jlimit (0.0f, 1.0f, x / share); return q * q * longest; };
            change (engine, [&] (ModulationSystem& mod)
            {
                auto& v = mod.envs[(size_t) index];
                if (grip == 0) v.attack = juce::jmax (0.002f, time (m.x - r.getX(), w * 0.27f, maxA));
                if (grip == 1)
                {
                    v.decay = juce::jmax (0.01f, time (m.x - p.top.x, w * 0.27f, maxD));
                    v.sustain = juce::jlimit (0.0f, 1.0f, (r.getBottom() - m.y) / r.getHeight());
                }
                if (grip == 2) v.release = juce::jmax (0.01f, time (m.x - p.held.x, w * 0.30f, maxR));
            });
            repaint();
        }
        void mouseUp (const juce::MouseEvent&) override { engine.endEdit ("Envelope " + juce::String (index + 1)); }
        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            engine.performUndoable ("Reset envelope " + juce::String (index + 1), [this]
            {
                change (engine, [this] (ModulationSystem& mod)
                {
                    const EnvelopeParams normal;
                    auto& v = mod.envs[(size_t) index];
                    if (grip == 0) v.attack = normal.attack;
                    if (grip == 1) { v.decay = normal.decay; v.sustain = normal.sustain; }
                    if (grip == 2) v.release = normal.release;
                });
            });
        }

        Engine& engine;
        const int index;
        int grip = -1;
        juce::Point<float> offset;
        float seen[7] {};
    };

    struct EnvSubView final : public SubView
    {
        explicit EnvSubView (Engine& e) : SubView (e)
        {
            for (int i = 0; i < 4; ++i)
            {
                auto& c = cards[i];
                auto& v = engine.modulation.envs[(size_t) i];
                choices (c.trigger, { "On each hit", "While a MIDI note is held", "On the DAW's beat", "When the bass is loud", "Over and over" }, "What starts the envelope", [&v] (int n) { v.triggerMode = n; });
                c.picture = std::make_unique<EnvPicture> (e, i);
                addAndMakeVisible (*c.picture);
                c.attack  = bar (seconds ("Attack", 0.002f, 1.5f, 0.015f, 0.2f), [&v] { return v.attack; }, [&v] (float x) { v.attack = x; });
                c.decay   = bar (seconds ("Decay", 0.01f, 2.0f, 0.25f, 0.4f), [&v] { return v.decay; }, [&v] (float x) { v.decay = x; });
                c.sustain = bar (percent ("Sustain", 0.2f), [&v] { return v.sustain; }, [&v] (float x) { v.sustain = x; });
                c.release = bar (seconds ("Release", 0.01f, 2.5f, 0.35f, 0.5f), [&v] { return v.release; }, [&v] (float x) { v.release = x; });
                c.threshold = bar (percent ("Starts above", 0.25f, "How strong a hit, or how loud the bass, must be to start the envelope"), [&v] { return v.threshold; }, [&v] (float x) { v.threshold = x; });
                c.signal = engine.bus.find ("env." + juce::String (i + 1));
            }
        }

        void sync() override
        {
            for (int i = 0; i < 4; ++i)
            {
                auto& c = cards[i];
                const int mode = engine.modulation.envs[(size_t) i].triggerMode;
                c.trigger.setSelectedItemIndex (mode, juce::dontSendNotification);
                for (auto* b : { c.attack.get(), c.decay.get(), c.sustain.get(), c.release.get(), c.threshold.get() })
                    b->sync();
                const bool listens = mode == 0 || mode == 3;
                if (c.threshold->isEnabled() != listens)
                {
                    c.threshold->setEnabled (listens);
                    c.threshold->setAlpha (listens ? 1.0f : 0.35f);
                }
                c.picture->sync();
            }
        }

        void paint (juce::Graphics& g) override
        {
            for (int i = 0; i < 4; ++i)
                avtheme::drawCard (g, column (getLocalBounds(), i, 4), "Envelope " + juce::String (i + 1));
        }

        void resized() override
        {
            for (int i = 0; i < 4; ++i)
            {
                auto& c = cards[i];
                auto r = column (getLocalBounds(), i, 4).reduced (8, 0).withTrimmedTop (avtheme::cardHeader).withTrimmedBottom (4);
                c.trigger.setBounds (r.removeFromTop (24));
                r.removeFromTop (5);
                pair (r, c.threshold.get(), nullptr);
                pair (r, c.sustain.get(), c.release.get());
                pair (r, c.attack.get(), c.decay.get());
                c.picture->setBounds (r);
            }
        }

        struct Card
        {
            juce::ComboBox trigger;
            std::unique_ptr<EnvPicture> picture;
            std::unique_ptr<ValueBar> attack, decay, sustain, release, threshold;
            int signal = -1;
        } cards[4];
    };

    // ---------------- LFOs ----------------
    struct LfoPicture final : public juce::Component, public juce::SettableTooltipClient
    {
        LfoPicture (Engine& e, int i) : engine (e), index (i)
        {
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            setTooltip ("Two rounds of the LFO. Drag up or down: depth, sideways: where it starts. Double-click to reset. The amber dot is where it is now.");
        }

        LfoParams read() const { const juce::ScopedLock sl (engine.modulation.getLock()); return engine.modulation.lfos[(size_t) index]; }

        static float wave (int shape, float x) // x in rounds
        {
            const auto rnd = [] (int n) { const float s = std::sin ((float) n * 78.233f + 4.1f) * 43758.547f; return s - std::floor (s); };
            const float p = x - std::floor (x);
            const int n = (int) std::floor (x);
            switch (shape)
            {
                case 0: return 0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * p);
                case 1: return 1.0f - std::abs (2.0f * p - 1.0f);
                case 2: return 1.0f - p;
                case 3: return p;
                case 4: return p < 0.5f ? 1.0f : 0.0f;
                case 5: return rnd (n);
                case 6: { const float s = p * p * (3.0f - 2.0f * p); return rnd (n) + (rnd (n + 1) - rnd (n)) * s; }
                default: return std::pow (1.0f - p, 4.0f);
            }
        }

        void sync()
        {
            const auto l = read();
            const float now[] = { (float) l.shape, l.depth, l.phaseOffset, std::round ((float) l.phase * 300.0f), std::round (l.value * 200.0f) };
            if (! std::equal (std::begin (now), std::end (now), std::begin (seen)))
            {
                std::copy (std::begin (now), std::end (now), std::begin (seen));
                repaint();
            }
        }

        void paint (juce::Graphics& g) override
        {
            avtheme::drawWell (g, getLocalBounds().toFloat());
            const auto r = getLocalBounds().toFloat().reduced (6.0f, 8.0f);
            const auto l = read();
            const bool random = l.shape == 5 || l.shape == 6;
            const float rounds = random ? 8.0f : 2.0f;
            g.setColour (avtheme::borderSoft);
            g.drawVerticalLine (juce::roundToInt (r.getCentreX()), r.getY(), r.getBottom());
            avanimate::drawCurve (g, avanimate::curve (r, 240, [&] (float x) { return wave (l.shape, x * rounds + l.phaseOffset) * l.depth; }), r, avtheme::accentMain);
            // A random shape never repeats, so only its height is known
            const float x = random ? r.getRight() - 5.0f : r.getX() + (float) l.phase * 0.5f * r.getWidth();
            avanimate::drawLive (g, { x, r.getBottom() - juce::jlimit (0.0f, 1.0f, l.value) * r.getHeight() });
        }

        void mouseDown (const juce::MouseEvent&) override { start = read(); engine.beginEdit(); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
            const bool sideways = std::abs (e.getDistanceFromDragStartX()) > 6;
            change (engine, [&] (ModulationSystem& m)
            {
                auto& l = m.lfos[(size_t) index];
                l.depth = juce::jlimit (0.0f, 1.0f, start.depth - fine * (float) e.getDistanceFromDragStartY() / (float) juce::jmax (1, getHeight() - 16));
                if (sideways && l.shape != 5 && l.shape != 6)
                {
                    const float p = start.phaseOffset - fine * 2.0f * (float) e.getDistanceFromDragStartX() / (float) juce::jmax (1, getWidth());
                    l.phaseOffset = p - std::floor (p);
                }
            });
            repaint();
        }
        void mouseUp (const juce::MouseEvent&) override { engine.endEdit ("LFO " + juce::String (index + 1)); }
        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            engine.performUndoable ("Reset LFO " + juce::String (index + 1), [this]
            {
                change (engine, [this] (ModulationSystem& m) { m.lfos[(size_t) index].depth = 1.0f; m.lfos[(size_t) index].phaseOffset = 0.0f; });
            });
        }

        Engine& engine;
        const int index;
        LfoParams start;
        float seen[5] {};
    };

    struct LfoSubView final : public SubView
    {
        explicit LfoSubView (Engine& e) : SubView (e)
        {
            for (int i = 0; i < 4; ++i)
            {
                auto& c = cards[i];
                auto& l = engine.modulation.lfos[(size_t) i];
                choices (c.shape, { "Sine", "Triangle", "Falling saw", "Rising saw", "Square", "Random steps", "Smooth random", "Pulse" }, "LFO shape", [&l] (int n) { l.shape = n; });
                choices (c.length, { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" }, "Length of one round", [&l] (int n) { l.syncDiv = n; });
                c.tempo.setButtonText ("Tempo");
                toggle (c.tempo, "Follow the tempo instead of running at its own speed", [&l] (bool on) { l.tempoSync = on; });
                c.picture = std::make_unique<LfoPicture> (e, i);
                addAndMakeVisible (*c.picture);
                c.rate   = bar ({ "Rate", 0.02f, 16.0f, 0.5f, 1.0f, avtext::hertzText, avtext::textHertz }, [&l] { return l.rateHz; }, [&l] (float x) { l.rateHz = x; });
                c.depth  = bar (percent ("Depth", 1.0f), [&l] { return l.depth; }, [&l] (float x) { l.depth = x; });
                c.phase  = bar ({ "Start", 0.0f, 1.0f, 0.0f, 0.0f, [] (double v) { return avtext::valueText (avtext::Unit::Turn, v); },
                                  [] (const juce::String& t) { return avtext::textValue (avtext::Unit::Turn, t); }, 0.0f, "Where in the round it starts" }, [&l] { return l.phaseOffset; }, [&l] (float x) { l.phaseOffset = x; });
                c.smooth = bar (seconds ("Smooth", 0.002f, 0.5f, 0.05f, 0.1f, "Rounds off jumps"), [&l] { return l.smooth; }, [&l] (float x) { l.smooth = x; });
            }
        }

        void sync() override
        {
            for (int i = 0; i < 4; ++i)
            {
                auto& c = cards[i];
                const auto& l = engine.modulation.lfos[(size_t) i];
                c.shape.setSelectedItemIndex (l.shape, juce::dontSendNotification);
                c.length.setSelectedItemIndex (l.syncDiv, juce::dontSendNotification);
                c.tempo.setToggleState (l.tempoSync, juce::dontSendNotification);
                c.length.setVisible (l.tempoSync);
                c.rate->setVisible (! l.tempoSync);
                for (auto* b : { c.rate.get(), c.depth.get(), c.phase.get(), c.smooth.get() })
                    b->sync();
                c.phase->setAlpha (l.shape == 5 || l.shape == 6 ? 0.35f : 1.0f);
                c.picture->sync();
            }
        }

        void paint (juce::Graphics& g) override
        {
            for (int i = 0; i < 4; ++i)
                avtheme::drawCard (g, column (getLocalBounds(), i, 4), "LFO " + juce::String (i + 1));
        }

        void resized() override
        {
            for (int i = 0; i < 4; ++i)
            {
                auto& c = cards[i];
                auto r = column (getLocalBounds(), i, 4).reduced (8, 0).withTrimmedTop (avtheme::cardHeader).withTrimmedBottom (4);
                c.shape.setBounds (r.removeFromTop (24));
                r.removeFromTop (5);
                pair (r, c.phase.get(), c.smooth.get());
                pair (r, c.depth.get(), nullptr);
                auto row = r.removeFromBottom (24);
                r.removeFromBottom (4);
                c.tempo.setBounds (row.removeFromLeft (82));
                c.rate->setBounds (row);
                c.length.setBounds (row);
                c.picture->setBounds (r);
            }
        }

        struct Card
        {
            juce::ComboBox shape, length;
            juce::ToggleButton tempo;
            std::unique_ptr<LfoPicture> picture;
            std::unique_ptr<ValueBar> rate, depth, phase, smooth;
        } cards[4];
    };

    // ---------------- Chaos ----------------
    struct ChaosSubView final : public SubView
    {
        explicit ChaosSubView (Engine& e) : SubView (e)
        {
            auto& ch = engine.modulation.chaos;
            const auto plain = [] (double v) { return avtext::number (v, 2); };
            const auto read = [] (const juce::String& t) { return t.replaceCharacter (',', '.').getDoubleValue(); };
            bars[0] = bar ({ "Speed", 0.05f, 4.0f, 1.0f, 1.0f, [] (double v) { return avtext::valueText (avtext::Unit::Times, v); }, read, 0.0f, "How fast everything here moves" }, [&ch] { return ch.speed; }, [&ch] (float x) { ch.speed = x; });
            bars[1] = bar ({ "Lorenz tightness", 2.0f, 25.0f, 10.0f, 0.0f, plain, read, 0.0f, "Sigma: how closely the path hugs its two loops" }, [&ch] { return ch.sigma; }, [&ch] (float x) { ch.sigma = x; });
            bars[2] = bar ({ "Lorenz energy", 8.0f, 50.0f, 28.0f, 0.0f, plain, read, 0.0f, "Rho: below about 24 the path settles down, above it never repeats" }, [&ch] { return ch.rho; }, [&ch] (float x) { ch.rho = x; });
            bars[3] = bar (percent ("Duffing push", 0.35f, "How hard the Duffing swing is pushed"), [&ch] { return ch.duffingDrive; }, [&ch] (float x) { ch.duffingDrive = x; });
            for (int i = 0; i < 7; ++i)
                signals[i] = engine.bus.find (ids()[i]);
        }

        static const char* const* ids()
        {
            static const char* const s[] = { "chaos.lorenzX", "chaos.lorenzY", "chaos.lorenzZ", "chaos.rossler", "chaos.duffing", "chaos.drift1", "chaos.drift2" };
            return s;
        }

        void sync() override
        {
            for (auto& b : bars)
                b->sync();
            repaint (scope);
            repaint (meters);
        }

        void paint (juce::Graphics& g) override
        {
            avtheme::drawCard (g, cards[0], "Lorenz path", "X across, Z up");
            avtheme::drawCard (g, cards[1], "Settings");
            avtheme::drawCard (g, cards[2], "Sources now");
            const auto plot = scope.toFloat();
            avtheme::drawWell (g, plot);
            {
                const auto in = plot.reduced (8.0f);
                const juce::ScopedLock sl (engine.modulation.getLock());
                const auto& ch = engine.modulation.chaos;
                juce::Point<float> last;
                for (int i = 0; i < ChaosParams::kTrailLen; ++i)
                {
                    const auto idx = (size_t) ((ch.trailHead + i) % ChaosParams::kTrailLen);
                    const juce::Point<float> p (in.getX() + ch.trailX[idx] * in.getWidth(), in.getBottom() - ch.trailY[idx] * in.getHeight());
                    if (i > 0)
                    {
                        g.setColour (avtheme::accentMain.withAlpha (0.1f + 0.9f * (float) i / ChaosParams::kTrailLen));
                        g.drawLine ({ last, p }, 1.6f);
                    }
                    last = p;
                }
                avanimate::drawLive (g, last);
            }
            g.setFont (avtheme::font (12.0f));
            for (int i = 0; i < 7; ++i)
            {
                auto row = SubView::column (meters.withTrimmedTop (i * meters.getHeight() / 7).withHeight (meters.getHeight() / 7), 0, 1);
                g.setColour (avtheme::textNormal);
                g.drawText (avtext::sourceName (ids()[i]), row.removeFromLeft (92), juce::Justification::centredLeft);
                avtheme::drawMeter (g, row.withSizeKeepingCentre (row.getWidth(), 7).toFloat(), engine.bus.get (signals[i]), avtheme::accentMod);
            }
        }

        void resized() override
        {
            for (int i = 0; i < 3; ++i)
                cards[i] = column (getLocalBounds(), i, 3);
            scope = cards[0].reduced (10, 0).withTrimmedTop (avtheme::cardHeader + 2).withTrimmedBottom (10);
            meters = cards[2].reduced (12, 0).withTrimmedTop (avtheme::cardHeader + 2).withTrimmedBottom (10);
            auto r = cards[1].reduced (10, 0).withTrimmedTop (avtheme::cardHeader + 2);
            for (auto& b : bars)
            {
                b->setBounds (r.removeFromTop (28));
                r.removeFromTop (6);
            }
        }

        juce::Rectangle<int> cards[3], scope, meters;
        std::unique_ptr<ValueBar> bars[4];
        int signals[7] {};
    };

    // ---------------- Step sequencers ----------------
    struct StepsPicture final : public juce::Component, public juce::SettableTooltipClient
    {
        StepsPicture (Engine& e, int i) : engine (e), index (i)
        {
            setTooltip ("Draw the steps with the mouse. Double-click a step to empty it. The amber step is playing now.");
            setMouseCursor (juce::MouseCursor::CrosshairCursor);
        }

        void sync()
        {
            const juce::ScopedLock sl (engine.modulation.getLock());
            const auto& s = engine.modulation.seqs[(size_t) index];
            const int value = juce::roundToInt (s.value * 200.0f);
            if (s.steps != seen || s.currentStep != step || s.numSteps != count || value != level)
            {
                seen = s.steps;
                step = s.currentStep;
                count = s.numSteps;
                level = value;
                repaint();
            }
        }

        juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (4.0f, 5.0f); }

        void paint (juce::Graphics& g) override
        {
            avtheme::drawWell (g, getLocalBounds().toFloat());
            const auto r = area();
            const float w = r.getWidth() / 16.0f;
            for (int i = 0; i < 16; ++i)
            {
                const auto cell = juce::Rectangle<float> (r.getX() + (float) i * w + 1.5f, r.getY(), w - 3.0f, r.getHeight());
                const bool used = i < count;
                g.setColour (avtheme::bgCard.withAlpha (i % 4 == 0 ? 1.0f : 0.6f));
                g.fillRect (cell);
                g.setColour (! used ? avtheme::textMuted.withAlpha (0.18f) : i == step ? avtheme::accentMod : avtheme::accentMain.withAlpha (i == hover ? 1.0f : 0.75f));
                g.fillRect (cell.withTop (cell.getBottom() - juce::jmax (1.5f, juce::jlimit (0.0f, 1.0f, seen[(size_t) i]) * cell.getHeight())));
            }
            g.setColour (avtheme::accentMod.withAlpha (0.6f)); // the value going out, glide included
            g.fillRect (r.getX(), r.getBottom() - (float) level / 200.0f * r.getHeight() - 0.5f, r.getWidth(), 1.0f);
            if (hover >= 0)
            {
                const auto label = r.withHeight (17.0f).withWidth (74.0f).withX (juce::jlimit (r.getX(), r.getRight() - 74.0f, r.getX() + ((float) hover + 0.5f) * w - 37.0f));
                g.setColour (avtheme::bgDark.withAlpha (0.85f));
                g.fillRoundedRectangle (label, 4.0f);
                g.setColour (avtheme::textBright);
                g.setFont (avtheme::font (11.0f));
                g.drawText (juce::String (hover + 1) + ":  " + avtext::valueText (avtext::Unit::Percent, seen[(size_t) hover]), label, juce::Justification::centred, false);
            }
        }

        int stepAt (float x) const { return juce::jlimit (0, 15, (int) ((x - area().getX()) / area().getWidth() * 16.0f)); }
        void mouseMove (const juce::MouseEvent& e) override { hover = stepAt (e.position.x); repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { engine.beginEdit(); last = e.position; draw (e.position); }
        void mouseDrag (const juce::MouseEvent& e) override { draw (e.position); }
        void mouseUp (const juce::MouseEvent&) override { engine.endEdit ("Draw steps"); }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const auto i = (size_t) stepAt (e.position.x);
            engine.performUndoable ("Empty a step", [&] { change (engine, [&] (ModulationSystem& m) { m.seqs[(size_t) index].steps[i] = 0.0f; }); });
        }

        // Quick strokes don't leave gaps
        void draw (juce::Point<float> to)
        {
            const auto r = area();
            const int a = stepAt (last.x), b = stepAt (to.x);
            change (engine, [&] (ModulationSystem& m)
            {
                for (int i = juce::jmin (a, b); i <= juce::jmax (a, b); ++i)
                {
                    const float t = a == b ? 1.0f : (float) (i - a) / (float) (b - a);
                    m.seqs[(size_t) index].steps[(size_t) i] = juce::jlimit (0.0f, 1.0f, (r.getBottom() - (last.y + (to.y - last.y) * t)) / r.getHeight());
                }
            });
            last = to;
            hover = b;
            sync();
        }

        Engine& engine;
        const int index;
        std::array<float, 16> seen {};
        int step = -1, count = 16, level = 0, hover = -1;
        juce::Point<float> last;
    };

    struct SeqSubView final : public SubView
    {
        explicit SeqSubView (Engine& e) : SubView (e)
        {
            for (int i = 0; i < 2; ++i)
            {
                auto& c = cards[i];
                auto& s = engine.modulation.seqs[(size_t) i];
                c.picture = std::make_unique<StepsPicture> (e, i);
                addAndMakeVisible (*c.picture);
                c.tempo.setButtonText ("Tempo");
                toggle (c.tempo, "Follow the tempo instead of running at its own speed", [&s] (bool on) { s.tempoSync = on; });
                choices (c.length, { "1/16", "1/8", "1/4", "1/2", "1 bar" }, "Length of one step", [&s] (int n) { s.syncDiv = n; });
                choices (c.direction, { "Forwards", "Backwards", "Back and forth", "Random" }, "Order of the steps", [&s] (int n) { s.direction = n; });
                c.rate  = bar ({ "Rate", 0.1f, 20.0f, 4.0f, 3.0f, avtext::hertzText, avtext::textHertz, 0.0f, "Steps per second" }, [&s] { return s.rateHz; }, [&s] (float x) { s.rateHz = x; });
                c.steps = bar ({ "Steps", 1.0f, 16.0f, 16.0f, 0.0f, [] (double v) { return avtext::number (v, 0); }, [] (const juce::String& t) { return t.getDoubleValue(); }, 1.0f, "How many steps are played" },
                               [&s] { return (float) s.numSteps; }, [&s] (float x) { s.numSteps = juce::roundToInt (x); });
                c.glide = bar (percent ("Glide", 0.15f, "Slide from step to step instead of jumping"), [&s] { return s.glide; }, [&s] (float x) { s.glide = x; });
                c.random.setButtonText ("Random");
                c.random.setTooltip ("New random steps");
                c.random.onClick = [this, &s]
                {
                    engine.performUndoable ("Random steps", [&]
                    {
                        const juce::ScopedLock sl (engine.modulation.getLock());
                        for (float& v : s.steps)
                            v = juce::Random::getSystemRandom().nextFloat();
                    });
                };
                addAndMakeVisible (c.random);
            }
        }

        void sync() override
        {
            for (int i = 0; i < 2; ++i)
            {
                auto& c = cards[i];
                const auto& s = engine.modulation.seqs[(size_t) i];
                c.tempo.setToggleState (s.tempoSync, juce::dontSendNotification);
                c.length.setSelectedItemIndex (s.syncDiv, juce::dontSendNotification);
                c.direction.setSelectedItemIndex (s.direction, juce::dontSendNotification);
                c.length.setVisible (s.tempoSync);
                c.rate->setVisible (! s.tempoSync);
                for (auto* b : { c.rate.get(), c.steps.get(), c.glide.get() })
                    b->sync();
                c.picture->sync();
            }
        }

        void paint (juce::Graphics& g) override
        {
            for (int i = 0; i < 2; ++i)
                avtheme::drawCard (g, column (getLocalBounds(), i, 2), "Sequencer " + juce::String (i + 1));
        }

        void resized() override
        {
            for (int i = 0; i < 2; ++i)
            {
                auto& c = cards[i];
                auto r = column (getLocalBounds(), i, 2);
                c.random.setBounds (r.withHeight (avtheme::cardHeader).removeFromRight (88).withSizeKeepingCentre (72, 22));
                r = r.reduced (8, 0).withTrimmedTop (avtheme::cardHeader).withTrimmedBottom (8);
                auto row = r.removeFromBottom (24);
                r.removeFromBottom (6);
                c.tempo.setBounds (row.removeFromLeft (82));
                const int w = (row.getWidth() - 18) / 4;
                c.length.setBounds (row.removeFromLeft (w - 16));
                c.rate->setBounds (c.length.getBounds());
                row.removeFromLeft (6);
                c.direction.setBounds (row.removeFromLeft (w + 34));
                row.removeFromLeft (6);
                c.steps->setBounds (row.removeFromLeft (w - 9));
                row.removeFromLeft (6);
                c.glide->setBounds (row);
                c.picture->setBounds (r);
            }
        }

        struct Card
        {
            std::unique_ptr<StepsPicture> picture;
            juce::ToggleButton tempo;
            juce::ComboBox length, direction;
            std::unique_ptr<ValueBar> rate, steps, glide;
            juce::TextButton random;
        } cards[2];
    };

    // ---------------- Audio input ----------------
    // The bands of what comes in, with the input filter drawn over them: drag its dot
    struct InputPicture final : public juce::Component, public juce::SettableTooltipClient
    {
        explicit InputPicture (Engine& e) : engine (e)
        {
            for (int i = 0; i < 16; ++i)
                bandIdx[i] = engine.bus.find ("band." + juce::String (i));
            setTooltip ("What the plugin hears, low to high. With a filter on, drag the dot sideways to choose what it listens to.");
        }

        static constexpr float lowest = 30.0f, highest = 16000.0f;
        juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (8.0f, 8.0f).withTrimmedBottom (14.0f); }
        float xOf (float hz) const { return area().getX() + area().getWidth() * std::log (hz / lowest) / std::log (highest / lowest); }

        // Size of the two-pole filter in the analyser at a frequency
        static float response (int type, float hz, float cutoff)
        {
            const float w = hz / cutoff, d = std::sqrt ((1 - w * w) * (1 - w * w) + 2.0f * w * w);
            return type == 1 ? 1.0f / d : type == 2 ? w * w / d : type == 3 ? 1.41421f * w / d : 1.0f;
        }

        void sync()
        {
            bool moved = std::exchange (type, engine.analyzer.filterType.load()) != type;
            moved = std::exchange (cutoff, engine.analyzer.cutoffHz.load()) != cutoff || moved;
            for (int i = 0; i < 16; ++i)
            {
                const int v = juce::roundToInt (juce::jlimit (0.0f, 1.0f, engine.bus.get (bandIdx[i])) * 300.0f);
                moved = std::exchange (shown[i], v) != v || moved;
            }
            if (moved)
                repaint();
        }

        void paint (juce::Graphics& g) override
        {
            avtheme::drawWell (g, getLocalBounds().toFloat());
            const auto r = area();
            g.setFont (avtheme::font (10.5f));
            for (int hz : { 100, 1000, 10000 })
            {
                const float x = xOf ((float) hz);
                g.setColour (avtheme::border);
                g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
                g.setColour (avtheme::textMuted);
                g.drawText (hz < 1000 ? juce::String (hz) : juce::String (hz / 1000) + "k", juce::Rectangle<float> (x - 20.0f, r.getBottom() + 3.0f, 40.0f, 13.0f), juce::Justification::centred, false);
            }
            const float w = r.getWidth() / 16.0f;
            g.setColour (avtheme::accentMod.withAlpha (0.75f));
            for (int i = 0; i < 16; ++i)
            {
                const float h = juce::jmax (1.0f, (float) shown[i] / 300.0f * r.getHeight());
                g.fillRect (r.getX() + (float) i * w + 1.5f, r.getBottom() - h, w - 3.0f, h);
            }
            if (type != 0)
            {
                avanimate::drawCurve (g, avanimate::curve (r, 160, [&] (float x) { return 0.92f * response (type, lowest * std::pow (highest / lowest, x), cutoff); }), r, avtheme::accentMain);
                avanimate::drawHandle (g, dot(), isMouseOverOrDragging());
            }
        }

        juce::Point<float> dot() const
        {
            const auto r = area();
            return { juce::jlimit (r.getX(), r.getRight(), xOf (cutoff)), r.getBottom() - 0.92f * response (type, cutoff, cutoff) * r.getHeight() };
        }

        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            engine.beginEdit();
            grab = std::abs (dot().x - e.position.x) < 14.0f ? dot().x - e.position.x : 0.0f;
            mouseDrag (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (type == 0)
                return;
            const float x = juce::jlimit (0.0f, 1.0f, (e.position.x + grab - area().getX()) / area().getWidth());
            engine.analyzer.cutoffHz = lowest * std::pow (highest / lowest, x);
            sync();
        }
        void mouseUp (const juce::MouseEvent&) override { engine.endEdit ("Input filter"); }

        Engine& engine;
        int bandIdx[16] {}, shown[16] {}, type = -1;
        float cutoff = 0.0f, grab = 0.0f;
    };

    struct AudioPreSubView final : public SubView
    {
        explicit AudioPreSubView (Engine& e) : SubView (e), picture (e)
        {
            auto& a = engine.analyzer;
            choices (sourceBox, { "Middle (left + right)", "Sides (left - right)", "Left", "Right", "Sidechain 1", "Sidechain 2" }, "What to listen to", [&a] (int n) { a.source = n; });
            choices (filterBox, { "No filter", "Lows only (low-pass)", "Highs only (high-pass)", "One area (band-pass)" }, "Filter what is listened to", [&a] (int n) { a.filterType = n; });
            const auto ms = [] (double v) { return avtext::timeText (v / 1000.0); };
            const auto fromMs = [] (const juce::String& t) { return avtext::textTime (t) * 1000.0; };
            cutoff  = bar ({ "Filter frequency", 20.0f, 20000.0f, 1000.0f, 1000.0f, avtext::hertzText, avtext::textHertz }, [&a] { return a.cutoffHz.load(); }, [&a] (float x) { a.cutoffHz = x; });
            attack  = bar ({ "Envelope attack", 0.5f, 200.0f, 5.0f, 20.0f, ms, fromMs, 0.0f, "How quickly the sound envelope rises" }, [&a] { return a.attackMs.load(); }, [&a] (float x) { a.attackMs = x; });
            release = bar ({ "Envelope release", 10.0f, 2000.0f, 150.0f, 200.0f, ms, fromMs, 0.0f, "How slowly the sound envelope falls" }, [&a] { return a.releaseMs.load(); }, [&a] (float x) { a.releaseMs = x; });
            sens    = bar ({ "Hits must stand out", 1.05f, 4.0f, 1.8f, 0.0f, [] (double v) { return avtext::valueText (avtext::Unit::Times, v); }, [] (const juce::String& t) { return t.replaceCharacter (',', '.').getDoubleValue(); }, 0.0f,
                             "How much louder than the rest a hit must be. Lower: more hits are noticed" }, [&a] { return a.transientSensitivity.load(); }, [&a] (float x) { a.transientSensitivity = x; });
            followBtn.setTooltip ("Tempo clocks, tempo-synced LFOs and sequencers and beat envelopes follow the beat of the music "
                                  "instead of your DAW's. Until a steady beat is heard they keep to the DAW. Saved with your project.");
            followBtn.onClick = [this] { engine.followMusic = followBtn.getToggleState(); };
            addAndMakeVisible (followBtn);
            addAndMakeVisible (picture);
        }

        void sync() override
        {
            sourceBox.setSelectedItemIndex (engine.analyzer.source.load(), juce::dontSendNotification);
            const int type = engine.analyzer.filterType.load();
            filterBox.setSelectedItemIndex (type, juce::dontSendNotification);
            followBtn.setToggleState (engine.followMusic.load(), juce::dontSendNotification);
            for (auto* b : { cutoff.get(), attack.get(), release.get(), sens.get() })
                b->sync();
            cutoff->setAlpha (type != 0 ? 1.0f : 0.35f);
            picture.sync();

            const auto& music = engine.analyzer.music;
            const int key = music.heardKey.load();
            const auto now = (music.heardBeat.load() ? avtext::number (engine.bus.get (bpmIdx), 1) + " BPM" : juce::String ("no steady beat"))
                             + ",  " + (key >= 0 ? juce::String (MusicTracker::noteName (key % 12)) + (key >= 12 ? " minor" : " major") : juce::String ("no key yet"));
            if (now != heard)
            {
                heard = now;
                repaint();
            }
        }

        void paint (juce::Graphics& g) override
        {
            avtheme::drawCard (g, cards[0], "Listening to");
            avtheme::drawCard (g, cards[1], "Heard in the music", heard);
        }

        void resized() override
        {
            auto b = getLocalBounds();
            cards[0] = b.removeFromLeft (juce::jlimit (320, 420, b.getWidth() / 3));
            cards[1] = b.withTrimmedLeft (8);
            auto r = cards[0].reduced (10, 0).withTrimmedTop (avtheme::cardHeader + 2).withTrimmedBottom (8);
            const int h = juce::jmin (30, (r.getHeight() - 6 * 5) / 7);
            for (juce::Component* c : std::initializer_list<juce::Component*> { &sourceBox, &filterBox, cutoff.get(), attack.get(), release.get(), sens.get(), &followBtn })
            {
                c->setBounds (r.removeFromTop (h));
                r.removeFromTop (5);
            }
            picture.setBounds (cards[1].reduced (10, 0).withTrimmedTop (avtheme::cardHeader + 2).withTrimmedBottom (10));
        }

        InputPicture picture;
        juce::Rectangle<int> cards[2];
        juce::ComboBox sourceBox, filterBox;
        std::unique_ptr<ValueBar> cutoff, attack, release, sens;
        juce::ToggleButton followBtn { "Follow the beat of the music" };
        juce::String heard;
        const int bpmIdx = engine.bus.find ("beat.bpm");
    };

    // ---------------- Other programs and lights ----------------
    struct RemoteSubView final : public juce::Component
    {
        explicit RemoteSubView (Engine& e) : engine (e)
        {
            const auto field = [this] (juce::TextEditor& t, const juce::String& digits, const juce::String& tip)
            {
                t.setInputRestrictions (digits.isEmpty() ? 60 : 5, digits);
                t.setTooltip (tip);
                t.onReturnKey = t.onFocusLost = [this] { commit(); };
                addAndMakeVisible (t);
            };
            field (oscHost, {}, "The computer to send to. 127.0.0.1 is this one.");
            field (sendPort, "0123456789", "The port the other program listens on");
            field (receivePort, "0123456789", "Send your OSC to this port");
            field (lightHost, {}, "The address of your Art-Net node or lighting program");
            field (universe, "0123456789", "Art-Net universe, counted from 0");
            field (firstChannel, "0123456789", "The DMX address of the first of the sixteen channels");
            for (auto* b : { &sendBtn, &receiveBtn, &lightBtn })
            {
                b->onClick = [this] { commit(); };
                addAndMakeVisible (b);
            }
            sendBtn.setTooltip ("Sends every source 30 times a second, for example the kick as /audio/kick");
            lightBtn.setTooltip ("Sends sixteen DMX channels over the network, each following a source");
            for (auto& c : channels)
            {
                c.fill = [this, &c] (juce::PopupMenu& m)
                {
                    const auto now = c.getProperties()["source"].toString();
                    m.addItem (1, "Nothing", true, now.isEmpty());
                    avtext::fillSourceMenu (m, engine.modulation.getAllSourceNames(), 2, now);
                };
                c.onPick = [this, &c] (int res)
                {
                    setChannel (c, res == 1 ? juce::String() : engine.modulation.getAllSourceNames()[res - 2]);
                    commit();
                };
                addAndMakeVisible (c);
            }
            show();
        }

        void sync()
        {
            if (const auto now = juce::JSON::toString (engine.remote.getSettings().toVar(), true); now != shown)
                show();
            for (size_t i = 0; i < channels.size(); ++i)
            {
                const int now = signals[i] < 0 ? -1 : juce::roundToInt (juce::jlimit (0.0f, 1.0f, engine.bus.get (signals[i])) * 255.0f);
                if (std::exchange (levels[i], now) != now)
                    repaint (channels[i].getBounds().translated (0, 26).withHeight (4));
            }
        }

        void paint (juce::Graphics& g) override
        {
            avtheme::drawCard (g, oscCard, "Other programs (OSC)");
            avtheme::drawCard (g, lightCard, "Lights (DMX over Art-Net)");
            g.setColour (avtheme::textMuted);
            g.setFont (avtheme::font (11.5f));
            g.drawText ("port", portLabel, juce::Justification::centred);
            const std::pair<const char*, const char*> known[] = { { "/macro/1 to /macro/8", "the eight macros" }, { "/osc/1 to /osc/8", "sources for the rows below" },
                                                                  { "/param/post.bloom", "any setting, by its id" }, { "/preset 12", "a preset by number" }, { "/preset/next, /preset/previous", "step through presets" } };
            auto help = helpArea;
            g.drawText ("Understands (values from 0 to 1):", help.removeFromTop (20), juce::Justification::centredLeft);
            for (const auto& k : known)
            {
                auto line = help.removeFromTop (juce::jmin (20, juce::jmax (16, helpArea.getHeight() / 6)));
                g.setColour (avtheme::textNormal);
                g.drawText (k.first, line.removeFromLeft (190), juce::Justification::centredLeft, true);
                g.setColour (avtheme::textMuted);
                g.drawText (k.second, line, juce::Justification::centredLeft, true);
            }
            g.drawText ("universe", universeLabel, juce::Justification::centredRight);
            g.drawText ("first channel", firstLabel, juce::Justification::centredRight);
            const int first = engine.remote.getSettings().firstChannel;
            for (size_t i = 0; i < channels.size(); ++i)
                g.drawText (juce::String (first + (int) i), channels[i].getBounds().withWidth (28).translated (-32, 0), juce::Justification::centredRight);
            for (size_t i = 0; i < channels.size(); ++i) // what each channel is sent right now
                if (levels[i] >= 0)
                    avtheme::drawMeter (g, channels[i].getBounds().translated (0, 26).withHeight (4).reduced (2, 0).toFloat(), (float) levels[i] / 255.0f, avtheme::accentMod);
            g.setColour (avtheme::textBright);
            g.drawFittedText (engine.remote.getStatus(), statusArea, juce::Justification::centredLeft, 2);
        }

        void resized() override
        {
            auto b = getLocalBounds();
            oscCard = b.removeFromLeft (juce::jmax (330, b.getWidth() * 2 / 5));
            lightCard = b.withTrimmedLeft (8);
            auto l = oscCard.reduced (12, 8).withTrimmedTop (26);
            auto row = l.removeFromTop (24);
            sendBtn.setBounds (row.removeFromLeft (128));
            sendPort.setBounds (row.removeFromRight (54));
            portLabel = row.removeFromRight (34);
            oscHost.setBounds (row);
            l.removeFromTop (5);
            row = l.removeFromTop (24);
            receiveBtn.setBounds (row.removeFromLeft (row.getWidth() - 54));
            receivePort.setBounds (row);
            l.removeFromTop (6);
            statusArea = l.removeFromBottom (30);
            helpArea = l;

            auto r = lightCard.reduced (12, 8).withTrimmedTop (26);
            row = r.removeFromTop (24);
            lightBtn.setBounds (row.removeFromLeft (96));
            firstChannel.setBounds (row.removeFromRight (46));
            firstLabel = row.removeFromRight (78).withTrimmedRight (6);
            universe.setBounds (row.removeFromRight (52));
            universeLabel = row.removeFromRight (62).withTrimmedRight (6);
            lightHost.setBounds (row);
            r.removeFromTop (8);
            const int cw = r.getWidth() / 4, ch = juce::jmin (46, r.getHeight() / 4);
            for (int i = 0; i < (int) channels.size(); ++i)
                channels[(size_t) i].setBounds (juce::Rectangle<int> (r.getX() + (i % 4) * cw, r.getY() + (i / 4) * ch, cw, ch).withTrimmedLeft (32).withSizeKeepingCentre (cw - 36, 24));
        }

        void show()
        {
            const auto s = engine.remote.getSettings();
            shown = juce::JSON::toString (s.toVar(), true);
            const auto quiet = juce::dontSendNotification;
            sendBtn.setToggleState (s.sendOsc, quiet);
            receiveBtn.setToggleState (s.receiveOsc, quiet);
            lightBtn.setToggleState (s.artNet, quiet);
            oscHost.setText (s.oscHost, quiet);
            sendPort.setText (juce::String (s.sendPort), quiet);
            receivePort.setText (juce::String (s.receivePort), quiet);
            lightHost.setText (s.artNetHost, quiet);
            universe.setText (juce::String (s.universe), quiet);
            firstChannel.setText (juce::String (s.firstChannel), quiet);
            for (size_t i = 0; i < channels.size(); ++i)
            {
                setChannel (channels[i], s.channels[i]);
                signals[i] = s.channels[i].isEmpty() ? -1 : engine.bus.find (s.channels[i]);
            }
            repaint();
        }

        static void setChannel (PickBox& c, const juce::String& source)
        {
            c.getProperties().set ("source", source);
            c.setText (source.isEmpty() ? juce::String ("Nothing") : avtext::sourceName (source), source.isEmpty());
        }

        void commit()
        {
            RemoteSettings s;
            s.sendOsc = sendBtn.getToggleState();
            s.receiveOsc = receiveBtn.getToggleState();
            s.artNet = lightBtn.getToggleState();
            s.oscHost = oscHost.getText().trim();
            s.artNetHost = lightHost.getText().trim();
            s.sendPort = sendPort.getText().getIntValue();
            s.receivePort = receivePort.getText().getIntValue();
            s.universe = universe.getText().getIntValue();
            s.firstChannel = firstChannel.getText().getIntValue();
            for (size_t i = 0; i < channels.size(); ++i)
                s.channels[i] = channels[i].getProperties()["source"].toString();
            s = RemoteSettings::fromVar (s.toVar()); // puts numbers that make no sense right
            if (juce::JSON::toString (s.toVar(), true) != shown)
                engine.remote.setSettings (s);
            show();
        }

        Engine& engine;
        juce::String shown;
        juce::ToggleButton sendBtn { "Send OSC to" }, receiveBtn { "Receive OSC on port" }, lightBtn { "Send to" };
        juce::TextEditor oscHost, sendPort, receivePort, lightHost, universe, firstChannel;
        std::array<PickBox, RemoteSettings::numChannels> channels;
        std::array<int, RemoteSettings::numChannels> signals {}, levels {};
        juce::Rectangle<int> oscCard, lightCard, portLabel, helpArea, statusArea, universeLabel, firstLabel;
    };

    // ---------------- The matrix ----------------
    struct MatrixContent final : public juce::Component
    {
        explicit MatrixContent (Engine& e) : engine (e) {}

        struct Columns { juce::Rectangle<int> on, source, via, dest, amount, curve, both, meter, remove; };
        static Columns columns (juce::Rectangle<int> r)
        {
            Columns c;
            r = r.reduced (6, 2);
            const auto left = [&r] (int w) { auto x = r.removeFromLeft (w); r.removeFromLeft (8); return x; };
            const auto right = [&r] (int w) { auto x = r.removeFromRight (w); r.removeFromRight (8); return x; };
            c.on = left (30);
            c.remove = right (22);
            const bool narrow = r.getWidth() < 860;
            c.meter = right (narrow ? 60 : 84);
            c.both = right (narrow ? 34 : 40);
            c.curve = right (narrow ? 42 : 104);
            const int w = r.getWidth() - 24;
            c.source = left (w * (narrow ? 26 : 22) / 100);
            c.via = left (w * (narrow ? 20 : 21) / 100);
            c.dest = left (w * 32 / 100);
            c.amount = r;
            return c;
        }

        // How the source is bent before it is used. Drag up and down
        struct CurveCell final : public juce::Component, public juce::SettableTooltipClient
        {
            CurveCell (Engine& e, std::function<void (float)> p) : engine (e), put (std::move (p))
            {
                setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
                setTooltip ("How the source is bent. Drag up or down: only strong moves count, or weak ones too. Double-click: straight.");
            }
            void show (float v) { if (std::exchange (value, v) != v) repaint(); }
            void paint (juce::Graphics& g) override
            {
                auto r = getLocalBounds().toFloat();
                const auto box = r.removeFromLeft (r.getHeight() * 1.5f).reduced (0.0f, 1.0f);
                avtheme::drawWell (g, box, 4.0f);
                g.setColour (isMouseOverOrDragging() ? avtheme::textBright : avtheme::accentMain);
                g.strokePath (avanimate::curve (box.reduced (4.0f), 24, [this] (float x) { return std::pow (x, juce::jlimit (0.2f, 4.0f, value)); }), juce::PathStrokeType (1.6f));
                if (r.getWidth() < 40.0f)
                    return;
                g.setColour (avtheme::textMuted);
                g.setFont (avtheme::font (11.5f));
                g.drawText (std::abs (value - 1.0f) < 0.03f ? juce::String ("straight") : avtext::number (value, 2), r.withTrimmedLeft (7.0f), juce::Justification::centredLeft, false);
            }
            void mouseEnter (const juce::MouseEvent&) override { repaint(); }
            void mouseExit (const juce::MouseEvent&) override { repaint(); }
            void mouseDown (const juce::MouseEvent&) override { start = value; engine.beginEdit(); }
            void mouseDrag (const juce::MouseEvent& e) override
            {
                const float v = juce::jlimit (0.25f, 4.0f, start * std::pow (2.0f, (float) e.getDistanceFromDragStartY() * (e.mods.isShiftDown() ? 0.004f : 0.02f)));
                show (v);
                put (v);
            }
            void mouseUp (const juce::MouseEvent&) override { engine.endEdit ("Modulation response"); }
            void mouseDoubleClick (const juce::MouseEvent&) override { engine.performUndoable ("Straight response", [this] { put (1.0f); }); }
            Engine& engine;
            std::function<void (float)> put;
            float value = 1.0f, start = 1.0f;
        };

        struct RowComp final : public juce::Component
        {
            RowComp (Engine& e, MatrixContent& mc, int idx)
                : engine (e), owner (mc), rowIndex (idx),
                  amount (e, { "", -2.0f, 2.0f, 0.5f, 0.0f, {}, {}, 0.0f, "How far the setting is moved, as a share of its whole range. Below zero: the other way" },
                          [this] { return route.amount; }, [this] (float v) { edit ([v] (ModRoute& r) { r.amount = v; }); }),
                  curve (e, [this] (float v) { edit ([v] (ModRoute& r) { r.curve = v; }); })
            {
                for (juce::Component* c : std::initializer_list<juce::Component*> { &enBtn, &srcBox, &viaBox, &dstBox, &amount, &curve, &bipBtn, &delBtn })
                    addAndMakeVisible (c);
                enBtn.setTooltip ("On or off");
                bipBtn.setTooltip ("Move the setting both ways around where you left it, instead of only one way");
                delBtn.setTooltip ("Remove this row");
                srcBox.setTooltip ("What does the moving");
                viaBox.setTooltip ("Optional: a second source that decides how much gets through, for example the mod wheel");
                dstBox.setTooltip ("The setting that is moved");

                srcBox.fill = [this] (juce::PopupMenu& m) { avtext::fillSourceMenu (m, engine.modulation.getAllSourceNames(), 1, route.source); };
                srcBox.onPick = [this] (int res) { step ("Choose a source", [id = engine.modulation.getAllSourceNames()[res - 1]] (ModRoute& r) { r.source = id; }); };
                viaBox.fill = [this] (juce::PopupMenu& m)
                {
                    m.addItem (1, "Always", true, route.via.isEmpty());
                    avtext::fillSourceMenu (m, engine.modulation.getAllSourceNames(), 2, route.via);
                };
                viaBox.onPick = [this] (int res) { step ("Choose when", [id = res == 1 ? juce::String() : engine.modulation.getAllSourceNames()[res - 2]] (ModRoute& r) { r.via = id; }); };
                dstBox.fill = [this] (juce::PopupMenu& m)
                {
                    std::vector<std::pair<juce::String, juce::PopupMenu>> groups;
                    juce::String ticked;
                    for (int i = 0; i < engine.visual.getNumParams(); ++i)
                    {
                        const auto& info = engine.visual.getParamInfo (i);
                        if (info.id != route.destination && ! engine.visual.isParamAvailable (i))
                            continue;
                        if (groups.empty() || groups.back().first != info.category)
                            groups.emplace_back (info.category, juce::PopupMenu());
                        groups.back().second.addItem (i + 1, info.name, true, info.id == route.destination);
                        if (info.id == route.destination)
                            ticked = info.category;
                    }
                    for (auto& gp : groups)
                        m.addSubMenu (gp.first == "Post FX" ? juce::String ("Style") : gp.first, gp.second, true, juce::Image(), gp.first == ticked);
                };
                dstBox.onPick = [this] (int res) { step ("Choose a setting", [id = engine.visual.getParamInfo (res - 1).id] (ModRoute& r) { r.destination = id; }); };
                enBtn.onClick  = [this] { step (enBtn.getToggleState() ? "Modulation on" : "Modulation off", [on = enBtn.getToggleState()] (ModRoute& r) { r.enabled = on; }); };
                bipBtn.onClick = [this] { step ("Both ways", [on = bipBtn.getToggleState()] (ModRoute& r) { r.bipolar = on; }); };
                delBtn.onClick = [this]
                {
                    const int idxNow = rowIndex;
                    engine.performUndoable ("Remove a modulation", [this, idxNow] { engine.modulation.removeRoute (idxNow); });
                    juce::MessageManager::callAsync ([safeOwner = juce::Component::SafePointer<MatrixContent> (&owner)]
                    {
                        if (safeOwner != nullptr) // the window may have been closed in the meantime
                            safeOwner->rebuildRows();
                    });
                };
            }

            // Writes one change into the route as it is now
            template <typename Fn> void edit (Fn&& fn)
            {
                const auto routes = engine.modulation.getRoutes();
                if (rowIndex >= (int) routes.size())
                    return;
                route = routes[(size_t) rowIndex];
                fn (route);
                engine.modulation.updateRoute (rowIndex, route);
            }
            template <typename Fn> void step (const juce::String& what, Fn&& fn)
            {
                engine.performUndoable (what, [&] { edit (fn); });
                show (route);
            }

            void show (const ModRoute& r)
            {
                route = r;
                enBtn.setToggleState (r.enabled, juce::dontSendNotification);
                bipBtn.setToggleState (r.bipolar, juce::dontSendNotification);
                if (r.source != shownSource)      { shownSource = r.source; srcBox.setText (avtext::sourceName (r.source)); srcBox.setTooltip ("What does the moving (sent over OSC as /" + r.source.replaceCharacter ('.', '/') + ")"); }
                if (r.via != shownVia || first)   { shownVia = r.via; viaBox.setText (r.via.isEmpty() ? juce::String ("Always") : avtext::sourceName (r.via), r.via.isEmpty()); }
                if (r.destination != shownDest)   { shownDest = r.destination; dstBox.setText (avtext::destinationName (engine, r.destination)); dstBox.setTooltip ("The setting that is moved (over OSC: /param/" + r.destination + ")"); }
                first = false;
                amount.sync();
                curve.show (r.curve);
                const float alpha = r.enabled ? 1.0f : 0.45f;
                if (srcBox.getAlpha() != alpha)
                    for (juce::Component* c : std::initializer_list<juce::Component*> { &srcBox, &viaBox, &dstBox, &amount, &curve, &bipBtn })
                        c->setAlpha (alpha);
                const int now = juce::roundToInt (juce::jlimit (-1.0f, 1.0f, r.lastContribution) * 100.0f);
                if (std::exchange (contribution, now) != now)
                    repaint (meter);
            }

            void paint (juce::Graphics& g) override
            {
                const auto m = meter.toFloat().withSizeKeepingCentre ((float) meter.getWidth(), 8.0f);
                g.setColour (avtheme::bgDark);
                g.fillRoundedRectangle (m, 3.0f);
                const float w = (float) contribution * 0.01f * m.getWidth() * 0.5f;
                g.setColour (avtheme::accentMod);
                g.fillRect (w >= 0.0f ? m.getCentreX() : m.getCentreX() + w, m.getY(), std::abs (w), m.getHeight());
                g.setColour (avtheme::textMuted.withAlpha (0.6f));
                g.fillRect (m.getCentreX() - 0.5f, m.getY() - 2.0f, 1.0f, m.getHeight() + 4.0f);
            }

            void resized() override
            {
                const auto c = columns (getLocalBounds());
                enBtn.setBounds (c.on);
                srcBox.setBounds (c.source);
                viaBox.setBounds (c.via);
                dstBox.setBounds (c.dest);
                amount.setBounds (c.amount);
                curve.setBounds (c.curve);
                bipBtn.setBounds (c.both);
                meter = c.meter;
                delBtn.setBounds (c.remove.withSizeKeepingCentre (22, 22));
            }

            Engine& engine;
            MatrixContent& owner;
            const int rowIndex;
            ModRoute route;
            bool first = true;
            int contribution = 0;
            juce::String shownSource, shownVia, shownDest;
            juce::Rectangle<int> meter;
            juce::ToggleButton enBtn, bipBtn;
            PickBox srcBox, viaBox, dstBox;
            ValueBar amount;
            CurveCell curve;
            juce::TextButton delBtn { juce::CharPointer_UTF8 ("\xc3\x97") };
        };

        bool isEmpty() const { return rows.empty(); }

        void rebuildRows()
        {
            rows.clear();
            const auto routes = engine.modulation.getRoutes();
            for (int i = 0; i < (int) routes.size(); ++i)
            {
                rows.push_back (std::make_unique<RowComp> (engine, *this, i));
                addAndMakeVisible (*rows.back());
                rows.back()->show (routes[(size_t) i]);
            }
            setRowWidth (juce::jmax (600, getWidth()));
        }

        void syncRows()
        {
            const auto routes = engine.modulation.getRoutes();
            const int rev = engine.visual.layerRevision.load();
            if (rows.size() != routes.size() || std::exchange (seenLayerRev, rev) != rev)
                rebuildRows(); // layers and their names may have changed
            else
                for (size_t i = 0; i < rows.size(); ++i)
                    rows[i]->show (routes[i]);
        }

        void setRowWidth (int w)
        {
            setSize (w, (int) rows.size() * rowHeight + 2);
            for (int i = 0; i < (int) rows.size(); ++i)
                rows[(size_t) i]->setBounds (0, i * rowHeight, w, rowHeight - 1);
        }

        static constexpr int rowHeight = 31;
        Engine& engine;
        int seenLayerRev = -1;
        std::vector<std::unique_ptr<RowComp>> rows;
    };

    Engine& engine;
    std::function<void()> popOutCallback;
    int activeSubTab = 0;
    bool shownEmpty = false;
    static constexpr int numSubTabs = 6;
    juce::TextButton subTabBtns[numSubTabs];
    EnvSubView envView;
    LfoSubView lfoView;
    ChaosSubView chaosView;
    SeqSubView seqView;
    AudioPreSubView audioView;
    RemoteSubView remoteView;
    juce::Component* views[numSubTabs];

    juce::TextButton addRouteBtn { "+ Add row" }, defaultRoutesBtn { "Defaults" }, clearRoutesBtn { "Remove all" }, popOutBtn { "Own window" };
    juce::Rectangle<int> matHeader, matrixCard;
    juce::Viewport matrixViewport;
    MatrixContent matrixContent;
};

// The same page in a window of its own
class FloatingModulationWindow final : public juce::DocumentWindow
{
public:
    explicit FloatingModulationWindow (Engine& e)
        : juce::DocumentWindow ("AudioVisualizer: Animate", avtheme::bgDark, juce::DocumentWindow::allButtons), panel (e)
    {
        setUsingNativeTitleBar (true);
        setResizable (true, true);
        content.addAndMakeVisible (panel);
        content.panel = &panel;
        content.setSize (1040, 640);
        setContentNonOwned (&content, true);
        setResizeLimits (900, 520, 2560, 1600);
        centreWithSize (1040, 640);
        setVisible (true);
    }

    void closeButtonPressed() override { setVisible (false); }
    void syncAll() { if (isVisible()) panel.syncAll(); }

private:
    struct Content final : public juce::Component
    {
        void paint (juce::Graphics& g) override { g.fillAll (avtheme::bgDark); }
        void resized() override { if (panel != nullptr) panel->setBounds (getLocalBounds().reduced (10)); }
        juce::Component* panel = nullptr;
    };
    Content content;
    ModulationStudioPanel panel;
};
