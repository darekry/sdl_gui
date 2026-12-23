#include "form_dialog.hpp"

#include "../button.hpp"
#include "../constants.hpp"
#include "../gui_manager.hpp"
#include "../label.hpp"
#include "../layout.hpp"
#include "../sdl_rect_helpers.hpp"
#include "../text_input.hpp"

#include "std.hpp"

namespace {

Uint8 formScaleChannel(Uint8 value, int numerator, int denominator) {
    return static_cast<Uint8>((static_cast<int>(value) * numerator) / denominator);
}

SDL_Color formShadeColor(SDL_Color color, int numerator, int denominator) {
    return SDL_Color{formScaleChannel(color.r, numerator, denominator),
                     formScaleChannel(color.g, numerator, denominator),
                     formScaleChannel(color.b, numerator, denominator), color.a};
}

SDL_Color formDialogTitleFill(const Style& style) {
    if (style.fillColor) return *style.fillColor;
    if (style.backgroundColor) return formShadeColor(*style.backgroundColor, 3, 4);
    if (style.borderColor) return *style.borderColor;
    return constants::kTitleBarColor;
}

SDL_Color formDialogTitleLine(const Style& style, SDL_Color fill) {
    if (style.borderColor) return *style.borderColor;
    return formShadeColor(fill, 2, 3);
}

void drawFormDialogTitleBar(SDL_Renderer* renderer, int x, int y, int w, int h,
                            const Style& style) {
    if (w <= 0 || h <= 0) return;
    const SDL_Color fill = formDialogTitleFill(style);
    SetDrawColor(renderer, fill);
    RenderFillRect(renderer, SDL_Rect{x, y, w, h});
    const SDL_Color line = formDialogTitleLine(style, fill);
    SetDrawColor(renderer, line);
    RenderLine(renderer, x, y + h, x + w, y + h);
}

} // namespace

FormDialog::FormDialog(GUIManager& manager, int x, int y, int width, int height,
                       std::string_view title)
    : ModalDialog(manager, x, y, width, height), m_title(title) {
    m_titleBarHeight = m_title.empty() ? 0 : 30;
}

void FormDialog::setTitle(std::string_view title) {
    m_title = title;
    m_titleBarHeight = m_title.empty() ? 0 : 30;
    markDirty();
}

GUIElement* FormDialog::addWidget(int id, std::unique_ptr<GUIElement> child) {
    if (!child) {
        return nullptr;
    }
    GUIElement* raw = child.get();
    if (raw->getParent() != nullptr) {
        return nullptr;
    }

    // The element may still be a manager-owned top-level: detach it first so
    // ownership moves into this dialog without double ownership.
    if (auto detached = m_manager.detachElement(raw)) {
        child = std::move(detached);
    }

    raw->setControlId(id);
    addChild(std::move(child));
    m_items.push_back(Item{id, raw});
    return raw;
}

void FormDialog::placeNewWidget(GUIElement* child, int x, int y, int w, int h) {
    if (!child) return;
    child->setPosition(x, y);
    if (w > 0 || h > 0) {
        child->setSize(w > 0 ? w : child->getWidth(),
                       h > 0 ? h : child->getHeight());
    }
}

Label* FormDialog::addStatic(int id, std::string_view text,
                             int x, int y, int w, int h) {
    auto label = std::make_unique<Label>(m_manager, x, y, text, -1);
    Label* raw = label.get();
    if (!addWidget(id, std::move(label))) {
        return nullptr;
    }
    placeNewWidget(raw, x, y, w, h);
    return raw;
}

Button* FormDialog::addButton(int id, std::string_view text,
                              int x, int y, int w, int h) {
    auto button = std::make_unique<Button>(m_manager, x, y, w, h, text);
    Button* raw = button.get();
    if (!addWidget(id, std::move(button))) {
        return nullptr;
    }
    raw->setOnClickCallback([this, id](GUIElement*) { on_command(id); });
    if (id == m_defaultButtonId) {
        raw->setDialogButtonRole(DialogButtonRole::Default);
    } else if (id == m_cancelButtonId) {
        raw->setDialogButtonRole(DialogButtonRole::Cancel);
    }
    placeNewWidget(raw, x, y, w, h);
    return raw;
}

void FormDialog::setDefaultButton(int id) {
    if (m_defaultButtonId != id && m_defaultButtonId != -1) {
        if (auto* old = dynamic_cast<Button*>(findItem(m_defaultButtonId))) {
            if (old->getDialogButtonRole() == DialogButtonRole::Default) {
                old->setDialogButtonRole(DialogButtonRole::None);
            }
        }
    }
    m_defaultButtonId = id;
    if (auto* button = dynamic_cast<Button*>(findItem(id))) {
        button->setDialogButtonRole(DialogButtonRole::Default);
    }
}

void FormDialog::setCancelButton(int id) {
    if (m_cancelButtonId != id && m_cancelButtonId != -1) {
        if (auto* old = dynamic_cast<Button*>(findItem(m_cancelButtonId))) {
            if (old->getDialogButtonRole() == DialogButtonRole::Cancel) {
                old->setDialogButtonRole(DialogButtonRole::None);
            }
        }
    }
    m_cancelButtonId = id;
    if (auto* button = dynamic_cast<Button*>(findItem(id))) {
        button->setDialogButtonRole(DialogButtonRole::Cancel);
    }
}

TextInput* FormDialog::addEdit(int id, std::string_view text,
                               int x, int y, int w, int h) {
    auto edit = std::make_unique<TextInput>(m_manager, x, y, w, h);
    TextInput* raw = edit.get();
    if (!addWidget(id, std::move(edit))) {
        return nullptr;
    }
    raw->setText(text);
    placeNewWidget(raw, x, y, w, h);
    return raw;
}

CustomControl* FormDialog::addCustom(int id, int x, int y, int w, int h) {
    auto control = std::make_unique<CustomControl>(m_manager, x, y, w, h);
    CustomControl* raw = control.get();
    if (!addWidget(id, std::move(control))) {
        return nullptr;
    }
    placeNewWidget(raw, x, y, w, h);
    return raw;
}

FormDialog::Item* FormDialog::findItemData(int id) {
    for (Item& item : m_items) {
        if (item.id == id) return &item;
    }
    return nullptr;
}

const FormDialog::Item* FormDialog::findItemData(int id) const {
    for (const Item& item : m_items) {
        if (item.id == id) return &item;
    }
    return nullptr;
}

GUIElement* FormDialog::findItem(int id) const {
    const Item* item = findItemData(id);
    return item ? item->child : nullptr;
}

SDL_Rect FormDialog::getItemRect(int id) const {
    const Item* item = findItemData(id);
    if (!item || !item->child) {
        return SDL_Rect{0, 0, 0, 0};
    }
    return SDL_Rect{item->child->getX(), item->child->getY(),
                    item->child->getWidth(), item->child->getHeight()};
}

bool FormDialog::setItemVisible(int id, bool visible) {
    GUIElement* child = findItem(id);
    if (!child) return false;
    child->setVisible(visible);
    return true;
}

bool FormDialog::setItemEnabled(int id, bool enabled) {
    GUIElement* child = findItem(id);
    if (!child) return false;
    child->setEnabled(enabled);
    return true;
}

bool FormDialog::setItemText(int id, std::string_view text) {
    Item* item = findItemData(id);
    if (!item || !item->child) return false;

    GUIElement* child = item->child;
    const SDL_Rect rect = getItemRect(id);

    bool handled = false;
    if (auto* label = dynamic_cast<Label*>(child)) {
        label->setText(text);
        handled = true;
    } else if (auto* button = dynamic_cast<Button*>(child)) {
        button->setText(text);
        handled = true;
    } else if (auto* editable = dynamic_cast<TextEditable*>(child)) {
        editable->setText(text);
        handled = true;
    }
    if (!handled) {
        return false;
    }

    // Label::setText re-runs the auto-size pass; keep the form-assigned rect.
    child->setPosition(rect.x, rect.y);
    child->setSize(rect.w, rect.h);
    return true;
}

bool FormDialog::setItemRect(int id, int x, int y, int w, int h) {
    GUIElement* child = findItem(id);
    if (!child) return false;
    child->setPosition(x, y);
    child->setSize(w, h);
    return true;
}

void FormDialog::end(int result) {
    closeWithResult(result);
}

void FormDialog::setOnCommand(std::function<void(int)> callback) {
    m_onCommand = std::move(callback);
}

void FormDialog::on_command(int id) {
    if (m_onCommand) {
        m_onCommand(id);
    }
}

std::vector<int> FormDialog::addButtonRow(int firstId,
                                          const std::vector<std::string>& labels,
                                          int y, int buttonHeight,
                                          int buttonWidth, int spacing) {
    std::vector<int> ids;
    if (labels.empty()) return ids;
    const int height = std::max(1, buttonHeight);
    const int width = std::max(1, buttonWidth);
    const int startY = y >= 0 ? y : std::max(0, m_height - height - 10);
    int x = 10;
    ids.reserve(labels.size());
    for (size_t i = 0; i < labels.size(); ++i) {
        const int id = firstId + static_cast<int>(i);
        Button* button = addButton(id, labels[i], x, startY, width, height);
        if (!button) continue;
        ids.push_back(id);
        x += width + spacing;
    }
    layoutButtonRow(ids, y, spacing, 10);
    return ids;
}

void FormDialog::layoutButtonRow(const std::vector<int>& ids, int y,
                                 int spacing, int sideMargin) {
    std::vector<int> stored;
    stored.reserve(ids.size());
    for (int id : ids) {
        if (findItem(id)) stored.push_back(id);
    }
    if (stored.empty()) return;

    ButtonRow row;
    row.ids = stored;
    row.y = y;
    row.spacing = std::max(0, spacing);
    row.sideMargin = std::max(0, sideMargin);
    m_buttonRows.push_back(row);
    arrangeButtonRow(m_buttonRows.back());
    markDirty();
}

void FormDialog::arrangeButtonRow(const ButtonRow& row) {
    std::vector<GUIElement*> items;
    items.reserve(row.ids.size());
    int maxHeight = 0;
    for (int id : row.ids) {
        GUIElement* child = findItem(id);
        if (!child || !child->isVisible()) continue;
        items.push_back(child);
        maxHeight = std::max(maxHeight, child->getHeight());
    }
    if (items.empty()) return;

    const int rowY = row.y >= 0 ? row.y : std::max(0, m_height - maxHeight - 10);
    const StackLayout strip(StackLayout::Direction::Horizontal, row.spacing,
                            row.sideMargin, 0, row.sideMargin, 0,
                            StackLayout::Align::Center);
    strip.arrangeStrip(items, m_width, rowY);
}

void FormDialog::layoutChildren() {
    // Default anchor behavior for explicitly placed children (anchor-less
    // items keep their rects), then opt-in managed button rows.
    Panel::layoutChildren();
    for (const ButtonRow& row : m_buttonRows) {
        arrangeButtonRow(row);
    }
}

ComponentType FormDialog::getComponentTypeId() const {
    return ComponentType::FormDialog;
}

void FormDialog::draw(SDL_Renderer* renderer) {
    drawBackgroundAndBorder(renderer);
    if (m_titleBarHeight > 0) {
        const Style& normal = getComposedStyleRef(ElementState::Normal);
        drawFormDialogTitleBar(renderer, 0, 0, m_width, m_titleBarHeight, normal);
        drawResolvedBorder(renderer, SDL_Rect{0, 0, m_width, m_height}, normal, supportsBevel());

        const SDL_Color textColor = normal.textColor.value_or(constants::kDefaultTextColor);
        const int fontSize = normal.fontSize.value_or(
            m_manager.getTheme().getDefaultStyle().fontSize.value_or(16));
        const std::string fontPath = normal.fontName.value_or(constants::kDefaultFontPath);
        auto font = m_manager.getFontManager().loadFont(fontPath, fontSize);
        if (font && !m_title.empty()) {
            auto texture = m_manager.getTextureManager().createTextureFromText(m_title, font, textColor);
            if (texture) {
                SDL_Rect dst{8, (m_titleBarHeight - TextureHeight(texture.get())) / 2,
                             TextureWidth(texture.get()), TextureHeight(texture.get())};
                RenderTexture(renderer, texture.get(), dst);
            }
        }
    }
}
