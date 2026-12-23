#include "message_box.hpp"

#include "../label.hpp"

#include "std.hpp"

int MessageBox::calculateWidth(GUIManager& manager, std::string_view message,
                               int minWidth, int maxWidth) {
    int textWidth = 0;
    if (!message.empty()) {
        Label probe(manager, 0, 0, message);
        textWidth = probe.getPreferredSize(-1).width;
    }
    return std::clamp(textWidth + 40, minWidth, maxWidth);
}

int MessageBox::calculateHeight(GUIManager& manager, std::string_view message,
                                int width, int minHeight, int maxHeight) {
    int textHeight = 0;
    if (!message.empty()) {
        Label probe(manager, 0, 0, message);
        const int contentWidth = std::max(1, width - 20);
        textHeight = probe.getPreferredSize(contentWidth).height;
    }
    // Title bar (30) + top padding (10) + message gap (12) + button (35)
    // + bottom padding (15).
    constexpr int kChromeHeight = 30 + 10 + 12 + 35 + 15;
    return std::clamp(textHeight + kChromeHeight, minHeight, maxHeight);
}

GUIElement* MessageBox::showInfo(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> callback
) {
    int width = calculateWidth(manager, message);
    int height = calculateHeight(manager, message, width, 100, 200);

    auto dialog = DialogBox::createWithTitle(
        manager,
        "Informacja",
        message,
        {"OK"},
        [callback](int) { if (callback) callback(); },
        width, height
    );

    return manager.addElement(std::move(dialog));
}

GUIElement* MessageBox::showError(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> callback
) {
    int width = calculateWidth(manager, message);
    int height = calculateHeight(manager, message, width, 100, 200);

    auto dialog = DialogBox::createWithTitle(
        manager,
        "Błąd",
        message,
        {"OK"},
        [callback](int) { if (callback) callback(); },
        width, height
    );

    return manager.addElement(std::move(dialog));
}

GUIElement* MessageBox::showWarning(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> callback
) {
    int width = calculateWidth(manager, message);
    int height = calculateHeight(manager, message, width, 100, 200);

    auto dialog = DialogBox::createWithTitle(
        manager,
        "Ostrzeżenie",
        message,
        {"OK"},
        [callback](int) { if (callback) callback(); },
        width, height
    );

    return manager.addElement(std::move(dialog));
}

GUIElement* MessageBox::showQuestion(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> onYes,
    std::function<void()> onNo
) {
    int width = calculateWidth(manager, message, 400, 500);
    int height = calculateHeight(manager, message, width, 120, 200);

    auto dialog = DialogBox::createConfirm(
        manager,
        message,
        "Tak",
        "Nie",
        [onYes, onNo](bool confirmed) {
            if (confirmed) {
                if (onYes) onYes();
            } else {
                if (onNo) onNo();
            }
        },
        width, height
    );

    dialog->setTitle("Pytanie");

    return manager.addElement(std::move(dialog));
}

GUIElement* MessageBox::showCustom(
    GUIManager& manager,
    std::string_view title,
    std::string_view message,
    std::string_view buttonText,
    IconType icon,
    std::function<void()> callback
) {
    int width = calculateWidth(manager, message);
    int height = calculateHeight(manager, message, width);

    auto dialog = DialogBox::createWithTitle(
        manager,
        title,
        message,
        {std::string(buttonText)},
        [callback](int) { if (callback) callback(); },
        width, height
    );

    // TODO: Add icon support in the future
    (void)icon;  // Placeholder

    return manager.addElement(std::move(dialog));
}