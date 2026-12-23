#include "list_dialog.hpp"

#include "../gui_manager.hpp"
#include "../layout.hpp"
#include "../sdl_rect_helpers.hpp"

#include "std.hpp"

namespace {

void listDialogDisableDescendantFocus(GUIElement* root) {
    if (!root) {
        return;
    }
    for (const auto& child : root->getChildren()) {
        child->setCanGetKeyboardFocus(false);
        listDialogDisableDescendantFocus(child.get());
    }
}

} // namespace

ListDialog* ListDialog::create(GUIManager& manager,
                               std::string_view title,
                               std::string_view prompt,
                               std::vector<ListDialogItem> items,
                               int width,
                               int height) {
    int screenW = 0, screenH = 0;
    manager.getWindowSize(screenW, screenH);
    auto [x, y] = CenterRect(screenW, screenH, width, height);

    auto dialog = std::make_unique<ListDialog>(manager, x, y, width, height, title, prompt);
    ListDialog* raw = dialog.get();
    raw->setItems(std::move(items));
    manager.addElement(std::move(dialog));
    return raw;
}

ListDialog::ListDialog(GUIManager& manager, int x, int y, int width, int height,
                       std::string_view title, std::string_view prompt)
    : ModalDialog(manager, x, y, width, height)
    , m_title(title)
    , m_prompt(prompt) {
    setClipChildren(true);
    setDraggable(true);

    auto titleLabel = std::make_unique<Label>(manager, 0, 0, m_title);
    titleLabel->setID("list_dialog_title");
    titleLabel->setVisible(!m_title.empty());
    m_titleLabel = titleLabel.get();
    addChild(std::move(titleLabel));

    auto promptLabel = std::make_unique<Label>(manager, 0, 0, m_prompt);
    promptLabel->setID("list_dialog_prompt");
    promptLabel->setVisible(!m_prompt.empty());
    m_promptLabel = promptLabel.get();
    addChild(std::move(promptLabel));

    auto listView = std::make_unique<ListView>(
        manager, 0, 0,
        std::max(20, width - 24),
        std::max(20, height - 120));
    listView->setID("list_dialog_list");
    listView->setCanGetKeyboardFocus(true);
    m_listView = listView.get();
    addChild(std::move(listView));
    // Scrollbar buttons are ListView internals, not Tab stops of the dialog.
    listDialogDisableDescendantFocus(m_listView);

    auto okBtn = std::make_unique<Button>(manager, 0, 0, 84, 30, "OK");
    okBtn->setID("list_dialog_ok");
    okBtn->setDialogButtonRole(DialogButtonRole::Default);
    m_okBtn = okBtn.get();
    addChild(std::move(okBtn));

    auto cancelBtn = std::make_unique<Button>(manager, 0, 0, 84, 30, "Cancel");
    cancelBtn->setID("list_dialog_cancel");
    cancelBtn->setDialogButtonRole(DialogButtonRole::Cancel);
    m_cancelBtn = cancelBtn.get();
    addChild(std::move(cancelBtn));

    m_okBtn->setOnClickCallback([this](GUIElement*) {
        confirmSelection();
    });
    m_cancelBtn->setOnClickCallback([this](GUIElement*) {
        onCancel();
    });

    m_listView->setOnSelectionChangeWithId(
        [this](StringGrid*, SelectionRange range, const std::string& id) {
            if (!m_onSelectionChange || !m_listView) {
                return;
            }
            const size_t row = range.start.row;
            if (row >= m_listView->getItemCount() || !m_listView->isRowEnabled(row)) {
                return;
            }
            m_onSelectionChange(this, id, row);
        });
    m_listView->setOnRowActivateWithId(
        [this](ListView*, size_t row, const std::string&) {
            activateRow(row);
        });

    layoutChildren();
}

void ListDialog::setTitle(std::string_view title) {
    if (std::string_view(m_title) == title) {
        return;
    }
    m_title = std::string(title);
    if (m_titleLabel) {
        m_titleLabel->setText(m_title);
        m_titleLabel->setVisible(!m_title.empty());
    }
    layoutChildren();
    markDirty();
}

void ListDialog::setPrompt(std::string_view prompt) {
    if (std::string_view(m_prompt) == prompt) {
        return;
    }
    m_prompt = std::string(prompt);
    if (m_promptLabel) {
        m_promptLabel->setText(m_prompt);
        m_promptLabel->setVisible(!m_prompt.empty());
    }
    layoutChildren();
    markDirty();
}

void ListDialog::setItems(std::vector<ListDialogItem> items) {
    if (!m_listView) {
        return;
    }

    std::vector<ListView::Item> viewItems;
    viewItems.reserve(items.size());
    size_t target = items.size();
    for (size_t i = 0; i < items.size(); ++i) {
        const ListDialogItem& item = items[i];
        RowMetadata meta;
        meta.id = item.id;
        meta.enabled = item.enabled;
        viewItems.push_back(makeListViewItem(item.text, std::move(meta)));
        if (target == items.size() && item.enabled && item.current) {
            target = i;
        }
    }
    if (target == items.size()) {
        for (size_t i = 0; i < items.size(); ++i) {
            if (items[i].enabled) {
                target = i;
                break;
            }
        }
    }
    m_listView->setItems(std::move(viewItems));
    if (target < items.size()) {
        m_listView->setSelectedRow(target);
    }
    markDirty();
}

void ListDialog::addItem(ListDialogItem item) {
    if (!m_listView) {
        return;
    }
    const size_t newIndex = m_listView->getItemCount();
    RowMetadata meta;
    meta.id = item.id;
    meta.enabled = item.enabled;
    const bool selectNewCurrent = item.enabled && item.current;
    m_listView->addItem(makeListViewItem(std::move(item.text), std::move(meta)));

    if (selectNewCurrent) {
        m_listView->setSelectedRow(newIndex);
    } else if (!m_listView->getSelectedRow()) {
        const size_t count = m_listView->getItemCount();
        for (size_t i = 0; i < count; ++i) {
            if (m_listView->isRowEnabled(i)) {
                m_listView->setSelectedRow(i);
                break;
            }
        }
    }
    markDirty();
}

void ListDialog::clearItems() {
    if (m_listView) {
        m_listView->clearItems();
    }
    markDirty();
}

std::vector<ListDialogItem> ListDialog::getItems() const {
    std::vector<ListDialogItem> items;
    if (!m_listView) {
        return items;
    }
    const size_t count = m_listView->getItemCount();
    const std::optional<size_t> selected = m_listView->getSelectedRow();
    items.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        ListDialogItem item;
        item.id = std::string(m_listView->getRowId(i));
        item.text = std::string(m_listView->getItem(i));
        item.enabled = m_listView->isRowEnabled(i);
        item.current = selected && *selected == i;
        items.push_back(std::move(item));
    }
    return items;
}

bool ListDialog::setSelectedId(std::string_view id) {
    if (!m_listView) {
        return false;
    }
    const size_t count = m_listView->getItemCount();
    for (size_t i = 0; i < count; ++i) {
        if (std::string_view(m_listView->getRowId(i)) != id) {
            continue;
        }
        if (!m_listView->isRowEnabled(i)) {
            return false;
        }
        if (m_listView->getSelectedRow() != i) {
            m_listView->setSelectedRow(i);
        }
        return m_listView->getSelectedRow() == i;
    }
    return false;
}

std::optional<size_t> ListDialog::getSelectedIndex() const {
    if (!m_listView) {
        return std::nullopt;
    }
    const auto row = m_listView->getSelectedRow();
    if (!row || *row >= m_listView->getItemCount()) {
        return std::nullopt;
    }
    if (!m_listView->isRowEnabled(*row)) {
        return std::nullopt;
    }
    return row;
}

std::optional<std::string> ListDialog::getSelectedId() const {
    const auto index = getSelectedIndex();
    if (!index || !m_listView) {
        return std::nullopt;
    }
    return std::string(m_listView->getRowId(*index));
}

bool ListDialog::confirmSelection() {
    if (!m_isOpen || m_confirming) {
        return false;
    }
    const auto index = getSelectedIndex();
    if (!index || !m_listView) {
        return false;
    }

    m_confirming = true;
    const size_t selected = *index;
    const std::string id(m_listView->getRowId(selected));
    m_result = static_cast<int>(selected);
    if (m_onSelect) {
        m_onSelect(this, id, selected);
    }
    close();
    m_confirming = false;
    return true;
}

void ListDialog::setOnSelect(SelectCallback callback) {
    m_onSelect = std::move(callback);
}

void ListDialog::setOnCancel(CancelCallback callback) {
    m_onCancel = std::move(callback);
}

void ListDialog::setOnSelectionChange(SelectionChangeCallback callback) {
    m_onSelectionChange = std::move(callback);
}

void ListDialog::setButtonLabels(std::string_view okLabel, std::string_view cancelLabel) {
    if (m_okBtn) {
        m_okBtn->setText(okLabel);
        const int width = std::max(84, static_cast<int>(okLabel.size()) * 9 + 24);
        m_okBtn->setSize(width, m_okBtn->getHeight());
    }
    if (m_cancelBtn) {
        m_cancelBtn->setText(cancelLabel);
        const int width = std::max(84, static_cast<int>(cancelLabel.size()) * 9 + 24);
        m_cancelBtn->setSize(width, m_cancelBtn->getHeight());
    }
    layoutChildren();
}

void ListDialog::activateRow(size_t row) {
    if (!m_isOpen || !m_listView || row >= m_listView->getItemCount() ||
        !m_listView->isRowEnabled(row)) {
        return;
    }
    if (m_listView->getSelectedRow() != row) {
        m_listView->setSelectedRow(row);
    }
    confirmSelection();
}

void ListDialog::onConfirm() {
    confirmSelection();
}

void ListDialog::onCancel() {
    if (!m_isOpen) {
        return;
    }
    m_result = -1;
    if (m_onCancel) {
        m_onCancel(this);
    }
    close();
}

void ListDialog::layoutChildren() {
    constexpr int kPad = 12;
    constexpr int kGap = 8;
    constexpr int kTitleGap = 6;
    constexpr int kButtonHeight = 30;

    const int contentWidth = std::max(0, m_width - 2 * kPad);
    int y = kPad;

    if (m_titleLabel) {
        if (!m_title.empty()) {
            m_titleLabel->setVisible(true);
            m_titleLabel->setWrapWidth(contentWidth);
            m_titleLabel->setPosition(kPad, y);
            y += m_titleLabel->getHeight() + kTitleGap;
        } else {
            m_titleLabel->setVisible(false);
        }
    }

    if (m_promptLabel) {
        if (!m_prompt.empty()) {
            m_promptLabel->setVisible(true);
            m_promptLabel->setWrapWidth(contentWidth);
            m_promptLabel->setPosition(kPad, y);
            y += m_promptLabel->getHeight() + kGap;
        } else {
            m_promptLabel->setVisible(false);
        }
    }

    const int buttonY = m_height - kPad - kButtonHeight;

    if (m_listView) {
        const int listHeight = std::max(0, buttonY - kGap - y);
        m_listView->setPosition(kPad, y);
        m_listView->setSize(contentWidth, listHeight);
        m_listView->setColumnWidth(0, std::max(20, contentWidth - 16));
    }

    if (m_okBtn && m_cancelBtn) {
        const StackLayout strip(StackLayout::Direction::Horizontal, 10,
                                0, 0, kPad, 0, StackLayout::Align::End);
        strip.arrangeStrip(std::vector<GUIElement*>{m_okBtn, m_cancelBtn}, m_width, buttonY);
    }
}

void ListDialog::draw(SDL_Renderer* renderer) {
    Panel::draw(renderer);
    const Style& style = getComposedStyleRef(m_state);
    // Use the dialog surface fillColor for the title strip when a title is
    // shown (theme-driven header), and sync the title label textColor.
    if (style.fillColor && m_titleLabel && !m_title.empty()) {
        const int barHeight = m_titleLabel->getY() + m_titleLabel->getHeight() + 6;
        if (barHeight > 0) {
            SetDrawColor(renderer, *style.fillColor);
            RenderFillRect(renderer, SDL_Rect{0, 0, m_width, barHeight});
        }
    }
    if (m_titleLabel) {
        syncLabelTextColor(*m_titleLabel, style, m_appliedTitleColor);
    }
}

ComponentType ListDialog::getComponentTypeId() const {
    return ComponentType::ListDialog;
}
