#include "dialog_box.hpp"
#include "../gui_manager.hpp"
#include "../layout.hpp"

#include "std.hpp"

namespace {

Uint8 scaleChannel(Uint8 value, int numerator, int denominator) {
    return static_cast<Uint8>((static_cast<int>(value) * numerator) / denominator);
}

SDL_Color shadeColor(SDL_Color color, int numerator, int denominator) {
    return SDL_Color{scaleChannel(color.r, numerator, denominator),
                     scaleChannel(color.g, numerator, denominator),
                     scaleChannel(color.b, numerator, denominator), color.a};
}

SDL_Color dialogBoxTitleFill(const Style& style) {
    if (style.fillColor) return *style.fillColor;
    if (style.backgroundColor) return shadeColor(*style.backgroundColor, 3, 4);
    if (style.borderColor) return *style.borderColor;
    return constants::kTitleBarColor;
}

SDL_Color dialogBoxTitleLine(const Style& style, SDL_Color fill) {
    if (style.borderColor) return *style.borderColor;
    return shadeColor(fill, 2, 3);
}

void drawDialogBoxTitleBar(SDL_Renderer* renderer, int x, int y, int w, int h,
                           const Style& style) {
    if (w <= 0 || h <= 0) return;
    const SDL_Color fill = dialogBoxTitleFill(style);
    SetDrawColor(renderer, fill);
    RenderFillRect(renderer, SDL_Rect{x, y, w, h});
    const SDL_Color line = dialogBoxTitleLine(style, fill);
    SetDrawColor(renderer, line);
    RenderLine(renderer, x, y + h, x + w, y + h);
}

} // namespace

// ============================================================================
// Static factory methods
// ============================================================================

std::unique_ptr<DialogBox> DialogBox::createConfirm(
    GUIManager& manager,
    std::string_view message,
    std::string_view yesLabel,
    std::string_view noLabel,
    std::function<void(bool confirmed)> callback,
    int width,
    int height
) {
    int screenW = 0, screenH = 0;
    manager.getWindowSize(screenW, screenH);
    auto [x, y] = CenterRect(screenW, screenH, width, height);

    auto dialog = std::unique_ptr<DialogBox>(new DialogBox(
        manager, x, y, width, height,
        message, 
        std::vector<std::string>{std::string(yesLabel), std::string(noLabel)},
        DialogType::Confirm,
        nullptr
    ));

    // Convert callback from bool to int index
    if (callback) {
        dialog->m_callback = [callback](int buttonIndex) {
            callback(buttonIndex == 0);  // 0 = Yes, 1 = No
        };
    }

    return dialog;
}

std::unique_ptr<DialogBox> DialogBox::createAlert(
    GUIManager& manager,
    std::string_view message,
    std::string_view okLabel,
    DialogCallback callback,
    int width,
    int height
) {
    int screenW = 0, screenH = 0;
    manager.getWindowSize(screenW, screenH);
    auto [x, y] = CenterRect(screenW, screenH, width, height);

    auto dialog = std::unique_ptr<DialogBox>(new DialogBox(
        manager, x, y, width, height,
        message,
        std::vector<std::string>{std::string(okLabel)},
        DialogType::Alert,
        callback
    ));

    return dialog;
}

std::unique_ptr<DialogBox> DialogBox::createCustom(
    GUIManager& manager,
    std::string_view message,
    const std::vector<std::string>& buttonLabels,
    DialogCallback callback,
    int width,
    int height
) {
    int screenW = 0, screenH = 0;
    manager.getWindowSize(screenW, screenH);
    auto [x, y] = CenterRect(screenW, screenH, width, height);

    return std::unique_ptr<DialogBox>(new DialogBox(
        manager, x, y, width, height,
        message, buttonLabels,
        DialogType::Custom,
        callback
    ));
}

std::unique_ptr<DialogBox> DialogBox::createWithTitle(
    GUIManager& manager,
    std::string_view title,
    std::string_view message,
    const std::vector<std::string>& buttonLabels,
    DialogCallback callback,
    int width,
    int height
) {
    int screenW = 0, screenH = 0;
    manager.getWindowSize(screenW, screenH);
    auto [x, y] = CenterRect(screenW, screenH, width, height);

    auto dialog = std::unique_ptr<DialogBox>(new DialogBox(
        manager, x, y, width, height,
        message, buttonLabels,
        DialogType::Custom,
        callback
    ));

    dialog->createTitleBar(title);
    return dialog;
}

// ============================================================================
// Constructor
// ============================================================================

DialogBox::DialogBox(
    GUIManager& manager, int x, int y, int width, int height,
    std::string_view message,
    const std::vector<std::string>& buttonLabels,
    DialogType type,
    DialogCallback callback
)
    : ModalDialog(manager, x, y, width, height)
    , m_type(type)
    , m_callback(callback)
    , m_message(message)
{
    setClipChildren(false);  // Don't clip children

    // Centered on screen - draggable
    setDraggable(true);

    // Create the message label (theme colors/fonts come from ComponentType::Label)
    auto messageLabel = std::make_unique<Label>(manager, m_paddingLeft, messageTop(), message);
    m_messageLabel = messageLabel.get();
    m_messageLabel->setAutoHeight(true);
    addChild(std::move(messageLabel));

    // Create the buttons (positions via layoutChildren() → StackLayout strip)
    std::vector<int> buttonWidths;
    buttonWidths.reserve(buttonLabels.size());

    // Calculate button widths
    for (const auto& label : buttonLabels) {
        int btnWidth = std::max(m_minButtonWidth,
                                static_cast<int>(label.length()) * 12 + 20);
        buttonWidths.push_back(btnWidth);
    }

    for (size_t i = 0; i < buttonLabels.size(); ++i) {
        // Buttons keep the application's Button theme styles.
        auto button = std::make_unique<Button>(
            manager, 0, 0, buttonWidths[i], m_buttonHeight, buttonLabels[i]
        );

        // Dialog roles: primary/OK is Default; Confirm marks No as Cancel,
        // Custom/WithTitle mark the last button Cancel when there are >= 2.
        if (i == 0) {
            button->setDialogButtonRole(DialogButtonRole::Default);
        }
        if (m_type == DialogType::Confirm) {
            if (i == 1) button->setDialogButtonRole(DialogButtonRole::Cancel);
        } else if (m_type != DialogType::Alert) {
            if (buttonLabels.size() >= 2 && i + 1 == buttonLabels.size()) {
                button->setDialogButtonRole(DialogButtonRole::Cancel);
            }
        }

        // Button callback
        int buttonIndex = static_cast<int>(i);
        button->setOnClickCallback([this, buttonIndex](GUIElement*) {
            m_lastClickedButton = buttonIndex;
            if (m_callback) {
                m_callback(buttonIndex);
            }
            close();
        });

        m_buttons.push_back(button.get());
        addChild(std::move(button));
    }

    layoutChildren();
}

// ============================================================================
// Method implementations
// ============================================================================

void DialogBox::createTitleBar(std::string_view title) {
    m_hasTitleBar = true;

    // Title label: theme text color/font come from Label/Theme (only the
    // title bar chrome is painted by DialogBox::draw from the dialog style).
    auto titleLabel = std::make_unique<Label>(m_manager, m_paddingLeft, 5, title);
    m_titleLabel = titleLabel.get();

    addChild(std::move(titleLabel));

    syncTitleLabelStyle();
    layoutChildren();
}

void DialogBox::syncTitleLabelStyle() {
    if (!m_titleLabel) return;
    const Style& dialogStyle = getComposedStyleRef(ElementState::Normal);
    if (dialogStyle.textColor.has_value()) {
        const Style& titleStyle = m_titleLabel->getComposedStyleRef(ElementState::Normal);
        if (!m_titleLabelHasLocalColor || !titleStyle.textColor.has_value() ||
            !(*titleStyle.textColor == *dialogStyle.textColor)) {
            m_titleLabel->setTextColor(ElementState::Normal, *dialogStyle.textColor);
            m_titleLabelHasLocalColor = true;
        }
    } else if (m_titleLabelHasLocalColor) {
        m_titleLabel->setStyle(ElementState::Normal, Style{});
        m_titleLabelHasLocalColor = false;
    }
}

int DialogBox::messageTop() const {
    if (m_hasTitleBar) {
        return m_titleBarHeight + m_paddingTop;
    }
    return m_paddingTop * 2;
}

LayoutSize DialogBox::computePreferredSize() const {
    LayoutSize natural = m_messageLabel ? m_messageLabel->getPreferredSize(-1)
                                        : LayoutSize{0, 0};
    int buttonStripWidth = 0;
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        if (i > 0) buttonStripWidth += m_buttonSpacing;
        buttonStripWidth += m_buttons[i]->getWidth();
    }
    int titleWidth = 0;
    if (m_titleLabel && m_hasTitleBar) {
        titleWidth = m_titleLabel->getPreferredSize(-1).width;
    }
    int contentWidth = std::max({natural.width, buttonStripWidth, titleWidth, 1});

    int viewportW = 0, viewportH = 0;
    m_manager.getWindowSize(viewportW, viewportH);
    if (viewportW > 0) {
        const int maxContentWidth = std::max(1, viewportW - 40 - m_paddingLeft - m_paddingRight);
        contentWidth = std::min(contentWidth, maxContentWidth);
    }

    const LayoutSize wrapped = m_messageLabel ? m_messageLabel->getPreferredSize(contentWidth)
                                              : LayoutSize{0, 0};
    const int width = contentWidth + m_paddingLeft + m_paddingRight;
    const int height = messageTop() + wrapped.height + m_contentGap + m_buttonHeight + m_paddingBottom;
    return LayoutSize{width, height};
}

void DialogBox::setMessage(std::string_view message) {
    m_message = message;
    if (m_messageLabel) {
        m_messageLabel->setText(message);
    }
    if (m_autoSized) {
        autoSize();
    } else {
        layoutChildren();
        markDirty();
    }
}

void DialogBox::setTitle(std::string_view title) {
    if (!m_hasTitleBar) {
        createTitleBar(title);
    } else {
        if (m_titleLabel) {
            m_titleLabel->setText(title);
        }
        syncTitleLabelStyle();
    }
    if (m_autoSized) {
        autoSize();
    } else {
        layoutChildren();
        markDirty();
    }
}

void DialogBox::autoSize() {
    const LayoutSize preferred = computePreferredSize();
    m_autoSized = true;
    setSize(preferred.width, preferred.height);
    layoutChildren();
    centerInViewport();
}

LayoutSize DialogBox::getPreferredSize() const {
    return computePreferredSize();
}

void DialogBox::setPaddings(int left, int top, int right, int bottom) {
    m_paddingLeft = std::max(0, left);
    m_paddingTop = std::max(0, top);
    m_paddingRight = std::max(0, right);
    m_paddingBottom = std::max(0, bottom);
    if (m_autoSized) {
        autoSize();
    } else {
        layoutChildren();
        markDirty();
    }
}

void DialogBox::setButtonHeight(int height) {
    const int clamped = std::max(1, height);
    if (m_buttonHeight == clamped) return;
    m_buttonHeight = clamped;
    for (Button* button : m_buttons) {
        if (button) {
            button->setSize(button->getWidth(), m_buttonHeight);
        }
    }
    if (m_autoSized) {
        autoSize();
    } else {
        layoutChildren();
        markDirty();
    }
}

void DialogBox::setTitleBarHeight(int height) {
    const int clamped = std::max(0, height);
    if (m_titleBarHeight == clamped) return;
    m_titleBarHeight = clamped;
    if (m_autoSized) {
        autoSize();
    } else {
        layoutChildren();
        markDirty();
    }
}

void DialogBox::layoutChildren() {
    // Message label wraps to the current dialog content width and tracks
    // its own height (auto-height). Repositioned below the title bar.
    if (m_messageLabel) {
        const int contentWidth = std::max(1, m_width - m_paddingLeft - m_paddingRight);
        m_messageLabel->setAutoHeight(true);
        m_messageLabel->setWrapWidth(contentWidth);
        m_messageLabel->setPosition(m_paddingLeft, messageTop());
    }

    if (m_titleLabel) {
        const int titleY = std::max(0, (m_titleBarHeight - m_titleLabel->getHeight()) / 2);
        m_titleLabel->setPosition(m_paddingLeft, titleY);
    }

    // Pas przycisków: wycentrowany poziomy strip (StackLayout) na dole dialogu.
    // Wołane też przy każdym resize — przyciski zawsze wycentrowane.
    if (m_buttons.empty()) return;

    const int buttonY = m_height - m_buttonHeight - m_paddingBottom;
    std::vector<GUIElement*> items(m_buttons.begin(), m_buttons.end());
    const StackLayout strip(StackLayout::Direction::Horizontal, m_buttonSpacing,
                            0, 0, 0, 0, StackLayout::Align::Center);
    strip.arrangeStrip(items, m_width, buttonY);
}

void DialogBox::draw(SDL_Renderer* renderer) {
    syncTitleLabelStyle();

    // Theme background/border/radius/bevel first, then title bar chrome on top.
    Panel::draw(renderer);

    if (m_hasTitleBar && m_titleBarHeight > 0) {
        const Style& style = getComposedStyleRef(m_state);
        drawDialogBoxTitleBar(renderer, 0, 0, m_width, m_titleBarHeight, style);
        drawResolvedBorder(renderer, SDL_Rect{0, 0, m_width, m_height}, style, supportsBevel());
    }
}

void DialogBox::onCancel() {
    m_lastClickedButton = -1;  // Cancelled
    if (m_callback) {
        m_callback(-1);
    }
    close();
}

bool DialogBox::handleModalKey(const SDL_Event& e) {
    if (!m_isOpen || !m_visible) return false;
    // DialogBox cancel semantics: Esc always reports callback(-1) with
    // lastClickedButton == -1 (not a click on the No/Cancel button).
    if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key == SDLK_ESCAPE) {
        onCancel();
        return true;
    }
    return ModalDialog::handleModalKey(e);
}

ComponentType DialogBox::getComponentTypeId() const {
    return ComponentType::DialogBox;
}