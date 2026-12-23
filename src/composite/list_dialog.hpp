#pragma once

#include "../button.hpp"
#include "../gui_manager.hpp"
#include "../label.hpp"
#include "../list_view.hpp"
#include "../panel.hpp"
#include "modal_dialog.hpp"

#include "std.hpp"

/**
 * @file list_dialog.hpp
 * @brief ListDialog / ChoiceDialog - modal single-choice list dialog.
 *
 * A thin composite over ModalDialog + ListView + OK/Cancel buttons.
 * Items carry an opaque id, display text, enabled flag and an optional
 * `current` flag that preselects a row when setItems() is called.
 *
 * Result convention (inherited ModalDialog::getResult()):
 *   - confirmed selection: zero-based item index (>= 0)
 *   - cancelled by Esc/Cancel: -1
 *
 * Disabled rows are skipped by ListView keyboard navigation and can never be
 * selected or confirmed. Confirming without a selectable row is a no-op
 * (the dialog stays open, result is unchanged).
 *
 * Focus starts on the ListView; Tab cycles through the dialog's focusable
 * controls (ListView, OK, Cancel). Choices are theme-driven through
 * ComponentType::ListDialog (dialog surface), ListView, Label and Button
 * styles - no hardcoded colours.
 *
 * `ChoiceDialog` is an alias for `ListDialog`.
 */

struct ListDialogItem {
    std::string id;
    std::string text;
    bool enabled = true;
    bool current = false;
};

class ListDialog : public ModalDialog {
public:
    using Item = ListDialogItem;
    using SelectCallback =
        std::function<void(ListDialog*, const std::string& id, size_t index)>;
    using CancelCallback = std::function<void(ListDialog*)>;
    using SelectionChangeCallback =
        std::function<void(ListDialog*, const std::string& id, size_t index)>;

    static constexpr int kDefaultWidth = 460;
    static constexpr int kDefaultHeight = 340;

    /// Creates a centered dialog, adds it to the manager, returns raw pointer.
    static ListDialog* create(GUIManager& manager,
                              std::string_view title = "",
                              std::string_view prompt = "",
                              std::vector<ListDialogItem> items = {},
                              int width = kDefaultWidth,
                              int height = kDefaultHeight);

    ListDialog(GUIManager& manager, int x, int y,
               int width = kDefaultWidth, int height = kDefaultHeight,
               std::string_view title = "", std::string_view prompt = "");
    ~ListDialog() override = default;

    void setTitle(std::string_view title);
    [[nodiscard]] const std::string& getTitle() const { return m_title; }
    void setPrompt(std::string_view prompt);
    [[nodiscard]] const std::string& getPrompt() const { return m_prompt; }

    void setItems(std::vector<ListDialogItem> items);
    void addItem(ListDialogItem item);
    void clearItems();
    // Built on demand from the ListView rows (id/enabled/text) with current
    // derived from the selected row.
    [[nodiscard]] std::vector<ListDialogItem> getItems() const;

    /// Selects the first enabled item with this id. Returns false when the id
    /// is unknown or the matching item is disabled.
    bool setSelectedId(std::string_view id);
    [[nodiscard]] std::optional<size_t> getSelectedIndex() const;
    [[nodiscard]] std::optional<std::string> getSelectedId() const;

    /// Confirms the current enabled selection (fires onSelect, stores the
    /// item index as result, closes). Returns false and leaves the dialog
    /// open when there is no selectable selection.
    bool confirmSelection();

    void setOnSelect(SelectCallback callback);
    void setOnCancel(CancelCallback callback);
    void setOnSelectionChange(SelectionChangeCallback callback);

    void setButtonLabels(std::string_view okLabel, std::string_view cancelLabel);

    [[nodiscard]] ListView* getListView() const { return m_listView; }
    [[nodiscard]] Button* getOkButton() const { return m_okBtn; }
    [[nodiscard]] Button* getCancelButton() const { return m_cancelBtn; }

    [[nodiscard]] ComponentType getComponentTypeId() const override;

protected:
    void onConfirm() override;
    void onCancel() override;
    void layoutChildren() override;
    void draw(SDL_Renderer* renderer) override;

private:
    void activateRow(size_t row);

    std::string m_title;
    std::string m_prompt;
    Label* m_titleLabel = nullptr;
    Label* m_promptLabel = nullptr;
    ListView* m_listView = nullptr;
    Button* m_okBtn = nullptr;
    Button* m_cancelBtn = nullptr;
    SelectCallback m_onSelect;
    CancelCallback m_onCancel;
    SelectionChangeCallback m_onSelectionChange;
    bool m_confirming = false;
    std::optional<SDL_Color> m_appliedTitleColor;
};

using ChoiceDialog = ListDialog;
