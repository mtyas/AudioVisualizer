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

        randomBtn.setTooltip ("Loads any preset of this group");
        randomBtn.onClick = [this] { engine.presets.randomPreset(); };
        addAndMakeVisible (randomBtn);
        rebuildCategories();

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
                         (juce::Component*) &saveUserBtn, (juce::Component*) &changeBtn, (juce::Component*) &deleteBtn, (juce::Component*) &exportBtn, (juce::Component*) &importBtn })
            addAndMakeVisible (c);

        saveUserBtn.onClick = [this]
        {
            if (engine.presets.saveUserPreset (nameEdit.getText(), catEdit.getText(), tagsEdit.getText(), descEdit.getText()))
                rebuildAll();
        };
        changeBtn.setTooltip ("Gives this preset of yours the name, category, tags and description written above. The look stays as it was saved");
        changeBtn.onClick = [this]
        {
            if (! engine.presets.renameUserPreset (engine.presets.getCurrentIndex(), nameEdit.getText(), catEdit.getText(), tagsEdit.getText(), descEdit.getText()))
                engine.setStatus ("Not changed: another preset has that name, or it's empty");
            rebuildAll();
        };
        deleteBtn.setTooltip ("Moves this preset of yours to the bin");
        deleteBtn.onClick = [this]
        {
            engine.presets.deleteUserPreset (engine.presets.getCurrentIndex());
            shownPreset = -1;
            rebuildAll();
        };
        nameEdit.onTextChange = [this] { updateButtons(); };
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
        {
            fillForm (now);
            const auto row = std::find (filteredIndices.begin(), filteredIndices.end(), now);
            if (row != filteredIndices.end())
                listBox.scrollToEnsureRowIsOnscreen ((int) (row - filteredIndices.begin()));
        }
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

        const bool starred = engine.presets.isFavourite (pIdx);
        juce::Path star;
        star.addStar ({ starWidth * 0.5f, (float) height * 0.5f }, 5, 2.8f, 6.5f);
        g.setColour (starred ? avtheme::accentMain : avtheme::textMuted);
        if (starred) g.fillPath (star);
        else         g.strokePath (star, juce::PathStrokeType (1.0f));

        g.setColour (isCurrent ? avtheme::accentMain : avtheme::textBright);
        g.setFont (avtheme::font (13.0f, isCurrent));
        g.drawText ((p.isFactory ? juce::String() : juce::String (pIdx + 1) + ". ") + p.name, starWidth, 0, width * nameShare / 100 - 4 - starWidth, height, juce::Justification::centredLeft, true);

        g.setColour (avtheme::textNormal);
        g.setFont (avtheme::font (12.0f));
        g.drawText (p.category, width * nameShare / 100, 0, 150, height, juce::Justification::centredLeft, true);

        g.setColour (avtheme::textMuted);
        g.drawText (p.tags, width * nameShare / 100 + 158, 0, width - (width * nameShare / 100 + 168), height, juce::Justification::centredLeft, true);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (row >= 0 && row < (int) filteredIndices.size())
        {
            const int pIdx = filteredIndices[(size_t) row];
            if (e.x < starWidth) // the star marks a preset without loading it
            {
                engine.presets.toggleFavourite (pIdx);
                rebuildFilteredList();
                return;
            }
            engine.presets.loadPreset (pIdx);
            shownPreset = pIdx;
            fillForm (pIdx);
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        avtheme::drawCard (g, cards[0], "Presets", juce::String (filteredIndices.size()) + " shown");
        if (filteredIndices.empty())
        {
            g.setColour (avtheme::textMuted);
            g.setFont (avtheme::font (13.0f));
            g.drawText (engine.presets.getGroup() == PresetManager::favouriteOnes && searchBox.isEmpty() ? "Click a preset's star to keep it here." : "Nothing here.",
                        listBox.getBounds(), juce::Justification::centred);
        }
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
        auto top = left.removeFromTop (avtheme::cardHeader + 4).removeFromRight (juce::jmin (390, left.getWidth() * 2 / 3));
        randomBtn.setBounds (top.removeFromRight (80).withSizeKeepingCentre (80, 24));
        top.removeFromRight (8);
        searchBox.setBounds (top.withSizeKeepingCentre (top.getWidth(), 24));
        left.removeFromTop (4);
        // The categories, as wide as their words, on as many lines as they need
        int x = 0, y = 0;
        for (auto& button : catBtns)
        {
            auto& c = *button;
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
        auto own = right.removeFromBottom (28);
        changeBtn.setBounds (own.removeFromLeft (own.getWidth() / 2 - 3));
        deleteBtn.setBounds (own.withTrimmedLeft (6));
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
        updateButtons();
    }

    void updateButtons()
    {
        const auto& all = engine.presets.getPresets();
        const int now = engine.presets.getCurrentIndex();
        const bool own = juce::isPositiveAndBelow (now, (int) all.size()) && ! all[(size_t) now].isFactory;
        changeBtn.setEnabled (own);
        deleteBtn.setEnabled (own);
        saveUserBtn.setButtonText (engine.presets.ownPresetExists (nameEdit.getText()) ? "Replace my preset" : "Save as my own");
    }

    void rebuildAll()
    {
        rebuildCategories();
        resized();
        rebuildFilteredList();
        updateButtons();
    }

    // The groups first, then the categories of the presets there are
    void rebuildCategories()
    {
        catBtns.clear();
        juce::StringArray names { PresetManager::everything, PresetManager::favouriteOnes, PresetManager::lastUsed, PresetManager::ownOnes };
        for (const auto& c : engine.presets.getCategories())
            names.addIfNotAlreadyThere (c);
        if (! names.contains (engine.presets.getGroup()))
            engine.presets.setGroup (PresetManager::everything);
        for (const auto& name : names)
        {
            auto* b = catBtns.add (new juce::TextButton (name));
            b->setToggleState (name == engine.presets.getGroup(), juce::dontSendNotification);
            b->onClick = [this, name]
            {
                engine.presets.setGroup (name); // the arrows stay in it too
                for (auto* other : catBtns)
                    other->setToggleState (other->getButtonText() == name, juce::dontSendNotification);
                rebuildFilteredList();
            };
            addAndMakeVisible (b);
        }
    }

    void rebuildFilteredList()
    {
        filteredIndices.clear();
        const auto q = searchBox.getText().trim().toLowerCase();
        const auto& all = engine.presets.getPresets();
        for (const int i : engine.presets.listed (engine.presets.getGroup()))
        {
            const auto& p = all[(size_t) i];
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
    std::vector<int> filteredIndices;
    static constexpr int nameShare = 46; // of the list, in percent
    static constexpr int starWidth = 30;
    int shownPreset = -1;
    juce::Rectangle<int> cards[2];

    juce::TextEditor searchBox;
    juce::OwnedArray<juce::TextButton> catBtns;
    juce::TextButton randomBtn { "Random" }, changeBtn { "Change details" }, deleteBtn { "Delete" };
    juce::ListBox listBox;

    juce::TextEditor nameEdit, catEdit, tagsEdit, descEdit;
    juce::TextButton saveUserBtn { "Save as my own" }, exportBtn { "Export file..." }, importBtn { "Import file..." };
    juce::ToggleButton programBtn { "MIDI program changes pick presets" };
    std::unique_ptr<juce::FileChooser> chooser;
};
