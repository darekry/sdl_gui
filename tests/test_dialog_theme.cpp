#define CATCH_CONFIG_MAIN
#include "../lib/catch_amalgamated.hpp"
#include "test_helper.hpp"
#include "../src/button.hpp"
#include "../src/composite/dialog_box.hpp"
#include "../src/composite/form_dialog.hpp"
#include "../src/composite/message_box.hpp"
#include "../src/gui_manager.hpp"
#include "../src/label.hpp"
#include "../src/theme.hpp"
#include "../src/theme_presets.hpp"

#include "std.hpp"

namespace {

std::array<Uint8, 4> readDialogPixel(SDL_Renderer* renderer, int x, int y) {
    SDL_Rect rect{x, y, 1, 1};
    SDL_Surface* surface = SDL_RenderReadPixels(renderer, &rect);
    REQUIRE(surface != nullptr);
    const auto pixel = readbackPixel(surface);
    SDL_DestroySurface(surface);
    return pixel;
}

Label* findLabelWithText(GUIElement* root, std::string_view text) {
    for (const auto& child : root->getChildren()) {
        if (auto* label = dynamic_cast<Label*>(child.get())) {
            if (label->getText() == text) return label;
        }
    }
    return nullptr;
}

Button* firstButton(GUIElement* root) {
    for (const auto& child : root->getChildren()) {
        if (auto* button = dynamic_cast<Button*>(child.get())) {
            return button;
        }
    }
    return nullptr;
}

void clickElement(GUIManager& manager, TestHelper& helper, GUIElement* element) {
    const SDL_Point abs = element->getAbsolutePosition();
    const int x = abs.x + element->getWidth() / 2;
    const int y = abs.y + element->getHeight() / 2;
    manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y));
    manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x, y));
}

} // namespace

TEST_CASE("Dialog theme - styles come from theme and follow theme switch", "[dialog_theme]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto dialog = DialogBox::createAlert(manager, "Hi!", "OK", nullptr, 400, 150);
    DialogBox* raw = dialog.get();
    manager.addElement(std::move(dialog));

    // No local hardcoded style on the dialog, buttons or message label.
    REQUIRE(raw->getStyleDeltaId() == kNoStyleDelta);
    const auto& children = raw->getChildren();
    REQUIRE(children.size() == 2);
    REQUIRE(children[0]->getStyleDeltaId() == kNoStyleDelta);
    REQUIRE(children[1]->getStyleDeltaId() == kNoStyleDelta);

    const Style dialogStyle = raw->getComposedStyle(ElementState::Normal);
    REQUIRE(dialogStyle.backgroundColor == constants::kWin95Face);

    manager.render();
    const SDL_Point abs = raw->getAbsolutePosition();
    auto px = readDialogPixel(helper.getRenderer(), abs.x + 10, abs.y + 10);
    REQUIRE(px[0] == 192);
    REQUIRE(px[1] == 192);
    REQUIRE(px[2] == 192);

    manager.setTheme(ThemePresets::createDarkTheme());
    REQUIRE(raw->getComposedStyle(ElementState::Normal).backgroundColor ==
            SDL_Color{40, 40, 40, 255});
    manager.render();
    px = readDialogPixel(helper.getRenderer(), abs.x + 10, abs.y + 10);
    REQUIRE(px[0] == 40);
    REQUIRE(px[1] == 40);
    REQUIRE(px[2] == 40);
}

TEST_CASE("DialogBox - title bar uses dialog fillColor and textColor", "[dialog_theme]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    Theme theme = Theme::createDefaultTheme();
    Style dialogStyle;
    dialogStyle.backgroundColor = SDL_Color{10, 20, 30, 255};
    dialogStyle.borderColor = SDL_Color{80, 90, 100, 255};
    dialogStyle.borderWidth = 1;
    dialogStyle.fillColor = SDL_Color{200, 100, 50, 255};
    dialogStyle.textColor = SDL_Color{255, 255, 255, 255};
    theme.setStyle(ComponentType::DialogBox, dialogStyle);
    manager.setTheme(theme);

    auto dialog = DialogBox::createWithTitle(manager, "Title", "Body", {"OK"},
                                             nullptr, 300, 180);
    DialogBox* raw = dialog.get();
    manager.addElement(std::move(dialog));

    Label* title = findLabelWithText(raw, "Title");
    REQUIRE(title != nullptr);
    REQUIRE(title->getComposedStyle(ElementState::Normal).textColor ==
            SDL_Color{255, 255, 255, 255});

    manager.render();
    const SDL_Point abs = raw->getAbsolutePosition();
    const auto barPx = readDialogPixel(helper.getRenderer(), abs.x + 290, abs.y + 10);
    REQUIRE(barPx[0] == 200);
    REQUIRE(barPx[1] == 100);
    REQUIRE(barPx[2] == 50);

    const auto bodyPx = readDialogPixel(helper.getRenderer(), abs.x + 290, abs.y + 60);
    REQUIRE(bodyPx[0] == 10);
    REQUIRE(bodyPx[1] == 20);
    REQUIRE(bodyPx[2] == 30);
}

TEST_CASE("DialogBox - message wraps and auto-heights on resize", "[dialog_theme]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    const std::string longMessage =
        "This is a deliberately long dialog message that must wrap across multiple "
        "lines when the dialog is narrow and must keep its label height in sync.";
    auto dialog = DialogBox::createWithTitle(manager, "Wrapping", longMessage,
                                             {"OK"}, nullptr, 260, 200);
    DialogBox* raw = dialog.get();
    manager.addElement(std::move(dialog));

    Label* message = findLabelWithText(raw, longMessage);
    REQUIRE(message != nullptr);
    REQUIRE(message->getWrapWidth() == 240);
    REQUIRE(message->isAutoHeight());
    REQUIRE(message->getHeight() > 0);
    const int wideHeight = message->getHeight();

    raw->setSize(120, 200);
    manager.flushLayout();
    REQUIRE(message->getWrapWidth() == 100);
    REQUIRE(message->getHeight() > wideHeight);
    REQUIRE(message->getY() == 40);

    raw->setMessage("Short");
    REQUIRE(message->getText() == "Short");
    REQUIRE(message->getHeight() < wideHeight);
    REQUIRE(message->getWrapWidth() == 100);
}

TEST_CASE("DialogBox - autoSize fits content and centers", "[dialog_theme]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    int winW = 0, winH = 0;
    manager.getWindowSize(winW, winH);

    SECTION("alert with short message") {
        auto dialog = DialogBox::createAlert(manager, "Hi!", "OK");
        DialogBox* raw = dialog.get();
        manager.addElement(std::move(dialog));

        raw->autoSize();
        const LayoutSize preferred = raw->getPreferredSize();
        REQUIRE(raw->getWidth() == preferred.width);
        REQUIRE(raw->getHeight() == preferred.height);
        REQUIRE(raw->getWidth() < 400);
        REQUIRE(raw->getHeight() < 150);
        REQUIRE(raw->getX() == (winW - raw->getWidth()) / 2);
        REQUIRE(raw->getY() == (winH - raw->getHeight()) / 2);

        Label* message = findLabelWithText(raw, "Hi!");
        REQUIRE(message != nullptr);
        REQUIRE(message->getWrapWidth() == raw->getWidth() - 20);
        REQUIRE(message->getX() == 10);
        REQUIRE(message->getY() == 20);

        Button* button = firstButton(raw);
        REQUIRE(button != nullptr);
        REQUIRE(button->getX() == (raw->getWidth() - button->getWidth()) / 2);
        REQUIRE(button->getY() == raw->getHeight() - 35 - 15);
    }

    SECTION("title bar increases auto height") {
        auto plain = DialogBox::createAlert(manager, "Hi!", "OK");
        DialogBox* plainRaw = plain.get();
        manager.addElement(std::move(plain));
        plainRaw->fitToContent();

        auto titled = DialogBox::createWithTitle(manager, "T", "Hi!", {"OK"});
        DialogBox* titledRaw = titled.get();
        manager.addElement(std::move(titled));
        titledRaw->fitToContent();

        REQUIRE(titledRaw->hasTitleBar());
        REQUIRE(titledRaw->getHeight() > plainRaw->getHeight());
    }

    SECTION("long message wraps and stays within viewport width") {
        std::string longMessage(600, 'x');
        auto dialog = DialogBox::createAlert(manager, longMessage, "OK");
        DialogBox* raw = dialog.get();
        manager.addElement(std::move(dialog));

        const LayoutSize preferred = raw->getPreferredSize();
        REQUIRE(preferred.width <= winW - 40);
        raw->autoSize();
        REQUIRE(raw->getWidth() <= winW - 40);
        Label* message = findLabelWithText(raw, longMessage);
        REQUIRE(message != nullptr);
        REQUIRE(message->getWrapWidth() == raw->getWidth() - 20);
        REQUIRE(raw->getHeight() > 150);
        REQUIRE(raw->getX() == (winW - raw->getWidth()) / 2);
        REQUIRE(raw->getY() == (winH - raw->getHeight()) / 2);
    }

    SECTION("padding and button height overrides feed the layout") {
        auto dialog = DialogBox::createAlert(manager, "Hi!", "OK");
        DialogBox* raw = dialog.get();
        manager.addElement(std::move(dialog));
        raw->setPaddings(20, 15, 20, 25);
        raw->setButtonHeight(42);
        raw->autoSize();

        Label* message = findLabelWithText(raw, "Hi!");
        REQUIRE(message->getX() == 20);
        REQUIRE(message->getY() == 30);
        Button* button = firstButton(raw);
        REQUIRE(button->getHeight() == 42);
        REQUIRE(button->getY() == raw->getHeight() - 42 - 25);
    }
}

TEST_CASE("FormDialog - theme, default/cancel ids and managed button rows", "[dialog_theme]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto form = std::make_unique<FormDialog>(manager, 20, 20, 320, 200, "Form");
    FormDialog* raw = form.get();
    manager.addElement(std::move(form));

    REQUIRE(raw->getStyleDeltaId() == kNoStyleDelta);
    REQUIRE(raw->getComposedStyle(ElementState::Normal).backgroundColor ==
            constants::kWin95Face);
    manager.setTheme(ThemePresets::createDarkTheme());
    REQUIRE(raw->getComposedStyle(ElementState::Normal).backgroundColor ==
            SDL_Color{40, 40, 40, 255});
    REQUIRE(raw->getComposedStyle(ElementState::Normal).fillColor ==
            SDL_Color{60, 140, 240, 255});

    manager.render();
    const SDL_Point abs = raw->getAbsolutePosition();
    const auto barPx = readDialogPixel(helper.getRenderer(), abs.x + 310, abs.y + 10);
    REQUIRE(barPx[0] == 60);
    REQUIRE(barPx[1] == 140);
    REQUIRE(barPx[2] == 240);
    const auto bodyPx = readDialogPixel(helper.getRenderer(), abs.x + 310, abs.y + 60);
    REQUIRE(bodyPx[0] == 40);
    REQUIRE(bodyPx[1] == 40);
    REQUIRE(bodyPx[2] == 40);

    raw->setDefaultButton(7);
    raw->setCancelButton(8);
    REQUIRE(raw->getDefaultButtonId() == 7);
    REQUIRE(raw->getCancelButtonId() == 8);
    raw->setDefaultButtonId(9);
    raw->setCancelButtonId(10);
    REQUIRE(raw->getDefaultButtonId() == 9);
    REQUIRE(raw->getCancelButtonId() == 10);

    Label* fixedLabel = raw->addStatic(99, "Fixed", 5, 5, 40, 20);
    REQUIRE(fixedLabel != nullptr);
    REQUIRE(raw->getItemRect(99).x == 5);
    REQUIRE(raw->getItemRect(99).y == 5);

    const std::vector<int> ids = raw->addButtonRow(10, {"OK", "Cancel"},
                                                   -1, 30, 80, 12);
    REQUIRE(ids == std::vector<int>{10, 11});
    auto* ok = dynamic_cast<Button*>(raw->findItem(10));
    auto* cancel = dynamic_cast<Button*>(raw->findItem(11));
    REQUIRE(ok != nullptr);
    REQUIRE(cancel != nullptr);
    const int total = 80 + 12 + 80;
    REQUIRE(ok->getX() == (320 - total) / 2);
    REQUIRE(cancel->getX() == (320 - total) / 2 + 80 + 12);
    REQUIRE(ok->getY() == 200 - 30 - 10);

    // Explicit items keep their rect when the opt-in row re-lays out.
    raw->setSize(400, 220);
    manager.flushLayout();
    REQUIRE(raw->getItemRect(99).x == 5);
    REQUIRE(raw->getItemRect(99).y == 5);
    REQUIRE(raw->getItemRect(99).w == 40);
    REQUIRE(raw->getItemRect(99).h == 20);
    REQUIRE(ok->getX() == (400 - total) / 2);
    REQUIRE(ok->getY() == 220 - 30 - 10);

    int commanded = -1;
    raw->setOnCommand([&commanded](int id) { commanded = id; });
    raw->on_command(10);
    REQUIRE(commanded == 10);
}

TEST_CASE("MessageBox - themeable without local style and callbacks fire", "[dialog_theme]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(ThemePresets::createLightTheme());

    int fired = 0;
    GUIElement* info = MessageBox::showInfo(manager, "Hello world", [&fired]() { ++fired; });
    REQUIRE(info != nullptr);
    REQUIRE(info->getComponentTypeId() == ComponentType::DialogBox);
    REQUIRE(info->getStyleDeltaId() == kNoStyleDelta);
    REQUIRE(info->getComposedStyle(ElementState::Normal).backgroundColor ==
            SDL_Color{240, 240, 240, 255});

    manager.setTheme(ThemePresets::createDarkTheme());
    REQUIRE(info->getComposedStyle(ElementState::Normal).backgroundColor ==
            SDL_Color{40, 40, 40, 255});

    Button* ok = firstButton(info);
    REQUIRE(ok != nullptr);
    clickElement(manager, helper, ok);
    REQUIRE(fired == 1);
    REQUIRE(!static_cast<DialogBox*>(info)->isOpen());
    manager.cleanup();

    SECTION("error/warning/custom use theme without local overrides") {
        GUIElement* err = MessageBox::showError(manager, "Err");
        GUIElement* warn = MessageBox::showWarning(manager, "Warn");
        GUIElement* custom = MessageBox::showCustom(manager, "T", "Body", "Close");
        REQUIRE(err != nullptr);
        REQUIRE(warn != nullptr);
        REQUIRE(custom != nullptr);
        REQUIRE(err->getStyleDeltaId() == kNoStyleDelta);
        REQUIRE(warn->getStyleDeltaId() == kNoStyleDelta);
        REQUIRE(custom->getStyleDeltaId() == kNoStyleDelta);
    }

    SECTION("question yes/no callbacks") {
        int yes = 0;
        int no = 0;
        GUIElement* q = MessageBox::showQuestion(
            manager, "Really?",
            [&yes]() { ++yes; },
            [&no]() { ++no; });
        REQUIRE(q != nullptr);
        Button* yesButton = firstButton(q);
        REQUIRE(yesButton != nullptr);
        clickElement(manager, helper, yesButton);
        REQUIRE(yes == 1);
        REQUIRE(no == 0);
    }
}

TEST_CASE("Theme presets - complete dialog styles", "[dialog_theme]") {
    const Theme themes[] = {
        ThemePresets::createWindows95Theme(),
        ThemePresets::createLightTheme(),
        ThemePresets::createDarkTheme(),
        ThemePresets::createHighContrastTheme(),
    };
    const ComponentType types[] = {
        ComponentType::DialogBox,
        ComponentType::FormDialog,
        ComponentType::FileDialog,
        ComponentType::ColorDialog,
    };
    for (const Theme& theme : themes) {
        for (ComponentType type : types) {
            INFO("type=" << static_cast<int>(type));
            const Style style = theme.getStyle(type, ElementState::Normal);
            REQUIRE(style.backgroundColor.has_value());
            REQUIRE(style.borderColor.has_value());
            REQUIRE(style.borderWidth.has_value());
            REQUIRE(style.textColor.has_value());
            REQUIRE(style.fillColor.has_value());
        }
    }

    const Theme win95 = ThemePresets::createWindows95Theme();
    const Style dialog = win95.getStyle(ComponentType::DialogBox, ElementState::Normal);
    REQUIRE(dialog.backgroundColor == SDL_Color{192, 192, 192, 255});
    REQUIRE_FALSE(dialog.borderColorOuterTopLeft.has_value());
    REQUIRE_FALSE(dialog.borderColorInnerBottomRight.has_value());
}
