#pragma once
#include "Theme.h"

// A value in one line:  [Attack      180 ms]  with a thin line under it.
// Drag sideways (Shift: finely), click the number to type, double-click to reset. A drag is one undo step.
class ValueBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    struct Setup
    {
        juce::String name;
        float lo = 0.0f, hi = 1.0f, normal = 0.0f;
        float middle = 0.0f;                                     // value in the middle of the bar; 0: straight
        std::function<juce::String (double)> text;
        std::function<double (const juce::String&)> parse;
        float step = 0.0f;
        juce::String tip;
    };

    ValueBar (Engine& e, Setup s, std::function<float()> getter, std::function<void (float)> setter)
        : engine (e), setup (std::move (s)), get (std::move (getter)), put (std::move (setter)),
          range (setup.lo, setup.hi, setup.step)
    {
        if (setup.middle != 0.0f)
            range.setSkewForCentre (setup.middle);
        if (setup.text == nullptr)
        {
            setup.text  = [] (double v) { return avtext::valueText (avtext::Unit::Percent, v); };
            setup.parse = [] (const juce::String& t) { return avtext::textValue (avtext::Unit::Percent, t); };
        }
        setTooltip ((setup.tip.isEmpty() ? setup.name : setup.tip) + "\nDrag sideways, Shift: fine. Click the number to type, double-click: " + setup.text (setup.normal));
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        sync();
    }

    void sync()
    {
        const float v = get();
        const auto t = setup.text (v);
        if (v != value || t != shown)
        {
            value = v;
            shown = t;
            repaint();
        }
    }

    // A marker for where something moves it right now
    void setLive (float fraction)
    {
        const int now = fraction < 0.0f ? -1 : juce::roundToInt (fraction * (float) getWidth() * 2.0f);
        if (std::exchange (live, now) != now)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace avtheme;
        const auto r = getLocalBounds().toFloat().reduced (0.0f, 1.0f);
        g.setColour (bgDark);
        g.fillRoundedRectangle (r, 4.0f);
        const float at = range.convertTo0to1 (juce::jlimit (setup.lo, setup.hi, value));
        const float from = setup.lo < 0.0f && setup.hi > 0.0f ? range.convertTo0to1 (0.0f) : 0.0f;
        const float x0 = r.getX() + r.getWidth() * juce::jmin (at, from), x1 = r.getX() + r.getWidth() * juce::jmax (at, from);
        // The line runs along the bottom, so it never crosses the words
        const auto track = juce::Rectangle<float> (r.getX(), r.getBottom() - 3.0f, r.getWidth(), 3.0f);
        g.setColour (bgRaised);
        g.fillRect (track);
        g.setColour (accentMain.withAlpha (isMouseOverOrDragging() ? 1.0f : 0.75f));
        g.fillRect (track.withX (x0).withRight (juce::jmax (x1, x0 + 1.5f)));
        if (from > 0.0f) // where zero is
        {
            g.setColour (textMuted);
            g.fillRect (r.getX() + r.getWidth() * from - 0.5f, track.getY() - 2.0f, 1.0f, 5.0f);
        }
        if (live >= 0)
        {
            g.setColour (accentMod);
            g.fillRect (juce::jlimit (r.getX(), r.getRight() - 2.0f, r.getX() + (float) live * 0.5f - 1.0f), track.getY() - 2.0f, 2.0f, 5.0f);
        }
        g.setColour (isMouseOverOrDragging() ? border.brighter (0.2f) : border);
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

        auto line = getLocalBounds().reduced (7, 0).withTrimmedBottom (3);
        const auto small = font (12.0f);
        g.setFont (small);
        g.setColour (textBright);
        if (editor == nullptr)
            g.drawText (shown, line.removeFromRight (juce::GlyphArrangement::getStringWidthInt (small, shown) + 6), juce::Justification::centredRight, false);
        g.setColour (textNormal);
        if (editor == nullptr)
            g.drawText (setup.name, line, juce::Justification::centredLeft, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragFrom = range.convertTo0to1 (juce::jlimit (setup.lo, setup.hi, get()));
        lastX = (float) e.x;
        moved = false;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! moved && std::abs (e.getDistanceFromDragStartX()) < 2)
            return;
        if (! std::exchange (moved, true))
            engine.beginEdit();
        dragFrom = juce::jlimit (0.0f, 1.0f, dragFrom + ((float) e.x - lastX) / (float) juce::jmax (1, getWidth()) * (e.mods.isShiftDown() ? 0.15f : 1.0f));
        lastX = (float) e.x;
        put (range.snapToLegalValue (range.convertFrom0to1 (dragFrom)));
        sync();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (std::exchange (moved, false))
            engine.endEdit ("Adjust " + setup.name);
        else if (e.getNumberOfClicks() == 1 && ! e.mods.isPopupMenu()
                 && e.x > getWidth() - juce::GlyphArrangement::getStringWidthInt (avtheme::font (12.0f), shown) - 20)
            type();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        editor.reset();
        change (setup.normal);
        repaint();
    }

    void resized() override { if (editor != nullptr) editor->setBounds (getLocalBounds().reduced (0, 1)); }

private:
    void change (float v)
    {
        engine.performUndoable ("Set " + setup.name, [&] { put (range.snapToLegalValue (juce::jlimit (setup.lo, setup.hi, v))); });
        sync();
    }

    void type()
    {
        editor = std::make_unique<juce::TextEditor>();
        addAndMakeVisible (*editor);
        editor->setFont (avtheme::font (12.0f));
        editor->setJustification (juce::Justification::centredRight);
        editor->setIndents (6, 0);
        editor->setText (shown, false);
        editor->setBounds (getLocalBounds().reduced (0, 1));
        editor->selectAll();
        editor->grabKeyboardFocus();
        const auto close = [self = juce::Component::SafePointer<ValueBar> (this)] (bool keep)
        {
            juce::MessageManager::callAsync ([self, keep]
            {
                if (self == nullptr || self->editor == nullptr)
                    return;
                const auto t = self->editor->getText();
                self->editor.reset();
                if (keep && t != self->shown && t.containsAnyOf ("0123456789"))
                    self->change ((float) self->setup.parse (t));
                self->repaint();
            });
        };
        editor->onReturnKey = [close] { close (true); };
        editor->onFocusLost = [close] { close (true); };
        editor->onEscapeKey = [close] { close (false); };
        repaint();
    }

    Engine& engine;
    Setup setup;
    std::function<float()> get;
    std::function<void (float)> put;
    juce::NormalisableRange<float> range;
    float value = std::numeric_limits<float>::quiet_NaN();
    juce::String shown;
    int live = -1;
    bool moved = false;
    float dragFrom = 0.0f, lastX = 0.0f;
    std::unique_ptr<juce::TextEditor> editor;
};

// Looks like a drop-down, but makes its menu only when it is opened. For long lists that appear many times.
class PickBox final : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (juce::PopupMenu&)> fill;
    std::function<void (int)> onPick;

    void setText (const juce::String& t, bool quietly = false)
    {
        if (t != text || quietly != quiet)
        {
            text = t;
            quiet = quietly;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace avtheme;
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (isMouseOver() ? bgRaised.brighter (0.06f) : bgRaised);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (border);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        const float cx = r.getRight() - 11.0f, cy = r.getCentreY();
        juce::Path p;
        p.startNewSubPath (cx - 3.5f, cy - 1.5f);
        p.lineTo (cx, cy + 2.0f);
        p.lineTo (cx + 3.5f, cy - 1.5f);
        g.setColour (textMuted);
        g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (quiet ? textMuted : textBright);
        g.setFont (font (12.5f));
        g.drawText (text, getLocalBounds().withTrimmedLeft (8).withTrimmedRight (20), juce::Justification::centredLeft, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDown (const juce::MouseEvent&) override
    {
        juce::PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        if (fill) fill (m);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [self = juce::Component::SafePointer<PickBox> (this)] (int res)
        {
            if (self != nullptr && res > 0 && self->onPick)
                self->onPick (res);
        });
    }

private:
    juce::String text;
    bool quiet = false;
};
