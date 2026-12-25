#pragma once
#include "Theme.h"

inline void drawLogo (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace avtheme;
    g.setColour (accentMain);
    g.fillRoundedRectangle (r, r.getWidth() * 0.27f);
    g.setColour (bgDark);
    const float bars[] = { 0.45f, 0.8f, 0.6f, 0.95f, 0.5f }, w = r.getWidth() / 32.0f;
    for (int i = 0; i < 5; ++i)
    {
        const float h = 20.0f * w * bars[i];
        g.fillRoundedRectangle (r.getX() + (5.6f + (float) i * 4.6f) * w, r.getCentreY() - h * 0.5f, 2.8f * w, h, 1.4f * w);
    }
}

// Left-rail navigation item: title and what is found there
class NavButton final : public juce::Button
{
public:
    NavButton (const juce::String& title, const juce::String& subtitle) : juce::Button (title), heading (title), sub (subtitle)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paintButton (juce::Graphics& g, bool hot, bool) override
    {
        using namespace avtheme;
        const bool on = getToggleState();
        const auto r = getLocalBounds().toFloat().reduced (0.0f, 1.5f);
        if (on || hot)
        {
            g.setColour (on ? accentMain.withAlpha (0.13f) : juce::Colours::white.withAlpha (0.04f));
            g.fillRoundedRectangle (r, 6.0f);
        }
        if (on)
        {
            g.setColour (accentMain);
            g.fillRoundedRectangle (r.getX(), r.getY() + 8.0f, 3.0f, r.getHeight() - 16.0f, 1.5f);
        }
        auto row = getLocalBounds().withTrimmedLeft (14).withTrimmedRight (6);
        g.setColour (on ? textBright : textNormal);
        g.setFont (font (14.0f, true));
        g.drawText (heading, row.removeFromLeft (70), juce::Justification::centredLeft);
        g.setColour (textMuted);
        g.setFont (font (11.5f));
        g.drawText (sub, row, juce::Justification::centredLeft, true);
    }

private:
    juce::String heading, sub;
};

// The sixteen bands of the sound, and a dot that lights on hits. Repaints only when something moved.
class LevelsView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    LevelsView() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void()> onClick;

    void show (const float* bands, float hit)
    {
        bool moved = false;
        for (int i = 0; i < 16; ++i)
            moved = set (shown[i], juce::roundToInt (juce::jlimit (0.0f, 1.0f, bands[i]) * (float) (getHeight() - 10) * 2.0f)) || moved;
        if (set (shownHit, juce::roundToInt (juce::jlimit (0.0f, 1.0f, hit) * 20.0f)) || moved)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        avtheme::drawWell (g, r);
        const float w = (r.getWidth() - 14.0f) / 16.0f;
        for (int i = 0; i < 16; ++i)
        {
            const float h = juce::jmax (1.0f, (float) shown[i] * 0.5f);
            g.setColour (avtheme::accentMain.withAlpha (shown[i] > 0 ? 0.9f : 0.3f));
            g.fillRect (r.getX() + 7.0f + (float) i * w, r.getBottom() - 5.0f - h, w - 2.0f, h);
        }
        g.setColour (avtheme::accentMod.withAlpha (0.15f + 0.85f * (float) shownHit / 20.0f));
        g.fillEllipse (r.getRight() - 13.0f, r.getY() + 6.0f, 7.0f, 7.0f);
    }

    void mouseUp (const juce::MouseEvent& e) override { if (onClick && contains (e.getPosition())) onClick(); }

private:
    static bool set (int& a, int b) { return std::exchange (a, b) != b; }
    int shown[16] {}, shownHit = 0;
};

// What just happened, and what is connected
class StatusBar final : public juce::Component
{
public:
    struct Chip
    {
        juce::String text;
        bool on;
        bool operator== (const Chip& o) const { return on == o.on && text == o.text; }
    };

    void show (const juce::String& t, const std::vector<Chip>& c)
    {
        if (t == text && c == chips)
            return;
        text = t;
        chips = c;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace avtheme;
        g.fillAll (bgHeader);
        g.setColour (border);
        g.drawHorizontalLine (0, 0.0f, (float) getWidth());
        auto r = getLocalBounds().withTrimmedLeft (14).withTrimmedRight (22); // the corner is for resizing
        g.setFont (font (11.5f));
        for (const auto& c : chips)
        {
            auto cell = r.removeFromRight (84);
            g.setColour (c.on ? accentMain : textMuted.withAlpha (0.4f));
            g.fillEllipse ((float) cell.getX() + 8.0f, (float) cell.getCentreY() - 3.0f, 6.0f, 6.0f);
            g.setColour (c.on ? textNormal : textMuted);
            g.drawText (c.text, cell.withTrimmedLeft (20), juce::Justification::centredLeft);
        }
        g.setColour (textNormal);
        g.drawText (text, r, juce::Justification::centredLeft, true);
    }

private:
    juce::String text;
    std::vector<Chip> chips;
};

// Text field whose Up/Down keys steer the results list below it.
class SearchField final : public juce::TextEditor
{
public:
    std::function<void (int)> onArrow;

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::upKey)   { if (onArrow) onArrow (-1); return true; }
        if (k == juce::KeyPress::downKey) { if (onArrow) onArrow (1);  return true; }
        return juce::TextEditor::keyPressed (k);
    }
};

struct SearchEntry
{
    juce::String title, subtitle, haystack;
    juce::String paramId;     // set for a parameter
    int tab = -1;             // page to open (0..4), for non-parameter entries
    int subTab = -1;          // Animate page sub-tab (0..5)
};

// Drop-down list of search matches.
class SearchResultsList final : public juce::Component,
                                private juce::ListBoxModel
{
public:
    std::function<void (const SearchEntry&)> onPick;

    SearchResultsList()
    {
        list.setModel (this);
        list.setRowHeight (36);
        list.setMouseMoveSelectsRows (true);
        list.setMouseClickGrabsKeyboardFocus (false);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.setOutlineThickness (0);
        addAndMakeVisible (list);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void setResults (std::vector<SearchEntry> r)
    {
        results = std::move (r);
        list.updateContent();
        if (! results.empty())
            list.selectRow (0);
        list.repaint();
    }

    int size() const noexcept { return (int) results.size(); }

    void moveSelection (int delta)
    {
        if (results.empty())
            return;
        list.selectRow (juce::jlimit (0, (int) results.size() - 1, list.getSelectedRow() + delta));
    }

    const SearchEntry* getSelected() const
    {
        const int row = list.getSelectedRow();
        return row >= 0 && row < (int) results.size() ? &results[(size_t) row] : nullptr;
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.0f, 3.0f), 10.0f);
        g.setColour (avtheme::bgRaised);
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (avtheme::border.brighter (0.2f));
        g.drawRoundedRectangle (r, 10.0f, 1.0f);
    }

    void resized() override { list.setBounds (getLocalBounds().reduced (6)); }

private:
    int getNumRows() override { return (int) results.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) results.size())
            return;
        const auto& e = results[(size_t) row];
        if (selected)
        {
            g.setColour (avtheme::accentMain.withAlpha (0.16f));
            g.fillRoundedRectangle (0.0f, 1.0f, (float) w, (float) h - 2.0f, 6.0f);
        }
        g.setColour (avtheme::textBright);
        g.setFont (avtheme::font (13.0f, true));
        g.drawText (e.title, 10, 0, w - 150, h, juce::Justification::centredLeft);
        g.setColour (avtheme::textMuted);
        g.setFont (avtheme::font (11.5f));
        g.drawText (e.subtitle, w - 150, 0, 140, h, juce::Justification::centredRight);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row >= 0 && row < (int) results.size() && onPick)
            onPick (results[(size_t) row]);
    }

    juce::ListBox list;
    std::vector<SearchEntry> results;
};

// Flat link button used on the About page.
class LinkButton final : public juce::Button
{
public:
    LinkButton (const juce::String& text, juce::Colour colour, const juce::String& url)
        : juce::Button (text), label (text), accent (colour), target (url)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (url);
        onClick = [url] { juce::URL (url).launchInDefaultBrowser(); };
    }

    void paintButton (juce::Graphics& g, bool hot, bool down) override
    {
        using namespace avtheme;
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (accent.withAlpha (down ? 0.35f : (hot ? 0.28f : 0.18f)));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (accent.withAlpha (hot ? 1.0f : 0.8f));
        g.drawRoundedRectangle (r, 8.0f, 1.2f);
        g.setColour (textBright);
        g.setFont (font (13.5f, true));
        g.drawText (label, getLocalBounds().withTrimmedLeft (4), juce::Justification::centred);
    }

private:
    juce::String label;
    juce::Colour accent;
    juce::String target;
};

// "About & support" card: who made it, where to find more, how to help.
class AboutContent final : public juce::Component
{
public:
    static constexpr const char* kWebsite = "https://mtyas.com";
    static constexpr const char* kKofi    = "https://ko-fi.com/mtyas";
    static constexpr const char* kRepo    = "https://github.com/mtyas/AudioVisualizer";

    AboutContent()
    {
        setSize (500, 460);
        struct Item { const char* text; juce::uint32 col; const char* url; };
        static const Item items[] = {
            { "Visit mtyas.com",                 0xff8fb7bd, kWebsite },
            { "Support me on Ko-fi",             0xffc4786c, kKofi },
            { "Source code on GitHub",           0xff8b9297, kRepo },
            { "Report a bug / request a feature", 0xff8b9297, "https://github.com/mtyas/AudioVisualizer/issues" },
        };
        for (const auto& it : items)
        {
            buttons.push_back (std::make_unique<LinkButton> (it.text, juce::Colour (it.col), it.url));
            addAndMakeVisible (*buttons.back());
        }
        resized(); // setSize() above ran before the buttons existed
    }

    void paint (juce::Graphics& g) override
    {
        using namespace avtheme;
        g.fillAll (bgRaised);
        auto r = getLocalBounds().reduced (26, 22);

        auto logo = juce::Rectangle<float> ((float) r.getX(), (float) r.getY(), 64.0f, 64.0f);
        drawLogo (g, logo);

        auto text = r.withTrimmedLeft (82);
        g.setColour (textBright);
        g.setFont (font (24.0f, true));
        g.drawText ("AudioVisualizer", text.removeFromTop (32), juce::Justification::centredLeft);
        g.setColour (accentMain);
        g.setFont (font (15.0f, true));
        g.drawText ("by mtyas", text.removeFromTop (22), juce::Justification::centredLeft);
        g.setColour (textMuted);
        g.setFont (font (12.0f));
       #ifdef JucePlugin_VersionString
        const juce::String version (JucePlugin_VersionString);
       #else
        const juce::String version ("0.77");
       #endif
        g.drawText ("Version " + version, text.removeFromTop (18), juce::Justification::centredLeft);

        r.removeFromTop (84);
        g.setColour (textNormal);
        g.setFont (font (13.0f));
        g.drawFittedText ("A sound-reactive visual plugin for VST3, CLAP, AU and standalone use. "
                          "Stack layers, animate them with audio, MIDI, LFOs and your webcam, and send the picture to a window "
                          "that stays on top of your DAW.",
                          r.removeFromTop (66), juce::Justification::topLeft, 4);

        g.setColour (textBright);
        g.setFont (font (13.5f, true));
        g.drawText ("Find me & say thanks", r.withTop (r.getY() + 4).removeFromTop (24), juce::Justification::centredLeft);

        // footer
        auto foot = getLocalBounds().reduced (26, 0).removeFromBottom (74);
        g.setColour (border);
        g.drawHorizontalLine (foot.getY(), (float) foot.getX(), (float) foot.getRight());
        g.setColour (textMuted);
        g.setFont (font (11.5f));
        g.drawFittedText ("Free and open source. Engine under AGPLv3; the Content Pack (shaders, scripts, models, presets) is MIT / CC0.\n"
                          "Built with JUCE, clap-juce-extensions and tinygltf.",
                          foot.reduced (0, 8), juce::Justification::centredLeft, 3);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (26, 0);
        r.removeFromTop (22 + 84 + 66 + 32);
        const int h = 40, gap = 10;
        for (auto& b : buttons)
        {
            b->setBounds (r.removeFromTop (h));
            r.removeFromTop (gap);
        }
    }

private:
    std::vector<std::unique_ptr<LinkButton>> buttons;
};

// "How it works" card shown from the ? button.
class HelpContent final : public juce::Component
{
public:
    HelpContent() { setSize (560, 520); }

    void paint (juce::Graphics& g) override
    {
        using namespace avtheme;
        g.fillAll (bgRaised);
        auto r = getLocalBounds().reduced (22, 18);
        g.setColour (textBright);
        g.setFont (font (18.0f, true));
        g.drawText ("How AudioVisualizer works", r.removeFromTop (28), juce::Justification::centredLeft);
        g.setColour (textMuted);
        g.setFont (font (12.5f));
        g.drawFittedText ("Sound and motion go in, get turned into control signals, and those move the visuals. "
                          "Work through the pages on the left in order.",
                          r.removeFromTop (38), juce::Justification::topLeft, 2);
        r.removeFromTop (6);

        struct Step { const char* title; const char* body; };
        const Step steps[] = {
            { "Compose", "Stack up to 13 layers of your choice: 3D scene, shader, spectrum, gradient, video, webcam, text. Drag to reorder and blend them." },
            { "Style", "Effects on the whole picture: feedback trails, bloom, kaleidoscope, glitch and colour grade." },
            { "Animate", "Sound, MIDI, LFOs, envelopes, chaos and sequencers can move any setting. Quick way: right-click a slider." },
            { "Patch", "Advanced. Wire signals through remap, smooth, math and script nodes for custom behaviour." },
            { "Library", "42 factory presets to start from. Save your own, import and export files." },
        };
        for (const auto& s : steps)
        {
            auto row = r.removeFromTop (54);
            g.setColour (textBright);
            g.setFont (font (14.0f, true));
            g.drawText (s.title, row.removeFromTop (20), juce::Justification::centredLeft);
            g.setColour (textNormal);
            g.setFont (font (12.0f));
            g.drawFittedText (s.body, row, juce::Justification::topLeft, 2);
        }

        r.removeFromTop (6);
        g.setColour (border);
        g.drawHorizontalLine (r.getY(), (float) r.getX(), (float) r.getRight());
        r.removeFromTop (10);
        g.setColour (textBright);
        g.setFont (font (13.0f, true));
        g.drawText ("Handy to know", r.removeFromTop (20), juce::Justification::centredLeft);
        g.setColour (textNormal);
        g.setFont (font (12.0f));
        const juce::String tips[] = {
            "The picture at the top left is live: drag it to move the selected layer, turn the wheel to size it. \"Window\" shows it on its own; there, T keeps it on top and F11 fills the screen.",
            "Double-click any slider to reset it, hold Shift for fine moves, click its number to type. " + avtext::shortcut ("Z") + " and " + avtext::shortcut ("Y")
                + " undo and redo everything, " + avtext::shortcut ("F") + " finds any setting.",
            "Amber always means movement: the amber bar on a slider is where your sources have taken it right now.",
        };
        for (const auto& t : tips)
            g.drawFittedText (juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xa2  ")) + t, r.removeFromTop (38), juce::Justification::topLeft, 2);
    }
};
