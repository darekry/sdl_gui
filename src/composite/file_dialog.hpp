#pragma once

#include "../gui.hpp"
#include "../button.hpp"
#include "../label.hpp"
#include "../text_input.hpp"
#include "../string_grid.hpp"
#include "modal_dialog.hpp"

#include "std.hpp"

/**
 * @brief FileDialog - composite file picker dialog
 *
 * Layout:
 *   +---------------------------------------------+
 *   | Title bar: current path                      |
 *   +---------------------+-----------------------+
 *   | Directories         | Files                 |
 *   | [..]                | [file1.txt]           |
 *   | [subdir/]           | [file2.cpp]           |
 *   | [...]               | [...]                 |
 *   +---------------------+-----------------------+
 *   | Filename: [________________]                 |
 *   +---------------------------------------------+
 *   |                        [Open] [Cancel]       |
 *   +---------------------------------------------+
 *
 * Directories panel on the left, files panel on the right.
 * ".." entry at the top of directories list navigates to parent directory.
 */

class FileDialog : public ModalDialog {
public:
    enum class Mode { Open, Save };

    using Callback = std::function<void(const std::string& path)>;

    static FileDialog* createOpen(
        GUIManager& manager,
        std::string_view title,
        Callback callback,
        std::string_view startPath = {},
        std::string_view filter = "*.*"
    );

    static FileDialog* createSave(
        GUIManager& manager,
        std::string_view title,
        Callback callback,
        std::string_view startPath = {},
        std::string_view filter = "*.*"
    );

    FileDialog(
        GUIManager& manager, int x, int y, int width, int height,
        std::string_view title, Mode mode,
        Callback callback
    );

    void setCurrentPath(std::string_view path);
    [[nodiscard]] const std::string& getCurrentPath() const { return m_currentPath; }
    [[nodiscard]] const std::string& getSelectedFile() const { return m_selectedFile; }

    [[nodiscard]] ComponentType getComponentTypeId() const override;

protected:
    void draw(SDL_Renderer* renderer) override;
    // Enter → confirmSelection (base ModalDialog key path; a focused
    // TextInput consumes Enter itself, so this only fires when unset).
    void onConfirm() override;
    // Proporcjonalny layout od rozmiaru dialogu + StackLayout na pasek przycisków.
    void layoutChildren() override;

private:
    void refreshDirectories();
    void refreshFiles();
    void navigateTo(const std::string& path);
    void navigateUp();
    void onFileSelected(const std::string& filename);
    void confirmSelection();
    bool matchesFilter(const std::string& filename) const;

    // Widget pointers
    StringGrid* m_dirGrid = nullptr;
    StringGrid* m_fileGrid = nullptr;
    Label* m_pathLabel = nullptr;
    Label* m_titleLabel = nullptr;
    TextInput* m_filenameInput = nullptr;
    Button* m_openBtn = nullptr;
    Button* m_cancelBtn = nullptr;

    Mode m_mode;
    Callback m_callback;
    std::string m_currentPath;
    std::string m_selectedFile;
    std::string m_filter;
    std::string m_title;

    int m_titleBarHeight = 30;
    int m_bottomBarHeight = 80;
    std::optional<SDL_Color> m_appliedTitleColor;
};
