#pragma once

/** The library: groups, favourites, last used, and your own presets */
struct PresetTests
{
    std::function<void (bool, const juce::String&)> check;

    void run()
    {
        AVProcessor plugin;
        auto& pm = plugin.engine.presets;
        using PM = PresetManager;
        const auto current = [&] { return pm.getCurrentIndex(); };
        const auto category = pm.getPresets()[0].category;
        const auto inside = pm.listed (category);
        pm.setGroup (category);
        pm.loadPreset (inside.front());
        bool within = inside.size() > 1;
        for (size_t i = 1; i <= inside.size(); ++i) { pm.nextPreset(); within = within && current() == inside[i % inside.size()]; }
        pm.prevPreset();
        within = within && current() == inside.back();
        for (int i = 0; i < 20; ++i) { const int was = current(); pm.randomPreset(); within = within && current() != was && pm.getPresets()[(size_t) current()].category == category; }
        check (within, "the arrows and Random stay within the category");

        check (pm.saveUserPreset ("Test Look", "Test Shelf", "a", "b") && pm.listed (PM::ownOnes).size() == 1 && pm.listed (PM::lastUsed).front() == current()
                   && pm.getCategories().contains ("Test Shelf"), "a preset of your own brings its category along");
        pm.toggleFavourite (current());
        check (pm.renameUserPreset (current(), "Test Look Two", "Other Shelf", "c", "d") && pm.getCurrentPresetName() == "Test Look Two" && pm.isFavourite (current())
                   && ! pm.getCategories().contains ("Test Shelf") && pm.listed (PM::lastUsed).front() == current(), "renamed, it keeps its star");
        pm.saveUserPreset ("Test Look", "Test Shelf", "a", "b");
        check (! pm.renameUserPreset (current(), "Test Look Two", "", "", ""), "it can't take another preset's name");
        check (! pm.deleteUserPreset (0) && ! pm.renameUserPreset (0, "x", "", "", ""), "the factory presets stay as they are");
        pm.setGroup (PM::lastUsed);
        const auto order = pm.listed (PM::lastUsed);
        bool same = true;
        for (size_t i = 1; i < order.size(); ++i) { pm.nextPreset(); same = same && current() == order[i]; }
        check (same && pm.listed (PM::lastUsed) == order, "stepping through the last used ones keeps their order");
        pm.setGroup (PM::everything);
        for (int i = 2; --i >= 0;) pm.deleteUserPreset (pm.listed (PM::ownOnes).front());
        check (pm.listed (PM::ownOnes).empty() && pm.listed (PM::favouriteOnes).empty() && juce::isPositiveAndBelow (current(), (int) pm.getPresets().size()), "deleted, they leave nothing behind");
    }
};
