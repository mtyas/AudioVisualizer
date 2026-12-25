#pragma once
#include "../core/Engine.h"
#include "Readable.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <memory>

namespace avtheme
{
// Surfaces, darkest to lightest: plain graphite, so the only strong colours in the room are the picture's own
inline const juce::Colour bgDark       { 0xff111315 };   // window / canvas
inline const juce::Colour bgHeader     { 0xff15181a };   // top bar, status bar
inline const juce::Colour bgPanel      { 0xff15181a };   // navigation rail
inline const juce::Colour bgCard       { 0xff1a1d20 };   // cards / groups
inline const juce::Colour bgRaised     { 0xff24282c };   // inputs, buttons
inline const juce::Colour border       { 0xff31363b };
inline const juce::Colour borderSoft   { 0xff24282c };

// Two accents: what you set, and what moves by itself. Red only marks recording and removing
inline const juce::Colour accentMain   { 0xff8fb7bd };
inline const juce::Colour accentMod    { 0xffd6a869 };
inline const juce::Colour accentWarn   { 0xffc4786c };

inline const juce::Colour textBright   { 0xffeceeee };
inline const juce::Colour textNormal   { 0xffc0c5c8 };
inline const juce::Colour textMuted    { 0xff8b9297 };

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

// A rounded card with a title
inline constexpr int cardHeader = 30;
inline void drawCard (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title = {}, const juce::String& note = {})
{
    const auto r = bounds.toFloat().reduced (0.5f);
    g.setColour (bgCard);
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (border.withAlpha (0.7f));
    g.drawRoundedRectangle (r, 7.0f, 1.0f);
    if (title.isEmpty())
        return;
    const auto top = bounds.withHeight (cardHeader + 2).reduced (12, 0);
    const auto f = font (13.5f, true);
    g.setColour (textBright);
    g.setFont (f);
    g.drawText (title, top, juce::Justification::centredLeft, true);
    if (note.isNotEmpty())
    {
        const int used = juce::GlyphArrangement::getStringWidthInt (f, title) + 12;
        g.setColour (textMuted);
        g.setFont (font (11.5f));
        g.drawText (note, top.withTrimmedLeft (used), juce::Justification::centredLeft, true);
    }
}

// A sunken area for a picture or a meter
inline void drawWell (juce::Graphics& g, juce::Rectangle<float> r, float corner = 5.0f)
{
    g.setColour (bgDark);
    g.fillRoundedRectangle (r, corner);
    g.setColour (borderSoft);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

inline void drawMeter (juce::Graphics& g, juce::Rectangle<float> r, float value, juce::Colour colour)
{
    g.setColour (bgDark);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (colour);
    g.fillRoundedRectangle (r.withWidth (r.getWidth() * juce::jlimit (0.0f, 1.0f, value)), 3.0f);
}
} // namespace avtheme

class AVLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    AVLookAndFeel()
    {
        using namespace avtheme;
        setColour (juce::ResizableWindow::backgroundColourId, bgDark);
        setColour (juce::DocumentWindow::textColourId, textBright);

        setColour (juce::TextButton::buttonColourId, bgRaised);
        setColour (juce::TextButton::buttonOnColourId, accentMain.withAlpha (0.22f));
        setColour (juce::TextButton::textColourOffId, textBright);
        setColour (juce::TextButton::textColourOnId, accentMain);
        setColour (juce::ToggleButton::textColourId, textNormal);
        setColour (juce::ToggleButton::tickColourId, accentMain);

        setColour (juce::ComboBox::backgroundColourId, bgRaised);
        setColour (juce::ComboBox::outlineColourId, border);
        setColour (juce::ComboBox::textColourId, textBright);
        setColour (juce::ComboBox::arrowColourId, textMuted);
        setColour (juce::ComboBox::focusedOutlineColourId, accentMain);
        setColour (juce::PopupMenu::backgroundColourId, bgRaised);
        setColour (juce::PopupMenu::textColourId, textBright);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accentMain.withAlpha (0.25f));
        setColour (juce::PopupMenu::highlightedTextColourId, textBright);
        setColour (juce::PopupMenu::headerTextColourId, textMuted);

        setColour (juce::Slider::thumbColourId, textBright);
        setColour (juce::Slider::trackColourId, accentMain);
        setColour (juce::Slider::backgroundColourId, border);
        setColour (juce::Slider::rotarySliderFillColourId, accentMain);
        setColour (juce::Slider::rotarySliderOutlineColourId, border);
        setColour (juce::Slider::textBoxTextColourId, textNormal);
        setColour (juce::Slider::textBoxBackgroundColourId, bgDark);
        setColour (juce::Slider::textBoxOutlineColourId, borderSoft);
        setColour (juce::Slider::textBoxHighlightColourId, accentMain.withAlpha (0.35f));

        setColour (juce::Label::textColourId, textNormal);
        setColour (juce::TextEditor::backgroundColourId, bgDark);
        setColour (juce::TextEditor::textColourId, textBright);
        setColour (juce::TextEditor::outlineColourId, border);
        setColour (juce::TextEditor::focusedOutlineColourId, accentMain);
        setColour (juce::TextEditor::highlightColourId, accentMain.withAlpha (0.3f));
        setColour (juce::CaretComponent::caretColourId, accentMain);

        setColour (juce::ScrollBar::thumbColourId, border.brighter (0.4f));
        setColour (juce::ListBox::backgroundColourId, bgDark);
        setColour (juce::TooltipWindow::backgroundColourId, bgRaised.brighter (0.1f));
        setColour (juce::TooltipWindow::textColourId, textBright);
        setColour (juce::TooltipWindow::outlineColourId, border.brighter (0.3f));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                               bool highlighted, bool down) override
    {
        using namespace avtheme;
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        auto fill = on ? accentMain.withAlpha (0.18f) : bgRaised;
        if (down)             fill = fill.brighter (0.18f);
        else if (highlighted) fill = fill.brighter (0.09f);
        if (! b.isEnabled())  fill = fill.withMultipliedAlpha (0.5f);

        g.setColour (fill);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (on ? accentMain.withAlpha (0.75f) : (highlighted ? border.brighter (0.3f) : border));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return avtheme::font (juce::jlimit (11.0f, 13.5f, (float) buttonHeight * 0.46f));
    }

    // Toggle buttons are drawn as a switch (with optional label).
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        using namespace avtheme;
        auto r = b.getLocalBounds().toFloat();
        const bool hasText = b.getButtonText().isNotEmpty();
        float h = juce::jmin (16.0f, r.getHeight() - 4.0f);
        float w = h * 1.8f;
        if (! hasText && w > r.getWidth() - 2.0f)
        {
            w = juce::jmax (8.0f, r.getWidth() - 2.0f);
            h = w / 1.8f;
        }

        juce::Rectangle<float> sw (hasText ? r.getX() + 1.0f : r.getCentreX() - w * 0.5f, r.getCentreY() - h * 0.5f, w, h);
        const bool on = b.getToggleState();
        auto track = on ? accentMain : bgRaised.brighter (0.12f);
        if (highlighted) track = track.brighter (0.12f);
        if (! b.isEnabled()) track = track.withMultipliedAlpha (0.5f);
        g.setColour (track);
        g.fillRoundedRectangle (sw, h * 0.5f);

        const float knob = h - 4.0f;
        g.setColour (on ? bgDark : textMuted);
        g.fillEllipse (on ? sw.getRight() - knob - 2.0f : sw.getX() + 2.0f, sw.getCentreY() - knob * 0.5f, knob, knob);

        if (hasText)
        {
            g.setColour (b.findColour (juce::ToggleButton::textColourId).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
            g.setFont (font (13.0f));
            g.drawText (b.getButtonText(), r.withTrimmedLeft (w + 8.0f).toNearestInt(), juce::Justification::centredLeft);
        }
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace avtheme;
        auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
        g.setColour (bgRaised);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (box.hasKeyboardFocus (true) ? accentMain : border);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        const float cx = (float) width - 14.0f, cy = (float) height * 0.5f;
        juce::Path p;
        p.startNewSubPath (cx - 3.5f, cy - 1.5f);
        p.lineTo (cx, cy + 2.0f);
        p.lineTo (cx + 3.5f, cy - 1.5f);
        g.setColour (box.findColour (juce::ComboBox::arrowColourId).withMultipliedAlpha (box.isEnabled() ? 1.0f : 0.4f));
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return avtheme::font (12.5f); }

    // Slider value boxes: dark rounded field instead of the default square grey outline.
    void drawLabel (juce::Graphics& g, juce::Label& label) override
    {
        using namespace avtheme;
        if (dynamic_cast<juce::ComboBox*> (label.getParentComponent()) != nullptr)
        {
            // Dropdown text: one line, ellipsis when too long (the default wraps onto two lines).
            g.setColour (label.findColour (juce::Label::textColourId));
            g.setFont (label.getFont());
            g.drawText (label.getText(), label.getLocalBounds().reduced (2, 0), juce::Justification::centredLeft, true);
            return;
        }
        if (dynamic_cast<juce::Slider*> (label.getParentComponent()) == nullptr)
        {
            LookAndFeel_V4::drawLabel (g, label);
            return;
        }
        if (auto* s = dynamic_cast<juce::Slider*> (label.getParentComponent()); s->isRotary() && ! label.isBeingEdited())
        {
            g.setColour (s->isMouseOverOrDragging (true) ? textBright : textMuted);
            g.setFont (font (11.0f));
            g.drawText (label.getText(), label.getLocalBounds(), juce::Justification::centred);
            return;
        }
        auto r = label.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (bgDark);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (label.isBeingEdited() ? accentMain : borderSoft);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        if (! label.isBeingEdited())
        {
            g.setColour (label.findColour (juce::Label::textColourId).withMultipliedAlpha (label.isEnabled() ? 1.0f : 0.5f));
            g.setFont (font (12.0f));
            g.drawText (label.getText(), label.getLocalBounds().reduced (2, 0), juce::Justification::centred);
        }
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    // Thin-track horizontal slider. A slider carrying a "mod" property (the live modulated value,
    // set by ParamControl) additionally shows an amber span from the base value to the modulated one.
    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                           float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle style,
                           juce::Slider& s) override
    {
        using namespace avtheme;
        if (style != juce::Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, s);
            return;
        }

        const float cy = (float) y + (float) height * 0.5f;
        const float th = 4.0f;
        const bool active = s.isEnabled();
        const bool hue = s.getProperties().contains ("hue");
        g.setColour (border);
        if (hue) // the track shows the colours themselves
        {
            juce::ColourGradient colours (juce::Colour::fromHSV (0.0f, 0.55f, 0.75f, 1.0f), (float) x, cy,
                                          juce::Colour::fromHSV (0.999f, 0.55f, 0.75f, 1.0f), (float) (x + width), cy, false);
            for (int i = 1; i < 6; ++i)
                colours.addColour (i / 6.0, juce::Colour::fromHSV ((float) i / 6.0f, 0.55f, 0.75f, 1.0f));
            colours.multiplyOpacity (active ? 0.85f : 0.35f);
            g.setGradientFill (colours);
        }
        g.fillRoundedRectangle ((float) x, cy - th * 0.5f, (float) width, th, th * 0.5f);

        // Fill from the minimum, or from zero for bipolar ranges
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? s.getPositionOfValue (0.0) : minSliderPos;
        const float a = juce::jmin (from, sliderPos), bPos = juce::jmax (from, sliderPos);
        g.setColour (active ? accentMain : textMuted.withAlpha (0.5f));
        if (! hue)
            g.fillRoundedRectangle (a, cy - th * 0.5f, juce::jmax (0.0f, bPos - a), th, th * 0.5f);

        if (s.getProperties().contains ("mod"))
        {
            const float mp = s.getPositionOfValue ((double) s.getProperties()["mod"]);
            const float ma = juce::jmin (sliderPos, mp), mb = juce::jmax (sliderPos, mp);
            g.setColour (accentMod.withAlpha (0.9f));
            g.fillRoundedRectangle (ma, cy - th * 0.5f - 1.0f, juce::jmax (2.0f, mb - ma), th + 2.0f, 2.0f);
            g.fillEllipse (mp - 3.0f, cy - 3.0f, 6.0f, 6.0f);
        }

        const bool hot = s.isMouseOverOrDragging();
        const float tr = hot ? 6.5f : 5.5f;
        if (hot)
        {
            g.setColour (accentMain.withAlpha (0.22f));
            g.fillEllipse (sliderPos - tr - 3.0f, cy - tr - 3.0f, (tr + 3.0f) * 2.0f, (tr + 3.0f) * 2.0f);
        }
        g.setColour (active ? textBright : textMuted);
        g.fillEllipse (sliderPos - tr, cy - tr, tr * 2.0f, tr * 2.0f);
        g.setColour (bgDark.withAlpha (0.5f));
        g.drawEllipse (sliderPos - tr, cy - tr, tr * 2.0f, tr * 2.0f, 1.0f);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace avtheme;
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
        const float radius = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
        const auto c = r.getCentre();
        const float arcR = radius - 2.0f;
        const float angle = startAngle + pos * (endAngle - startAngle);

        juce::Path bg;
        bg.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (border);
        g.strokePath (bg, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
        g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float inner = arcR - 5.0f;
        g.setColour (bgRaised);
        g.fillEllipse (c.x - inner, c.y - inner, inner * 2.0f, inner * 2.0f);
        juce::Path tick;
        tick.startNewSubPath (c.x + std::sin (angle) * (inner * 0.66f), c.y - std::cos (angle) * (inner * 0.66f));
        tick.lineTo (c.x + std::sin (angle) * inner, c.y - std::cos (angle) * inner);
        g.setColour (s.isMouseOverOrDragging() ? accentMain : textBright);
        g.strokePath (tick, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (s.getProperties().contains ("number"))
        {
            g.setColour (s.getProperties()["idle"] ? textMuted : textBright);
            g.setFont (font (11.5f, true));
            g.drawText (s.getProperties()["number"].toString(), juce::Rectangle<float> (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f), juce::Justification::centred, false);
        }
    }
};

// Slider for everything in the window: Shift drags finely, right-click opens a menu, typed values may carry their unit.
class ParamSlider final : public juce::Slider
{
public:
    ParamSlider()
    {
        setSliderStyle (juce::Slider::LinearHorizontal);
        setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
        setVelocityModeParameters (0.35, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
        setScrollWheelEnabled (false); // most of these live in scrolling pages
    }

    std::function<void()> onRightClick;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick(); return; }
        juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override   { if (! e.mods.isPopupMenu()) juce::Slider::mouseUp (e); }
};

// One parameter:  [label] [slider with its value | dropdown | switch]
// - the amber span is where modulation has moved it right now
// - a drag, a double-click (reset) or a typed value is one undo step
// - right-click: what moves this setting, and choose something new to move it
// - drawn faint while it has nothing to act on
class ParamControl final : public juce::Component,
                           private juce::Timer
{
public:
    ParamControl (Engine& e, const juce::String& paramId, const juce::String& customLabel = {},
                  juce::StringArray enumChoices = {})
        : engine (e), id (paramId), paramIdx (e.visual.findParam (paramId)), choices (std::move (enumChoices))
    {
        const auto info = paramIdx >= 0 ? engine.visual.getParamInfo (paramIdx)
                                        : ParamInfo { id, id, {}, 0.0f, 1.0f, 0.0f, 0.0f };
        displayName = customLabel.isNotEmpty() ? customLabel : info.name;
        const auto unit = avtext::unitOf (info);
        const auto text = [unit] (double v) { return avtext::valueText (unit, v); };

        const juce::String howTo = "\nRight-click: let sound, an LFO, MIDI... move it";
        tip = choices.isEmpty() ? displayName + ": " + text (info.minVal) + " to " + text (info.maxVal) + ", normally " + text (info.defaultVal)
                                      + "\nDouble-click: reset.  Shift: fine.  Click the number to type." + howTo
                                : displayName + howTo;
        needs = whatItNeeds();

        label.setText (displayName, juce::dontSendNotification);
        label.setFont (avtheme::font (12.5f));
        label.setColour (juce::Label::textColourId, avtheme::textNormal);
        label.setMinimumHorizontalScale (0.85f);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        if (! choices.isEmpty())
        {
            isCombo = true;
            for (int i = 0; i < choices.size(); ++i)
                combo.addItem (choices[i], i + 1);
            combo.setSelectedId ((int) std::round (engine.visual.getBase (paramIdx)) + 1, juce::dontSendNotification);
            combo.setTooltip (tip);
            combo.addMouseListener (this, true);
            combo.onChange = [this, labelStr = info.name]
            {
                const float newVal = (float) (combo.getSelectedId() - 1);
                if (std::abs (newVal - engine.visual.getBase (paramIdx)) > 0.001f)
                    engine.performUndoable ("Set " + labelStr, [this, newVal] { engine.visual.setBase (paramIdx, newVal); });
            };
            addAndMakeVisible (combo);
        }
        else if (info.step == 1.0f && info.minVal == 0.0f && info.maxVal == 1.0f)
        {
            isToggle = true;
            toggle.setTooltip (displayName + howTo);
            toggle.addMouseListener (this, false);
            toggle.setToggleState (engine.visual.getBase (paramIdx) >= 0.5f, juce::dontSendNotification);
            toggle.onClick = [this, labelStr = info.name]
            {
                const float newVal = toggle.getToggleState() ? 1.0f : 0.0f;
                engine.performUndoable (labelStr + (newVal > 0.5f ? " on" : " off"), [this, newVal] { engine.visual.setBase (paramIdx, newVal); });
            };
            addAndMakeVisible (toggle);
        }
        else
        {
            slider.textFromValueFunction = text;
            slider.valueFromTextFunction = [unit] (const juce::String& t) { return avtext::textValue (unit, t); };
            slider.setRange (info.minVal, info.maxVal, info.step > 0.0f ? info.step : (info.maxVal - info.minVal) * 0.0005);
            slider.setValue (engine.visual.getBase (paramIdx), juce::dontSendNotification);
            slider.updateText();
            slider.setDoubleClickReturnValue (true, info.defaultVal);
            if (avtext::isHue (info))
                slider.getProperties().set ("hue", true);
            slider.setTooltip (tip);
            slider.onRightClick = [this] { showMenu(); };
            slider.onDragStart = [this] { engine.beginEdit(); dragging = true; };
            slider.onValueChange = [this, labelStr = info.name]
            {
                const float v = (float) slider.getValue();
                if (dragging)
                    engine.visual.setBase (paramIdx, v); // one undo step when let go
                else if (std::abs (v - engine.visual.getBase (paramIdx)) > 1.0e-5f) // typed or reset
                    engine.performUndoable ("Adjust " + labelStr, [this, v] { engine.visual.setBase (paramIdx, v); });
            };
            slider.onDragEnd = [this, labelStr = info.name] { dragging = false; engine.endEdit ("Adjust " + labelStr); };
            addAndMakeVisible (slider);
        }
    }

    const juce::String& getParamId() const noexcept { return id; }
    const juce::String& getDisplayName() const noexcept { return displayName; }

    // Briefly highlight this row (used when jumping here from search).
    void flash()
    {
        flashAlpha = 1.0f;
        startTimerHz (30);
        repaint();
    }

    void syncFromEngine()
    {
        if (paramIdx < 0)
            return;
        const float b = engine.visual.getBase (paramIdx);
        if (isCombo)
            combo.setSelectedId ((int) std::round (b) + 1, juce::dontSendNotification);
        else if (isToggle)
            toggle.setToggleState (b >= 0.5f, juce::dontSendNotification);
        else
        {
            if (! slider.isMouseButtonDown())
                slider.setValue (b, juce::dontSendNotification);

            // The amber span: only touch the slider when it would move by a visible amount
            const float m = engine.visual.getModulated (paramIdx);
            const bool modulated = std::abs (m - b) > 1.0e-4f * juce::jmax (1.0f, std::abs (b));
            const int pixel = modulated ? juce::roundToInt (slider.getPositionOfValue (m) * 2.0f) : -1000;
            if (pixel != lastModPixel)
            {
                lastModPixel = pixel;
                if (modulated) slider.getProperties().set ("mod", (double) m);
                else           slider.getProperties().remove ("mod");
                slider.repaint();
            }
        }

        const bool useful = needs.empty() || needs.front().first();
        if (useful != wasUseful)
        {
            wasUseful = useful;
            for (auto* c : { (juce::Component*) &label, (juce::Component*) &slider, (juce::Component*) &combo, (juce::Component*) &toggle })
                c->setAlpha (useful ? 1.0f : 0.4f);
            slider.setTooltip (useful ? tip : needs.front().second + "\n" + tip);
        }
    }

    void paint (juce::Graphics& g) override
    {
        if (flashAlpha > 0.0f)
        {
            g.setColour (avtheme::accentMain.withAlpha (0.28f * flashAlpha));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (0.0f, 1.0f), 6.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            showMenu();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromLeft (juce::jlimit (96, 170, juce::roundToInt ((float) getWidth() * 0.36f))));
        if (isCombo)       combo.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (26, r.getHeight() - 2)));
        else if (isToggle) toggle.setBounds (r.withWidth (34).translated (6, 0));
        else               slider.setBounds (r);
    }

private:
    void timerCallback() override
    {
        flashAlpha = juce::jmax (0.0f, flashAlpha - 0.035f);
        if (flashAlpha <= 0.0f)
            stopTimer();
        repaint();
    }

    // Some settings only do something while another one is up. {is it?, why not}
    std::vector<std::pair<std::function<bool()>, juce::String>> whatItNeeds() const
    {
        const auto prefix = id.upToLastOccurrenceOf (".", true, false), suffix = id.substring (prefix.length());
        const auto up = [this] (const juce::String& other)
        {
            const int i = engine.visual.findParam (other);
            return [this, i] { return i < 0 || engine.visual.getBase (i) > 0.0005f || engine.visual.getModulated (i) > 0.0005f; };
        };
        if (id == "post.feedbackZoom" || id == "post.feedbackRotate") return { { up ("post.feedback"), "Turn Feedback up to see this work." } };
        if (id == "post.threshold")                                   return { { up ("post.bloom"), "Turn Bloom up to see this work." } };
        if (id == "post.duoHueA" || id == "post.duoHueB")             return { { up ("post.duotone"), "Turn Duotone up to see this work." } };
        if (suffix == "syncBeats")                                    return { { up (prefix + "tempoSync"), "Only while the loop follows the tempo." } };
        if (engine.visual.getParamInfo (juce::jmax (0, paramIdx)).layerId >= 0
            && engine.visual.getLayerType (engine.visual.getParamInfo (juce::jmax (0, paramIdx)).layerId) == LayerType::Fill
            && (suffix == "hueB" || suffix == "scale" || suffix == "angle" || suffix == "speed"))
            return { { up (prefix + "style"), "A solid colour has no pattern: choose another style." } };
        return {};
    }

    void showMenu()
    {
        juce::PopupMenu m;
        const auto routes = engine.modulation.getRoutes();
        bool any = false;
        for (int i = 0; i < (int) routes.size(); ++i)
        {
            const auto& r = routes[(size_t) i];
            if (r.destination != id)
                continue;
            if (! any)
                m.addSectionHeader (displayName + " is moved by");
            any = true;
            juce::PopupMenu one;
            for (int k = 0; k < 6; ++k)
                one.addItem (100000 + i * 10 + k, avtext::number (amounts()[k] * 100.0, 0) + " %", true, std::abs (r.amount - amounts()[k]) < 0.005f);
            one.addSeparator();
            one.addItem (100000 + i * 10 + 8, r.enabled ? "Switch off" : "Switch on");
            one.addItem (100000 + i * 10 + 9, "Remove");
            m.addSubMenu (avtext::sourceName (r.source) + "  " + avtext::number (r.amount * 100.0, 0) + " %" + (r.enabled ? "" : " (off)"), one);
        }
        if (any)
            m.addSeparator();

        const auto sources = engine.modulation.getAllSourceNames();
        m.addSectionHeader ("Move " + displayName + " with");
        avtext::fillSourceMenu (m, sources, 1);
        m.addSeparator();
        m.addItem (99999, "Reset to " + (isCombo || isToggle || paramIdx < 0 ? juce::String ("default") : slider.getTextFromValue (engine.visual.getParamInfo (paramIdx).defaultVal)));

        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [self = juce::Component::SafePointer<ParamControl> (this), sources, routes] (int res)
        {
            if (self != nullptr && res > 0)
                self->menuChosen (res, sources, routes);
        });
    }

    static const std::array<float, 6>& amounts() { static const std::array<float, 6> a { 1.0f, 0.5f, 0.25f, 0.1f, -0.25f, -0.5f }; return a; }

    void menuChosen (int res, const juce::StringArray& sources, std::vector<ModRoute> routes)
    {
        if (res == 99999 && paramIdx >= 0)
        {
            const float def = engine.visual.getParamInfo (paramIdx).defaultVal;
            engine.performUndoable ("Reset " + displayName, [this, def] { engine.visual.setBase (paramIdx, def); });
            syncFromEngine();
        }
        else if (res >= 100000)
        {
            const int i = (res - 100000) / 10, what = (res - 100000) % 10;
            if (i >= (int) engine.modulation.getRoutes().size())
                return;
            auto r = routes[(size_t) i];
            engine.performUndoable ("Change what moves " + displayName, [&]
            {
                if (what == 9) { engine.modulation.removeRoute (i); return; }
                if (what == 8) r.enabled = ! r.enabled;
                else           r.amount = amounts()[(size_t) what];
                engine.modulation.updateRoute (i, r);
            });
        }
        else if (res <= sources.size())
        {
            ModRoute rt;
            rt.source      = sources[res - 1];
            rt.destination = id;
            rt.amount      = 0.5f;
            const auto name = avtext::sourceName (rt.source);
            engine.performUndoable (name + " moves " + displayName, [this, rt] { engine.modulation.addRoute (rt); });
            engine.setStatus (name + " now moves " + displayName + ". Right-click it again to change how much, or open the Animate page");
        }
    }

    Engine& engine;
    juce::String id, displayName, tip;
    int paramIdx = -1;
    juce::StringArray choices;
    std::vector<std::pair<std::function<bool()>, juce::String>> needs;
    bool isCombo = false, isToggle = false, dragging = false, wasUseful = true;
    float flashAlpha = 0.0f;
    int lastModPixel = -1000;

    juce::Label label;
    ParamSlider slider;
    juce::ComboBox combo;
    juce::ToggleButton toggle;
};
