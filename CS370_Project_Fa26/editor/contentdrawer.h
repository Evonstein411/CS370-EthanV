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
// the viewport. Below the assets root the first tile is ".." (before the "+" tile): click
// selects it, double-click or Open goes to the parent folder; it has no context menu. All asset behavior lives in the controller; this class only presents it.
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
    bool is_collapsed() const { return panel && panel->collapsed; }
    float get_height() const;          // 0 while hidden
    // shown/hidden (View menu, X, Ctrl+Space); the height is remembered while hidden
    bool is_visible() const { return panel && panel->is_open(); }
    void set_visible(bool visible);
    void toggle_visible() { set_visible(!is_visible()); }
    DockPanel* get_panel() const { return panel; }

    // The asset a dragged widget stands for (nullptr if it is not one of our tiles).
    const AssetEntry* asset_for_widget(const Widget* w) const;

    const std::string& get_selected_path() const { return selectedPath; }
    const std::string& get_current_folder() const { return currentFolder; }
    void select(const std::string& relativePath);   // also navigates to its folder

    // View hooks, set by EditorUI (dialogs, panels and import flows live there)
    std::function<void(const std::string& relativePath)> onSelect;          // a tile was selected
    std::function<void(const std::string& relativePath)> onRenameRequest;   // context menu Rename
    std::function<void(const std::string& relativePath)> onDeleteRequest;   // context menu Delete
    std::function<void(AssetType type, const std::string& relativePath)> onCreated;   // after a "+" New
    std::function<void(AssetType type)> onImport;                           // "+" for AssetCreate::Import

    // Right-click commands on a tile: one row each, so Copy/Paste are one more entry later.
    struct Command {
        const char* label;
        std::function<void(ContentDrawer&, const AssetEntry&)> run;
        std::function<bool(const AssetEntry&)> applies;   // greyed out otherwise
    };
    static const std::vector<Command>& commands();
    ContextMenu* get_context_menu() const { return contextMenu; }
    void open_context_menu(const std::string& relativePath, float x, float y);
    void run_create();                   // the "+" tile of the current folder
    Tile* get_create_tile() const { return createTile; }
    Tile* tile_for(const std::string& relativePath) const;   // PARENT_TILE ("..") finds the ".." tile
    Tile* get_parent_tile() const { return parentTile; }
    bool parent_selected() const { return selectedPath == PARENT_TILE; }
    static constexpr const char* PARENT_TILE = "..";

private:
    SceneModel& model;
    EditorController& controller;

    DockPanel* panel = nullptr;   // docked bottom, resized from its top edge
    Panel* header = nullptr;
    Panel* body = nullptr;
    Button* actionButton = nullptr;
    ContextMenu* contextMenu = nullptr;
    Tile* createTile = nullptr;          // "+" tile of the folder's asset type, if any
    Tile* parentTile = nullptr;          // ".." tile while below the assets root
    unsigned lastAssetRevision = 0;

    struct TileRef {
        Tile* tile = nullptr;
        std::string relativePath;
    };
    std::vector<TileRef> tiles;

    std::string currentFolder;
    std::string selectedPath;            // relative asset path, PARENT_TILE for "..", or ""
    bool dirty = true;
    int lastColumns = -1;

    static constexpr float TILE_W = 112.0f;
    static constexpr float TILE_H = 112.0f;
    static constexpr float TILE_GAP = 8.0f;
    static constexpr float DEFAULT_HEIGHT = 240.0f;
    static constexpr float MIN_HEIGHT = 110.0f;
    static constexpr float MAX_HEIGHT_FRACTION = 0.75f;   // of the window height

    std::unordered_map<int, std::function<void(const AssetEntry&)>> viewActions;
    void rebuild();
    void rebuild_header();
    void rebuild_body();
    void activate(const std::string& relativePath);
    void run_primary_action();
    int columns_for_width(float width) const;
    void clear_panel(Panel* panel);
};

#endif // CS370_FA26_CONTENTDRAWER_H
