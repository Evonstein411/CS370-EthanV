#include "filebrowser.h"
#include "hud.h"
#include "../common/GLFWutils.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace {
    std::string lower(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }
    const vmath::vec4 FOLDER_COLOR(0.42f, 0.34f, 0.20f, 0.95f);
}

FileBrowser::FileBrowser() : DockPanel(0.0f, 0.0f, 660.0f, 540.0f, "Open File") {
    autoSize = false;
    collapsible = false;
    minW = 360.0f;
    minH = 220.0f;
    overlay = true;            // above the editor panels; Escape closes it like other popups
    set_priority(80);          // below dialogs (90) and dropdown popups (100)
    on_dismiss = [this] { close_browser(); };

    Panel* header = header_extras();
    header->gapX = 4.0f;
    upButton = new Button(56.0f, 36.0f, "Up");
    upButton->textSize = ROW_TEXT;
    upButton->on_press = [this] { go_up(); };
    header->add(upButton, 0, 0);
    openButton = new Button(70.0f, 36.0f, "Open");
    openButton->textSize = ROW_TEXT;
    openButton->on_press = [this] { open_selected(); };
    header->add(openButton, 1, 0);
    filterLabel = new Label(120.0f, 36.0f, "");
    filterLabel->textSize = 20.0f;
    filterLabel->color = vmath::vec4(0.0f, 0.0f, 0.0f, 0.0f);
    filterLabel->textColor = ALT_TEXT_COLOR;
    header->add(filterLabel, 2, 0);

    content->gapY = 2.0f;
    content->padY = 4.0f;
    hide();
    currentPath = get_default_path();
    set_filter({});
}

std::string FileBrowser::get_default_path() const {
    if (startLocation == StartLocation::CWD) return fs::current_path().string();
    const char* home = std::getenv("HOME");
    if (!home) home = std::getenv("USERPROFILE");
    return home ? std::string(home) : fs::current_path().string();
}

void FileBrowser::set_filter(const std::vector<std::string>& extensions) {
    allowedExtensions.clear();
    for (std::string ext : extensions) {
        if (ext.empty()) continue;
        if (ext[0] != '.') ext = "." + ext;
        allowedExtensions.push_back(lower(ext));
    }
    std::string text = "Filter:";
    if (allowedExtensions.empty()) text += " any file";
    for (const std::string& e : allowedExtensions) text += " " + e;
    if (filterLabel) {
        filterLabel->set_text(text);
        filterLabel->w = filterLabel->prefW = measure_text(text, filterLabel->textSize) + HUD_PAD_X * 2.0f;
    }
}

bool FileBrowser::passes_filter(const fs::path& p) const {
    if (allowedExtensions.empty()) return true;
    const std::string ext = lower(p.extension().string());
    return std::find(allowedExtensions.begin(), allowedExtensions.end(), ext) != allowedExtensions.end();
}

std::vector<FileBrowser::Entry> FileBrowser::read_folder(const std::string& folder) const {
    std::vector<Entry> folders, files;
    std::error_code ec;
    for (fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end; it.increment(ec)) {
        const fs::path& p = it->path();
        const std::string name = p.filename().string();
        if (name.empty() || name[0] == '.') continue;   // hidden files and folders
        std::error_code typeEc;
        if (it->is_directory(typeEc)) folders.push_back({p.string(), name, true, nullptr});
        else if (it->is_regular_file(typeEc) && passes_filter(p)) files.push_back({p.string(), name, false, nullptr});
    }
    auto byName = [](const Entry& a, const Entry& b) { return lower(a.name) < lower(b.name); };
    std::sort(folders.begin(), folders.end(), byName);
    std::sort(files.begin(), files.end(), byName);
    folders.insert(folders.end(), files.begin(), files.end());
    return folders;
}

void FileBrowser::open_browser(const std::string& startPath) {
    std::error_code ec;
    if (!startPath.empty() && fs::is_directory(startPath, ec)) currentPath = startPath;
    else if (currentPath.empty() || !fs::is_directory(currentPath, ec)) currentPath = get_default_path();
    selectedPath.clear();
    lastClickTime = -1.0;
    open();
    HUD::instance().raise(this);
    refresh();
    if (!userPlaced) {
        // centered the first time; afterwards it opens where the user left it
        const float sw = static_cast<float>(HUD::instance().get_screen_width());
        const float sh = static_cast<float>(HUD::instance().get_screen_height());
        if (sw > 0.0f) x = std::max(0.0f, (sw - w) * 0.5f);
        if (sh > 0.0f) y = std::max(0.0f, (sh - panelH) * 0.4f);
    }
    layout();
}

void FileBrowser::close_browser() {
    if (!hidden) close();
}

void FileBrowser::navigate(const std::string& folder) {
    std::error_code ec;
    if (!fs::is_directory(folder, ec)) return;
    currentPath = fs::path(folder).lexically_normal().string();
    if (currentPath.size() > 1 && (currentPath.back() == '/' || currentPath.back() == '\\')) currentPath.pop_back();
    selectedPath.clear();
    lastClickTime = -1.0;
    refresh();
    scroll_to(0.0f);
    scroll_x_to(0.0f);
}

void FileBrowser::go_up() {
    const fs::path p(currentPath);
    if (p.has_parent_path() && p.parent_path() != p) navigate(p.parent_path().string());
}

void FileBrowser::select(const std::string& path) {
    selectedPath = path;
    update_buttons();
}

void FileBrowser::choose(const std::string& path) {
    selectedPath = path;
    std::function<void(const std::string&)> callback = onFileSelected;   // copy: the callback may reopen us
    close_browser();
    if (callback) callback(path);
}

void FileBrowser::activate(const std::string& path) {
    const Entry* e = find_entry(path);
    if (!e) return;
    if (e->folder) navigate(e->path);
    else choose(e->path);
}

void FileBrowser::open_selected() {
    if (!selectedPath.empty()) activate(selectedPath);
}

void FileBrowser::click_entry(const std::string& path) {
    const double now = glfwGetTime();
    if (path == lastClickPath && lastClickTime >= 0.0 && now - lastClickTime <= DOUBLE_CLICK_SECONDS) {
        lastClickTime = -1.0;
        activate(path);   // may rebuild the rows; HUD defers deleting the clicked button
        return;
    }
    lastClickPath = path;
    lastClickTime = now;
    select(path);
}

const FileBrowser::Entry* FileBrowser::find_entry(const std::string& path) const {
    for (const Entry& e : entries)
        if (e.path == path) return &e;
    return nullptr;
}

void FileBrowser::rebuild_crumbs() {
    crumbs = new Panel(0.0f, 0.0f);
    crumbs->drawBackground = false;
    crumbs->padX = 0.0f;
    crumbs->padY = 0.0f;
    crumbs->gapX = 2.0f;
    std::vector<fs::path> chain;
    for (fs::path p(currentPath); !p.empty(); p = p.parent_path()) {
        chain.push_back(p);
        if (p.parent_path() == p) break;
    }
    std::reverse(chain.begin(), chain.end());
    int col = 0;
    for (const fs::path& p : chain) {
        std::string name = p.filename().string();
        if (name.empty()) name = p.root_path().string();   // "/" or "C:\"
        if (name.empty()) continue;
        auto* b = new Button(measure_text(name, ROW_TEXT) + HUD_PAD_X * 2.0f, 32.0f, name);
        b->textSize = ROW_TEXT;
        b->color = (p.string() == currentPath) ? HUD_SECTION : HUD_DROPFIELD;
        const std::string target = p.string();
        b->on_press = [this, target] { navigate(target); };
        crumbs->add(b, col++, 0);
    }
    crumbs->layout();   // nested panels are not laid out by their parent's grid
    crumbs->prefW = crumbs->w;
    crumbs->prefH = crumbs->h;
    content->add(crumbs, 0, 0);
}

void FileBrowser::refresh() {
    clear_content();
    entries = read_folder(currentPath);
    rebuild_crumbs();
    int row = 1;
    float widest = 300.0f;
    for (const Entry& e : entries) widest = std::max(widest, measure_text(e.name + "/", ROW_TEXT) + HUD_PAD_X * 2.0f + 8.0f);
    for (Entry& e : entries) {
        auto* b = new Button(widest, ROW_H, e.folder ? e.name + "/" : e.name);
        b->autoFit = false;
        b->align = Button::TextAlign::Left;
        b->textSize = ROW_TEXT;
        const std::string path = e.path;
        b->on_press = [this, path] { click_entry(path); };
        content->add(b, 0, row++);
        e.button = b;
    }
    if (entries.empty()) {
        auto* none = new Label(300.0f, ROW_H, allowedExtensions.empty() ? "(empty folder)" : "(no matching files)");
        none->textSize = ROW_TEXT;
        none->color = vmath::vec4(0.0f, 0.0f, 0.0f, 0.0f);
        none->textColor = ALT_TEXT_COLOR;
        content->add(none, 0, row);
    }
    update_buttons();
    layout();
}

void FileBrowser::update_buttons() {
    for (Entry& e : entries) {
        if (!e.button) continue;
        e.button->color = e.path == selectedPath ? HUD_ACCENT : (e.folder ? FOLDER_COLOR : HUD_FIELD);
    }
    if (openButton) openButton->set_enabled(!selectedPath.empty());
    if (upButton) {
        const fs::path p(currentPath);
        upButton->set_enabled(p.has_parent_path() && p.parent_path() != p);
    }
}
