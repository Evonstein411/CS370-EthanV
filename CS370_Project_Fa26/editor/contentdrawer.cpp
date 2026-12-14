#include "contentdrawer.h"

#include <algorithm>
#include <filesystem>

ContentDrawer::ContentDrawer(SceneModel& model, EditorController& controller)
    : model(model), controller(controller) {}

void ContentDrawer::init() {
    // same chrome as the other panels; docked full width along the bottom, resized from the
    // drag handle on its top edge, collapsible from the header arrow
    panel = new DockPanel(0.0f, 0.0f, 800.0f, DEFAULT_HEIGHT, "Content");
    panel->dock = DockPanel::Dock::Bottom;
    panel->autoSize = false;
    panel->movable = false;
    panel->resizeEdges = DockPanel::EDGE_TOP;
    panel->minH = MIN_HEIGHT;
    panel->color = HUD_CANVAS;
    header = panel->header_extras();   // breadcrumbs and actions live in the header (".." tile goes up)
    header->gapX = 4.0f;
    body = panel->content;             // tiles scroll when the drawer is short
    body->padX = 0.0f;
    body->padY = 4.0f;
    body->gapX = TILE_GAP;
    body->gapY = TILE_GAP;
    contextMenu = new ContextMenu();
    rebuild();
}

// Context menu rows for a tile. Adding Copy/Paste later is one more row here.
const std::vector<ContentDrawer::Command>& ContentDrawer::commands() {
    static const std::vector<Command> COMMANDS = {
        {"Open",   [](ContentDrawer& d, const AssetEntry& a) { d.activate(a.relativePath); },
                   [](const AssetEntry& a) { return a.type == AssetType::Folder || *asset_type_info(a.type).actionLabel; }},
        {"Rename", [](ContentDrawer& d, const AssetEntry& a) { if (d.onRenameRequest) d.onRenameRequest(a.relativePath); },
                   [](const AssetEntry& a) { return a.type != AssetType::Folder; }},
        {"Delete", [](ContentDrawer& d, const AssetEntry& a) { if (d.onDeleteRequest) d.onDeleteRequest(a.relativePath); },
                   [](const AssetEntry& a) { return a.type != AssetType::Folder; }},
    };
    return COMMANDS;
}

void ContentDrawer::open_context_menu(const std::string& relativePath, float x, float y) {
    const AssetEntry* e = model.get_assets().find(relativePath);
    if (!e || !contextMenu) return;
    select(relativePath);
    std::vector<ContextMenu::Item> items;
    for (const Command& c : commands()) {
        const std::string rel = relativePath;
        const bool applies = !c.applies || c.applies(*e);
        auto run = c.run;
        items.push_back({c.label, [this, rel, run] {
            if (const AssetEntry* a = model.get_assets().find(rel)) run(*this, *a);
        }, [applies] { return applies; }});
    }
    contextMenu->open_at(x, y, std::move(items));
}

Tile* ContentDrawer::tile_for(const std::string& relativePath) const {
    if (relativePath == PARENT_TILE) return parentTile;
    for (const auto& t : tiles)
        if (t.relativePath == relativePath) return t.tile;
    return nullptr;
}

// The "+" tile: the folder's asset type says what it does (AssetTypeInfo::create).
void ContentDrawer::run_create() {
    const AssetTypeInfo* info = asset_type_for_folder(currentFolder);
    if (!info) return;
    if (info->create == AssetCreate::New && controller.can_create_asset(info->type)) {
        const std::string path = controller.create_asset(info->type);
        if (path.empty()) return;
        const std::string rel = model.get_assets().to_relative(path);
        refresh();
        select(rel);
        if (onCreated) onCreated(info->type, rel);
    } else if (info->create == AssetCreate::Import && onImport) {
        onImport(info->type);
    }
}

void ContentDrawer::clear_panel(Panel* panel) {
    for (auto& cell : panel->cells)
        HUD::instance().destroy_widget(cell.widget);
    panel->cells.clear();
    panel->children.clear();
}

int ContentDrawer::columns_for_width(float width) const {
    const float usable = width - DockPanel::BORDER * 2.0f - DockPanel::SCROLLBAR_W + TILE_GAP;
    return std::max(1, static_cast<int>(usable / (TILE_W + TILE_GAP)));
}

float ContentDrawer::get_height() const {
    return is_visible() ? panel->h : 0.0f;
}

void ContentDrawer::set_visible(bool visible) {
    if (!panel) return;
    if (visible) panel->open();
    else panel->close();
}

void ContentDrawer::update() {
    if (!panel) return;
    const float screenW = static_cast<float>(HUD::instance().get_screen_width());
    const float screenH = static_cast<float>(HUD::instance().get_screen_height());

    if (columns_for_width(screenW) != lastColumns) dirty = true;
    if (model.get_assets().get_revision() != lastAssetRevision) dirty = true;   // rescanned (import, rename, delete)
    if (dirty) rebuild();

    panel->maxH = screenH * MAX_HEIGHT_FRACTION;
    panel->layout();   // docked: full width along the bottom edge

    const AssetEntry* selected = model.get_assets().find(selectedPath);
    const bool parentSel = parent_selected();
    if (actionButton) {
        const char* label = selected ? asset_type_info(selected->type).actionLabel : "";
        actionButton->set_label(selected && *label && !parentSel ? label : "Open");
        actionButton->set_enabled(parentSel || (selected && *label));
    }
    for (auto& t : tiles)
        t.tile->selected = (t.relativePath == selectedPath);
    if (parentTile) parentTile->selected = parentSel;
}

void ContentDrawer::rebuild() {
    dirty = false;
    lastAssetRevision = model.get_assets().get_revision();
    if (selectedPath == PARENT_TILE) {
        if (currentFolder.empty()) selectedPath.clear();
    } else if (!selectedPath.empty() && !model.get_assets().find(selectedPath)) selectedPath.clear();
    if (!model.get_assets().find(currentFolder) && !currentFolder.empty())
        currentFolder.clear();   // folder vanished after a rescan
    rebuild_header();
    rebuild_body();
}

void ContentDrawer::rebuild_header() {
    clear_panel(header);
    actionButton = nullptr;
    int col = 0;


    // breadcrumb: assets > meshes > props, each segment navigates
    auto* rootCrumb = new Button(48.0f, 40.0f, "assets");
    rootCrumb->color = HUD_DROPFIELD;
    rootCrumb->on_press = [this] { navigate(""); };
    header->add(rootCrumb, col++, 0);
    std::string path;
    size_t start = 0;
    while (start < currentFolder.size()) {
        const size_t slash = currentFolder.find('/', start);
        const std::string part = currentFolder.substr(start, slash == std::string::npos ? std::string::npos : slash - start);
        path = path.empty() ? part : path + "/" + part;
        header->add(new Label(20.0f, 40.0f, ">"), col++, 0);
        auto* crumb = new Button(48.0f, 40.0f, part);
        crumb->color = HUD_DROPFIELD;
        crumb->on_press = [this, path] { navigate(path); };
        header->add(crumb, col++, 0);
        if (slash == std::string::npos) break;
        start = slash + 1;
    }

    header->add(new Spacer(24.0f, 40.0f), col++, 0);

    actionButton = new Button(48.0f, 40.0f, "Open");
    actionButton->on_press = [this] { run_primary_action(); };
    header->add(actionButton, col++, 0);

    auto* refreshButton = new Button(48.0f, 40.0f, "Refresh");
    refreshButton->on_press = [this] { refresh(); };
    header->add(refreshButton, col++, 0);
}

void ContentDrawer::rebuild_body() {
    clear_panel(body);
    tiles.clear();

    const float screenW = static_cast<float>(HUD::instance().get_screen_width());
    lastColumns = columns_for_width(screenW);

    const auto entries = model.get_assets().list(currentFolder);
    int i = 0;
    createTile = nullptr;
    parentTile = nullptr;
    // ".." first (before "+") while below the assets root, like the file browser
    if (!currentFolder.empty()) {
        const vmath::vec4 c = asset_type_info(AssetType::Folder).tileColor;
        parentTile = new Tile(TILE_W, TILE_H, "..", "..", c);
        parentTile->on_select = [this] {
            selectedPath = PARENT_TILE;
            if (onSelect) onSelect(selectedPath);
        };
        parentTile->on_activate = [this] { navigate(AssetDatabase::parent_folder(currentFolder)); };
        body->add(parentTile, i % lastColumns, i / lastColumns);
        ++i;
    }
    // "+" tile first, when the folder belongs to an asset type that can be created or imported
    if (const AssetTypeInfo* info = asset_type_for_folder(currentFolder); info && info->create != AssetCreate::None) {
        const vmath::vec4 c = info->tileColor;
        createTile = new Tile(TILE_W, TILE_H, info->createLabel, "+", vmath::vec4(c[0] * 0.6f, c[1] * 0.6f, c[2] * 0.6f, 1.0f));
        createTile->on_select = [this] { run_create(); };   // one click; a quick second click does nothing
        body->add(createTile, i % lastColumns, i / lastColumns);
        ++i;
    }
    if (entries.empty() && !createTile && !parentTile) {
        body->add(new Label(200.0f, 40.0f, "(empty folder)"), 0, 0);
        return;
    }

    for (const AssetEntry* e : entries) {
        const AssetTypeInfo& info = asset_type_info(e->type);
        auto* tile = new Tile(TILE_W, TILE_H, e->name, info.tag, info.tileColor);
        const std::string rel = e->relativePath;
        tile->draggable = (e->type != AssetType::Folder);
        tile->on_select = [this, rel] { select(rel); };
        tile->on_activate = [this, rel] { activate(rel); };
        tile->on_context_menu = [this, rel](float mx, float my) { open_context_menu(rel, mx, my); };
        body->add(tile, i % lastColumns, i / lastColumns);
        tiles.push_back({tile, rel});
        ++i;
    }
}

void ContentDrawer::navigate(const std::string& folder) {
    currentFolder = folder;
    selectedPath.clear();
    dirty = true;
    rebuild();
}

void ContentDrawer::refresh() {
    controller.rescan_assets();
    dirty = true;
    rebuild();
}

void ContentDrawer::set_collapsed(bool newCollapsed) {
    if (panel) panel->set_collapsed(newCollapsed);
}

void ContentDrawer::select(const std::string& relativePath) {
    if (relativePath == PARENT_TILE) {   // the ".." tile, only meaningful below the root
        if (!currentFolder.empty()) selectedPath = PARENT_TILE;
        if (onSelect) onSelect(selectedPath);
        return;
    }
    const std::string folder = AssetDatabase::parent_folder(relativePath);
    if (folder != currentFolder && model.get_assets().find(relativePath)) {
        currentFolder = folder;
        dirty = true;
    }
    selectedPath = relativePath;
    if (onSelect) onSelect(relativePath);
}

void ContentDrawer::activate(const std::string& relativePath) {
    if (relativePath == PARENT_TILE) {
        if (!currentFolder.empty()) navigate(AssetDatabase::parent_folder(currentFolder));
        return;
    }
    const AssetEntry* e = model.get_assets().find(relativePath);
    if (!e) return;
    if (e->type == AssetType::Folder) {
        navigate(e->relativePath);
        return;
    }
    selectedPath = relativePath;
    if (const auto it = viewActions.find(static_cast<int>(e->type)); it != viewActions.end() && it->second) {
        it->second(*e);
        return;
    }
    controller.activate_asset(*e);
}

void ContentDrawer::set_view_action(AssetType type, std::function<void(const AssetEntry&)> action) {
    viewActions[static_cast<int>(type)] = std::move(action);
}

void ContentDrawer::run_primary_action() {
    if (!selectedPath.empty()) activate(selectedPath);
}

const AssetEntry* ContentDrawer::asset_for_widget(const Widget* w) const {
    for (const auto& t : tiles)
        if (t.tile == w) return model.get_assets().find(t.relativePath);
    return nullptr;   // ".." and "+" are not assets
}
