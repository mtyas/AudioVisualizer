#pragma once
#include "Theme.h"

class PresetBrowserPanel final : public juce::Component,
                                 private juce::ListBoxModel
{
public:
    explicit PresetBrowserPanel (Engine& e) : engine (e)
    {
        searchBox.setTextToShowWhenEmpty ("Search names, tags and descriptions", avtheme::textMuted);
        searchBox.onTextChange = [this] { rebuildFilteredList(); };
        addAndMakeVisible (searchBox);

        static const char* cats[] = {
            "All", "3D & Geometry", "Shaders & 2D", "Webcam & Interactive",
            "Live Looper & Glitch", "Text & VJ", "Chaos & Generative", "MIDI Performance", "User"
        };
        for (int i = 0; i < 9; ++i)
        {
            catBtns[i].setButtonText (cats[i]);
            catBtns[i].onClick = [this, i, c = juce::String (cats[i])]
            {
                selectedCategory = (i == 0) ? "" : c;
                for (int k = 0; k < 9; ++k)
                    catBtns[k].setToggleState (k == i, juce::dontSendNotification);
                rebuildFilteredList();
            };
            addAndMakeVisible (catBtns[i]);
        }
        catBtns[0].setToggleState (true, juce::dontSendNotification);

        listBox.setModel (this);
        listBox.setRowHeight (30);
        listBox.setColour (juce::ListBox::backgroundColourId, avtheme::bgDark);
        addAndMakeVisible (listBox);

        // Save user preset form
        nameEdit.setTextToShowWhenEmpty ("My Custom Visual Preset", avtheme::textMuted);
        catEdit.setText ("User", false);
        tagsEdit.setTextToShowWhenEmpty ("3d, shader, custom", avtheme::textMuted);
        descEdit.setMultiLine (true);
        descEdit.setReturnKeyStartsNewLine (true);
        descEdit.setTextToShowWhenEmpty ("Describe this preset...", avtheme::textMuted);

        for (auto* c : { (juce::Component*) &nameEdit, (juce::Component*) &catEdit,
                         (juce::Component*) &tagsEdit, (juce::Component*) &descEdit,
                         (juce::Component*) &saveUserBtn, (juce::Component*) &exportBtn, (juce::Component*) &importBtn })
            addAndMakeVisible (c);

        saveUserBtn.onClick = [this]
        {
            if (engine.presets.saveUserPreset (nameEdit.getText(), catEdit.getText(), tagsEdit.getText(), descEdit.getText()))
                rebuildFilteredList();
        };
        exportBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Export Full Preset (.avpreset)", juce::File(), "*.avpreset;*.json");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                [this] (const juce::FileChooser& fc)
                {
                    if (fc.getResult() != juce::File())
                        fc.getResult().replaceWithText (juce::JSON::toString (engine.saveFullState(), true));
                });
        };
        importBtn.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Import Full Preset (.avpreset)", juce::File(), "*.avpreset;*.json");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this] (const juce::FileChooser& fc)
                {
                    if (fc.getResult() != juce::File())
                    {
                        const auto v = juce::JSON::parse (fc.getResult());
                        engine.performUndoable ("Import Preset File", [this, v] { engine.loadFullState (v); });
                    }
                });
        };

        programBtn.setTooltip ("Switch presets from your DAW: a program change on the plugin's MIDI track loads the preset with that number. "
                               "Program 1 is the first preset in the full list; your own come after the factory ones.");
        programBtn.onClick = [this] { engine.programChanges = programBtn.getToggleState(); };
        addAndMakeVisible (programBtn);
        rebuildFilteredList();
    }

    void syncAll()
    {
        programBtn.setToggleState (engine.programChanges.load(), juce::dontSendNotification);
        if (const int now = engine.presets.getCurrentIndex(); std::exchange (shownPreset, now) != now)
            fillForm (now);
        listBox.repaint();
        repaint();
    }

    int getNumRows() override { return (int) filteredIndices.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        if (row < 0 || row >= (int) filteredIndices.size())
            return;
        const int pIdx = filteredIndices[(size_t) row];
        const auto& p  = engine.presets.getPresets()[(size_t) pIdx];
        const bool isCurrent = (pIdx == engine.presets.getCurrentIndex());

        juce::ignoreUnused (selected);
        if (isCurrent || row % 2 != 0)
        {
            g.setColour (isCurrent ? avtheme::accentMain.withAlpha (0.18f) : avtheme::bgCard);
            g.fillRect (0, 0, width, height);
        }

        g.setColour (isCurrent ? avtheme::accentMain : avtheme::textBright);
        g.setFont (avtheme::font (13.0f, isCurrent));
        g.drawText ((p.isFactory ? juce::String() : juce::String (pIdx + 1) + ". ") + p.name, 12, 0, width * nameShare / 100 - 16, height, juce::Justification::centredLeft, true);

        g.setColour (avtheme::textNormal);
        g.setFont (avtheme::font (12.0f));
        g.drawText (p.category, width * nameShare / 100, 0, 150, height, juce::Justification::centredLeft, true);

        g.setColour (avtheme::textMuted);
        g.drawText (p.tags, width * nameShare / 100 + 158, 0, width - (width * nameShare / 100 + 168), height, juce::Justification::centredLeft, true);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row >= 0 && row < (int) filteredIndices.size())
        {
            const int pIdx = filteredIndices[(size_t) row];
            engine.presets.loadPreset (pIdx);
            shownPreset = pIdx;
            fillForm (pIdx);
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        avtheme::drawCard (g, cards[0], "Presets", juce::String (filteredIndices.size()) + " shown");
        avtheme::drawCard (g, cards[1], "This preset");
        g.setColour (avtheme::textMuted);
        g.setFont (avtheme::font (12.0f));
        const std::pair<const char*, const juce::Component*> labels[] = { { "Name", &nameEdit }, { "Category", &catEdit }, { "Tags", &tagsEdit } };
        for (const auto& l : labels)
            g.drawText (l.first, cards[1].getX() + 12, l.second->getY(), 60, l.second->getHeight(), juce::Justification::centredLeft);
        g.drawText ("Description", cards[1].getX() + 12, descEdit.getY() - 20, 120, 18, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto b = getLocalBounds();
        cards[1] = b.removeFromRight (320);
        b.removeFromRight (8);
        cards[0] = b;

        auto left = b.reduced (10, 0).withTrimmedBottom (10);
        searchBox.setBounds (left.removeFromTop (avtheme::cardHeader + 4).removeFromRight (juce::jmin (300, left.getWidth() / 2)).withSizeKeepingCentre (juce::jmin (300, left.getWidth() / 2), 24));
        left.removeFromTop (4);
        // The categories, as wide as their words, on as many lines as they need
        int x = 0, y = 0;
        for (auto& c : catBtns)
        {
            const int w = juce::GlyphArrangement::getStringWidthInt (avtheme::font (12.0f), c.getButtonText()) + 22;
            if (x + w > left.getWidth()) { x = 0; y += 28; }
            c.setBounds (left.getX() + x, left.getY() + y, w, 24);
            x += w + 5;
        }
        left.removeFromTop (y + 32);
        listBox.setBounds (left);

        auto right = cards[1].reduced (12, 0).withTrimmedTop (avtheme::cardHeader + 4).withTrimmedBottom (12);
        for (auto* e : { &nameEdit, &catEdit, &tagsEdit })
        {
            e->setBounds (right.removeFromTop (26).withTrimmedLeft (66));
            right.removeFromTop (6);
        }
        right.removeFromTop (20);
        programBtn.setBounds (right.removeFromBottom (24));
        right.removeFromBottom (10);
        auto files = right.removeFromBottom (28);
        exportBtn.setBounds (files.removeFromLeft (files.getWidth() / 2 - 3));
        importBtn.setBounds (files.withTrimmedLeft (6));
        right.removeFromBottom (6);
        saveUserBtn.setBounds (right.removeFromBottom (30));
        right.removeFromBottom (10);
        descEdit.setBounds (right.withHeight (juce::jmin (right.getHeight(), 220)));
    }

private:
    void fillForm (int index)
    {
        const auto& all = engine.presets.getPresets();
        if (index < 0 || index >= (int) all.size())
            return;
        const auto& p = all[(size_t) index];
        nameEdit.setText (p.name, false);
        catEdit.setText (p.category, false);
        tagsEdit.setText (p.tags, false);
        descEdit.setText (p.description, false);
    }

    void rebuildFilteredList()
    {
        filteredIndices.clear();
        const auto q = searchBox.getText().trim().toLowerCase();
        const auto& all = engine.presets.getPresets();
        for (int i = 0; i < (int) all.size(); ++i)
        {
            const auto& p = all[(size_t) i];
            if (selectedCategory.isNotEmpty())
            {
                if (selectedCategory == "User")
                {
                    if (p.isFactory) continue;
                }
                else if (p.category != selectedCategory)
                    continue;
            }
            if (q.isNotEmpty())
            {
                const auto hay = (p.name + " " + p.category + " " + p.tags + " " + p.description).toLowerCase();
                if (! hay.contains (q))
                    continue;
            }
            filteredIndices.push_back (i);
        }
        listBox.updateContent();
        listBox.repaint();
        repaint();
    }

    Engine& engine;
    juce::String selectedCategory;
    std::vector<int> filteredIndices;
    static constexpr int nameShare = 46; // of the list, in percent
    int shownPreset = -1;
    juce::Rectangle<int> cards[2];

    juce::TextEditor searchBox;
    juce::TextButton catBtns[9];
    juce::ListBox listBox;

    juce::TextEditor nameEdit, catEdit, tagsEdit, descEdit;
    juce::TextButton saveUserBtn { "Save as my own" }, exportBtn { "Export file..." }, importBtn { "Import file..." };
    juce::ToggleButton programBtn { "MIDI program changes pick presets" };
    std::unique_ptr<juce::FileChooser> chooser;
};
