#ifndef CS370_FA26_CONTENTDRAWER_H
#define CS370_FA26_CONTENTDRAWER_H

#include <string>
#include <functional>
#include <unordered_map>
#include <vector>
#include "../scene/scenemodel.h"
#include "editorcontroller.h"
#include "../kitUI/widgets.h"

// Engine-style content browser docked along the bottom of the window (View).
// Shows the AssetDatabase one folder at a time as an icon grid. Click selects, double-click
// opens/adds/assigns through EditorController, tiles can be dragged onto the scene graph or
// the viewport. All asset behavior lives in the controller; this class only presents it.
class ContentDrawer {
public:
    ContentDrawer(SceneModel& model, EditorController& controller);

    void init();
    void update();                    // dock to the bottom edge, rebuild when needed

    void navigate(const std::string& folder);   // "" = assets root
    void refresh();                   // rescan the assets folder and rebuild
    void set_collapsed(bool newCollapsed);
    // View-side activation for a type (e.g. Material opens the Material Editor) instead of the
    // controller's activate_asset. Registered by EditorUI.
    void set_view_action(AssetType type, std::function<void(const AssetEntry&)> action);
    bool is_collapsed() const { return collapsed; }
    float get_height() const;

    // The asset a dragged widget stands for (nullptr if it is not one of our tiles).
    const AssetEntry* asset_for_widget(const Widget* w) const;

private:
    SceneModel& model;
    EditorController& controller;

    Panel* root = nullptr;
    Panel* header = nullptr;
    Panel* body = nullptr;
    Button* actionButton = nullptr;

    struct TileRef {
        Tile* tile = nullptr;
        std::string relativePath;
    };
    std::vector<TileRef> tiles;

    std::string currentFolder;
    std::string selectedPath;
    bool collapsed = false;
    bool dirty = true;
    int lastColumns = -1;

    static constexpr float TILE_W = 112.0f;
    static constexpr float TILE_H = 112.0f;
    static constexpr float TILE_GAP = 8.0f;

    std::unordered_map<int, std::function<void(const AssetEntry&)>> viewActions;
    void rebuild();
    void rebuild_header();
    void rebuild_body();
    void select(const std::string& relativePath);
    void activate(const std::string& relativePath);
    void run_primary_action();
    int columns_for_width(float width) const;
    void clear_panel(Panel* panel);
};

#endif // CS370_FA26_CONTENTDRAWER_H
