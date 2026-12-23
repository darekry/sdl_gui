#include "message_box.hpp"

#include "std.hpp"

GUIElement* MessageBox::showInfo(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> callback
) {
    auto dialog = DialogBox::createWithTitle(
        manager,
        "Informacja",
        message,
        {"OK"},
        [callback](int) { if (callback) callback(); },
        300, 100
    );
    dialog->autoSize({300, 600, 100, 200});
    return manager.addElement(std::move(dialog));
}

GUIElement* MessageBox::showError(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> callback
) {
    auto dialog = DialogBox::createWithTitle(
        manager,
        "Błąd",
        message,
        {"OK"},
        [callback](int) { if (callback) callback(); },
        300, 100
    );
    dialog->autoSize({300, 600, 100, 200});
    return manager.addElement(std::move(dialog));
}

GUIElement* MessageBox::showWarning(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> callback
) {
    auto dialog = DialogBox::createWithTitle(
        manager,
        "Ostrzeżenie",
        message,
        {"OK"},
        [callback](int) { if (callback) callback(); },
        300, 100
    );
    dialog->autoSize({300, 600, 100, 200});
    return manager.addElement(std::move(dialog));
}

GUIElement* MessageBox::showQuestion(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> onYes,
    std::function<void()> onNo
) {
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
        400, 120
    );

    dialog->setTitle("Pytanie");
    dialog->autoSize({400, 500, 120, 200});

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
    auto dialog = DialogBox::createWithTitle(
        manager,
        title,
        message,
        {std::string(buttonText)},
        [callback](int) { if (callback) callback(); },
        300, 100
    );

    // TODO: Add icon support in the future
    (void)icon;  // Placeholder

    dialog->autoSize({300, 600, 100, 300});
    return manager.addElement(std::move(dialog));
}
