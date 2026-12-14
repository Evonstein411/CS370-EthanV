#ifndef CS370_FA26_FILEBROWSER_H
#define CS370_FA26_FILEBROWSER_H

#include "dockpanel.h"
#include "button.h"
#include "label.h"
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// File picker with the shared DockPanel chrome: move by the header, resize from edges and
// corners, X (or Escape) closes. Drawn as an overlay so it stays above the editor panels.
//   header: Open and the active filter
//   body:   a path bar (breadcrumb on its own background; each folder navigates), a gap, then
//           ".." (the parent, hidden at the root), folders, then files that pass the extension
//           filter, sorted by name; dot files are hidden.
// Paths are kept absolute and normalized. The root is rootPath when set (e.g. the assets folder
// for asset browsing), otherwise the file system root (imports); navigation never leaves it.
// Click selects, double-click opens a folder or picks a file, Open does the same for the
// selection. Picking calls onFileSelected(path) and closes the browser. The last folder is
// remembered, so reopening continues where the user was.
struct FileBrowser : DockPanel {
    enum class StartLocation { HOME, CWD };
    StartLocation startLocation = StartLocation::HOME;

    std::string currentPath;                 // folder being shown
    std::string selectedPath;                // highlighted entry, "" for none
    std::vector<std::string> allowedExtensions;   // lowercase with dot; empty = any file
    std::string rootPath;                    // highest folder reachable; "" = file system root
    std::function<void(const std::string& path)> onFileSelected;

    Button* openButton = nullptr;
    Label* filterLabel = nullptr;
    Panel* crumbs = nullptr;                 // breadcrumb row (body row 0)

    struct Entry {
        std::string path;
        std::string name;
        bool folder = false;
        bool parentLink = false;             // the ".." row
        Button* button = nullptr;
    };
    std::vector<Entry> entries;              // rows shown, in order

    static constexpr double DOUBLE_CLICK_SECONDS = 0.35;
    static constexpr float ROW_H = 36.0f;
    static constexpr float ROW_TEXT = 24.0f;
    static constexpr float PATH_GAP = 8.0f;                         // space between path bar and list
    static inline const vmath::vec4 PATH_BAR_COLOR{0.16f, 0.13f, 0.10f, 0.95f};

    FileBrowser();

    void set_start_location(StartLocation loc) { startLocation = loc; }
    std::string get_default_path() const;
    void set_filter(const std::vector<std::string>& extensions);
    bool passes_filter(const fs::path& p) const;

    void open_browser(const std::string& startPath = "");   // "" = last folder, else the default
    void close_browser();
    bool is_browser_open() const { return !hidden; }

    void navigate(const std::string& folder);   // show folder (ignored if not a folder or outside the root)
    void go_up();                                // parent folder; does nothing at the root
    bool at_root() const;
    std::string root() const;                    // normalized rootPath, or the file system root
    static std::string normalize(const std::string& path);   // absolute, normalized, no trailing slash
    bool inside_root(const std::string& path) const;
    void select(const std::string& path);
    void activate(const std::string& path);      // folder: open it; file: pick it
    void open_selected();                        // the Open button
    void click_entry(const std::string& path);   // select, or activate on a double-click
    void refresh();                              // re-read the folder

    const Entry* find_entry(const std::string& path) const;
    // The folder's entries as shown: folders, then filtered files, each sorted case-insensitively.
    std::vector<Entry> read_folder(const std::string& folder) const;

private:
    std::string lastClickPath;
    double lastClickTime = -1.0;

    void rebuild_crumbs();
    void update_buttons();
    void choose(const std::string& path);
};

#endif // CS370_FA26_FILEBROWSER_H
