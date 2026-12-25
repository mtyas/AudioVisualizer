#pragma once
#include "Theme.h"
#include <functional>

// A card with related parameter rows and any other full-width rows (buttons, editors). Hover the title for an explanation.
class ParamGroup final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ParamGroup (Engine& e, juce::String groupTitle, const juce::String& hint = {}) : engine (e), title (std::move (groupTitle))
    {
        setTooltip (hint);
    }

    ParamControl* addParam (const juce::String& id, const juce::String& label = {}, juce::StringArray choices = {})
    {
        auto c = std::make_unique<ParamControl> (engine, id, label, std::move (choices));
        addAndMakeVisible (*c);
        auto* raw = c.get();
        owned.push_back (std::move (c));
        rows.push_back ({ { raw }, {}, rowHeight, true });
        return raw;
    }

    // Full-width row of existing components (not owned). Weights default to equal widths.
    void addRow (std::vector<juce::Component*> comps, int height = 28, std::vector<float> weights = {})
    {
        for (auto* c : comps)
            addAndMakeVisible (c);
        rows.push_back ({ std::move (comps), std::move (weights), height, false });
    }

    ParamControl* find (const juce::String& id) const
    {
        for (auto& c : owned)
            if (c->getParamId() == id)
                return c.get();
        return nullptr;
    }

    int numParams() const { return (int) owned.size(); }
    // Rows open up a little when the page has room to spare; a tall row (an editor) takes what it is given
    void setSpare (int perParam, int forTallRow) { spare = perParam; tallSpare = forTallRow; }
    bool hasTallRow() const { for (auto& r : rows) if (r.height > 200) return true; return false; }

    int getPreferredHeight() const
    {
        int h = avtheme::cardHeader + 4;
        for (auto& r : rows)
            h += heightOf (r) + rowGap;
        return h + 8;
    }

    void syncFromEngine()
    {
        for (auto& c : owned)
            c->syncFromEngine();
    }

    void paint (juce::Graphics& g) override { avtheme::drawCard (g, getLocalBounds(), title); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 0);
        r.removeFromTop (avtheme::cardHeader + 4);
        for (auto& row : rows)
        {
            auto line = r.removeFromTop (heightOf (row));
            r.removeFromTop (rowGap);
            if (row.comps.size() == 1)
            {
                row.comps[0]->setBounds (line);
                continue;
            }
            float total = 0.0f;
            for (size_t i = 0; i < row.comps.size(); ++i)
                total += i < row.weights.size() ? row.weights[i] : 1.0f;
            const int gap = 8;
            const float avail = (float) (line.getWidth() - gap * ((int) row.comps.size() - 1));
            for (size_t i = 0; i < row.comps.size(); ++i)
            {
                const float wgt = i < row.weights.size() ? row.weights[i] : 1.0f;
                const int w = (i + 1 == row.comps.size()) ? line.getWidth() : (int) std::round (avail * wgt / total);
                row.comps[i]->setBounds (line.removeFromLeft (w));
                line.removeFromLeft (gap);
            }
        }
    }

private:
    struct Row { std::vector<juce::Component*> comps; std::vector<float> weights; int height; bool param; };
    int heightOf (const Row& r) const { return r.height + (r.param ? spare : r.height > 200 ? tallSpare : 0); }

    static constexpr int rowHeight = 26, rowGap = 2;
    Engine& engine;
    juce::String title;
    int spare = 0, tallSpare = 0;
    std::vector<std::unique_ptr<ParamControl>> owned;
    std::vector<Row> rows;
};

// Page of cards in as many columns as fit (each card goes to the shortest column), opened up to fill the height.
// It scrolls when they don't fit.
class FlowPanel final : public juce::Component
{
public:
    FlowPanel()
    {
        addAndMakeVisible (viewport);
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (9);
    }

    void addGroup (ParamGroup& g)
    {
        groups.push_back (&g);
        content.addAndMakeVisible (g);
    }

    void resized() override
    {
        viewport.setBounds (getLocalBounds());
        relayout();
    }

    void relayout()
    {
        const int gap = 8;
        if (! place (juce::jmax (200, getWidth()), gap))                                          // everything fits
            place (juce::jmax (200, getWidth() - viewport.getScrollBarThickness() - 4), gap);     // room for the scroll bar
    }

    void syncFromEngine()
    {
        for (auto* g : groups)
            g->syncFromEngine();
    }

    // Scroll so that the given component (a descendant of a group) is comfortably in view.
    void reveal (juce::Component& c)
    {
        relayout();
        const auto r = content.getLocalArea (&c, c.getLocalBounds());
        viewport.setViewPosition (0, juce::jmax (0, r.getY() - 80));
    }

private:
    struct Content final : public juce::Component {};

    bool place (int w, int gap)
    {
        // The fewest columns that show everything: the page is filled, and nothing is wider than it needs to be
        const int most = juce::jlimit (1, juce::jmax (1, (int) groups.size()), (w + gap) / (minColumnWidth + gap));
        int cols = 1;
        while (cols < most && ((w - gap * (cols - 1)) / cols > maxColumnWidth || tallestOf (cols, gap) > getHeight()))
            ++cols;
        const int colW = (w - gap * (cols - 1)) / cols;
        std::vector<std::vector<ParamGroup*>> columns ((size_t) cols);
        std::vector<int> heights ((size_t) cols, -gap);
        for (auto* g : groups)
        {
            g->setSpare (0, 0);
            const auto best = (size_t) std::distance (heights.begin(), std::min_element (heights.begin(), heights.end()));
            columns[best].push_back (g);
            heights[best] += g->getPreferredHeight() + gap;
        }
        const int tallest = heights.empty() ? 0 : *std::max_element (heights.begin(), heights.end());
        const bool fits = tallest <= getHeight();
        const int target = fits ? getHeight() : tallest;
        for (int c = 0; c < cols; ++c)
        {
            int params = 0;
            bool tall = false;
            for (auto* g : columns[(size_t) c]) { params += g->numParams(); tall = tall || g->hasTallRow(); }
            const int room = target - heights[(size_t) c];
            const int each = tall || params == 0 ? 0 : juce::jmin (18, room / params);
            int y = 0;
            for (auto* g : columns[(size_t) c])
            {
                g->setSpare (each, g->hasTallRow() ? room : 0);
                const int h = g->getPreferredHeight();
                g->setBounds (c * (colW + gap), y, colW, h);
                g->resized(); // the rows may have moved although the card has not
                y += h + gap;
            }
        }
        content.setSize (w, juce::jmax (target, 1));
        return fits;
    }

    int tallestOf (int cols, int gap)
    {
        std::vector<int> heights ((size_t) cols, -gap);
        for (auto* g : groups)
        {
            g->setSpare (0, 0);
            *std::min_element (heights.begin(), heights.end()) += g->getPreferredHeight() + gap;
        }
        return *std::max_element (heights.begin(), heights.end());
    }

    static constexpr int minColumnWidth = 320, maxColumnWidth = 640;
    juce::Viewport viewport;
    Content content;
    std::vector<ParamGroup*> groups;
};

// Small custom-painted strip for live read-outs (loop playhead, pose scope, ...).
class LiveStrip final : public juce::Component
{
public:
    std::function<void (juce::Graphics&, juce::Rectangle<float>)> painter;

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        avtheme::drawWell (g, r);
        if (painter)
            painter (g, r);
    }
};
