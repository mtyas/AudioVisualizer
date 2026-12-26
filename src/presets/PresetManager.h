#pragma once
#include <juce_core/juce_core.h>
#include "PresetKeys.h"
#include <vector>

class Engine;

struct PresetEntry
{
    juce::String name;
    juce::String category;
    juce::String author;
    juce::String tags;
    juce::String description;
    bool isFactory = true;
    juce::File file;
    juce::var stateData;

    juce::String key() const { return (isFactory ? "" : "own:") + category + "/" + name; }
};

class PresetManager
{
public:
    explicit PresetManager (Engine& e) : engine (e) {}

    void initialise();

    const std::vector<PresetEntry>& getPresets() const noexcept { return presets; }
    int getCurrentIndex() const noexcept { return currentIndex; }
    juce::String getCurrentPresetName() const;

    void loadPreset (int index);
    // Within the group chosen on the Library page
    void nextPreset();
    void prevPreset();
    void randomPreset();

    // The groups: everything, favourites, last used, your own, or a category
    static constexpr const char* everything = "All";
    static constexpr const char* favouriteOnes = "Favourites";
    static constexpr const char* lastUsed = "Last used";
    static constexpr const char* ownOnes = "Your presets";
    std::vector<int> listed (const juce::String& groupName) const; // in the order shown
    juce::StringArray getCategories() const;
    const juce::String& getGroup() const noexcept { return group; }
    void setGroup (const juce::String& g) { group = g; }
    bool isFavourite (int index) const { return favourites.contains (presets[(size_t) index].key()); }
    void toggleFavourite (int index) { favourites.toggle (presets[(size_t) index].key()); }

    bool saveUserPreset (const juce::String& name, const juce::String& category,
                         const juce::String& tags, const juce::String& description);
    bool deleteUserPreset (int index); // to the bin
    /** False if another preset has that name */
    bool renameUserPreset (int index, const juce::String& name, const juce::String& category,
                           const juce::String& tags, const juce::String& description);
    bool ownPresetExists (const juce::String& name) const { return name.trim().isNotEmpty() && fileFor (name).existsAsFile(); }
    void refreshUserPresets();

    static juce::File getUserPresetsFolder();

private:
    void buildFactoryPresets();

    Engine& engine;
    std::vector<PresetEntry> presets;
    int currentIndex = 0;

    static juce::File fileFor (const juce::String& name) { return getUserPresetsFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + ".avpreset"); }
    void step (int direction);
    PresetKeys favourites { getUserPresetsFolder().getChildFile ("favourites.txt") }, recent { getUserPresetsFolder().getChildFile ("last used.txt") };
    juce::String group = everything;
};
