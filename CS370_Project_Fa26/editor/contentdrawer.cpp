#include "contentdrawer.h"

#include <algorithm>
#include <filesystem>

ContentDrawer::ContentDrawer(SceneModel& model, EditorController& controller)
    : model(model), controller(controller) {}

void ContentDrawer::init() {
    root = new Panel(0.0f, 0.0f);
    root->gapY = 6.0f;
    root->color = HUD_CANVAS;
    header = new Panel(0.0f, 0.0f);
    header->drawBackground = false;
    header->padX = 0.0f;
    header->padY = 0.0f;
    body = new Panel(0.0f, 0.0f);
    body->drawBackground = false;
    body->padX = 0.0f;
    body->padY = 0.0f;
    body->gapX = TILE_GAP;
    body->gapY = TILE_GAP;
    root->add(header, 0, 0);
    root->add(body, 0, 1);
    rebuild();
}

void ContentDrawer::clear_panel(Panel* panel) {
    for (auto& cell : panel->cells)
        HUD::instance().destroy_widget(cell.widget);
    panel->cells.clear();
    panel->children.clear();
}

int ContentDrawer::columns_for_width(float width) const {
    const float usable = width - root->padX * 2.0f + TILE_GAP;
    return std::max(1, static_cast<int>(usable / (TILE_W + TILE_GAP)));
}

float ContentDrawer::get_height() const {
    return root ? root->h : 0.0f;
}

void ContentDrawer::update() {
    if (!root) return;
    const float screenW = static_cast<float>(HUD::instance().get_screen_width());
    const float screenH = static_cast<float>(HUD::instance().get_screen_height());

    if (columns_for_width(screenW) != lastColumns) dirty = true;
    if (dirty) rebuild();

    // dock along the bottom edge, full width
    root->w = screenW;
    root->stretched = true;
    root->x = 0.0f;
    root->y = screenH - root->h;

    const AssetEntry* selected = model.get_assets().find(selectedPath);
    if (actionButton) {
        const char* label = selected ? asset_type_info(selected->type).actionLabel : "";
        actionButton->set_label(selected && *label ? label : "Open");
        actionButton->set_enabled(selected && *label);
    }
    for (auto& t : tiles)
        t.tile->selected = (t.relativePath == selectedPath);
}

void ContentDrawer::rebuild() {
    dirty = false;
    if (!model.get_assets().find(currentFolder) && !currentFolder.empty())
        currentFolder.clear();   // folder vanished after a rescan
    rebuild_header();
    rebuild_body();
}

void ContentDrawer::rebuild_header() {
    clear_panel(header);
    actionButton = nullptr;
    int col = 0;

    auto* toggle = new Button(48.0f, 40.0f, collapsed ? "> Content" : "v Content");
    toggle->color = HUD_SECTION;
    toggle->on_press = [this] { set_collapsed(!collapsed); };
    header->add(toggle, col++, 0);

    auto* up = new Button(48.0f, 40.0f, "Up");
    up->set_enabled(!currentFolder.empty());
    up->on_press = [this] { navigate(AssetDatabase::parent_folder(currentFolder)); };
    header->add(up, col++, 0);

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

    auto* newScene = new Button(48.0f, 40.0f, "New Scene");
    newScene->on_press = [this] {
        const std::string path = controller.create_scene();
        if (!path.empty()) { navigate("scenes"); }
    };
    header->add(newScene, col++, 0);

    auto* newMaterial = new Button(48.0f, 40.0f, "New Material");
    newMaterial->on_press = [this] {
        const std::string path = controller.create_material();
        if (path.empty()) return;
        navigate("materials");
        select("materials/" + std::filesystem::path(path).filename().string());
    };
    header->add(newMaterial, col++, 0);

    auto* refreshButton = new Button(48.0f, 40.0f, "Refresh");
    refreshButton->on_press = [this] { refresh(); };
    header->add(refreshButton, col++, 0);
}

void ContentDrawer::rebuild_body() {
    clear_panel(body);
    tiles.clear();
    body->set_hidden(collapsed);

    const float screenW = static_cast<float>(HUD::instance().get_screen_width());
    lastColumns = columns_for_width(screenW);

    const auto entries = model.get_assets().list(currentFolder);
    if (entries.empty()) {
        body->add(new Label(200.0f, 40.0f, "(empty folder)"), 0, 0);
        return;
    }

    int i = 0;
    for (const AssetEntry* e : entries) {
        const AssetTypeInfo& info = asset_type_info(e->type);
        auto* tile = new Tile(TILE_W, TILE_H, e->name, info.tag, info.tileColor);
        const std::string rel = e->relativePath;
        tile->draggable = (e->type != AssetType::Folder);
        tile->on_select = [this, rel] { select(rel); };
        tile->on_activate = [this, rel] { activate(rel); };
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
    collapsed = newCollapsed;
    dirty = true;
    rebuild();
}

void ContentDrawer::select(const std::string& relativePath) {
    selectedPath = relativePath;
}

void ContentDrawer::activate(const std::string& relativePath) {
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
    return nullptr;
}
