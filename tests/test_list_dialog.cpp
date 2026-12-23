#pragma clang diagnostic ignored "-Wcounter-extension"

#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/composite/list_dialog.hpp"
#include "../src/constants.hpp"
#include "../src/gui_manager.hpp"
#include "../src/theme.hpp"
#include "../src/theme_presets.hpp"

#include "std.hpp"

namespace {

void clickAt(TestHelper& helper, int x, int y) {
    GUIManager& manager = helper.getManager();
    manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y));
    manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x, y));
}

void clickCenter(TestHelper& helper, GUIElement* element) {
    REQUIRE(element != nullptr);
    const SDL_Point pos = element->getAbsolutePosition();
    clickAt(helper, pos.x + element->getWidth() / 2, pos.y + element->getHeight() / 2);
}

ListDialog* addDialog(TestHelper& helper,
                      std::vector<ListDialogItem> items = {},
                      std::string_view title = "Pick",
                      std::string_view prompt = "Choose an entry") {
    GUIManager& manager = helper.getManager();
    auto dialog = std::make_unique<ListDialog>(manager, 80, 60, 460, 340, title, prompt);
    ListDialog* raw = dialog.get();
    manager.addElement(std::move(dialog));
    raw->setItems(std::move(items));
    return raw;
}

} // namespace

TEST_CASE("ListDialog - construction and component type", "[list_dialog]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto dialog = std::make_unique<ListDialog>(manager, 80, 60);
    ListDialog* dlg = dialog.get();

    REQUIRE(dlg->getComponentTypeId() == ComponentType::ListDialog);
    REQUIRE(componentTypeToString(ComponentType::ListDialog) == "ListDialog");
    REQUIRE(componentTypeFromString("ListDialog") == ComponentType::ListDialog);
    REQUIRE(componentTypeFromString("ChoiceDialog") == ComponentType::ListDialog);
    REQUIRE(dlg->isOverlay());
    REQUIRE(dlg->isOpen());
    REQUIRE(dlg->getResult() == -1);
    REQUIRE(dlg->getTitle().empty());
    REQUIRE(dlg->getPrompt().empty());
    REQUIRE(dlg->getWidth() == ListDialog::kDefaultWidth);
    REQUIRE(dlg->getHeight() == ListDialog::kDefaultHeight);
    REQUIRE(dlg->getListView() != nullptr);
    REQUIRE(dlg->getOkButton() != nullptr);
    REQUIRE(dlg->getCancelButton() != nullptr);
    REQUIRE(dlg->getOkButton()->getText() == "OK");
    REQUIRE(dlg->getCancelButton()->getText() == "Cancel");
    REQUIRE(dlg->getListView()->getComponentTypeId() == ComponentType::ListView);
    REQUIRE(dlg->getListView()->canGetKeyboardFocus());

    manager.addElement(std::move(dialog));
    REQUIRE(manager.getKeyboardFocus() == dlg->getListView());
}

TEST_CASE("ListDialog - items, metadata and current selection", "[list_dialog]") {
    TestHelper helper;

    SECTION("setItems maps ids/enabled and preselects current item") {
        ListDialog* dlg = addDialog(helper, {
            {"alpha", "Alpha", true, false},
            {"beta", "Beta", true, true},
            {"gamma", "Gamma", false, false},
        });

        REQUIRE(dlg->getItems().size() == 3);
        REQUIRE(dlg->getListView()->getItemCount() == 3);
        REQUIRE(dlg->getListView()->getItem(0) == "Alpha");
        REQUIRE(dlg->getListView()->getItem(1) == "Beta");
        REQUIRE(dlg->getListView()->getRowId(0) == "alpha");
        REQUIRE(dlg->getListView()->getRowId(1) == "beta");
        REQUIRE(dlg->getListView()->getRowId(2) == "gamma");
        REQUIRE(dlg->getListView()->isRowEnabled(0));
        REQUIRE(dlg->getListView()->isRowEnabled(1));
        REQUIRE_FALSE(dlg->getListView()->isRowEnabled(2));
        REQUIRE(dlg->getListView()->getSelectedRow() == std::optional<size_t>{1});
        REQUIRE(dlg->getListView()->isRowCurrent(1));
        REQUIRE(dlg->getSelectedIndex() == std::optional<size_t>{1});
        REQUIRE(dlg->getSelectedId() == std::optional<std::string>{"beta"});
        REQUIRE(dlg->getItems()[1].current);
    }

    SECTION("disabled current item falls back to first enabled item") {
        ListDialog* dlg = addDialog(helper, {
            {"alpha", "Alpha", false, false},
            {"beta", "Beta", false, true},
            {"gamma", "Gamma", true, false},
        });

        REQUIRE(dlg->getListView()->getSelectedRow() == std::optional<size_t>{2});
        REQUIRE(dlg->getSelectedIndex() == std::optional<size_t>{2});
        REQUIRE(dlg->getSelectedId() == std::optional<std::string>{"gamma"});
    }

    SECTION("addItem, clearItems and setSelectedId") {
        ListDialog* dlg = addDialog(helper);
        dlg->addItem({"a", "Alpha"});
        dlg->addItem({"b", "Beta", true, true});
        REQUIRE(dlg->getItems().size() == 2);
        REQUIRE(dlg->getListView()->getItemCount() == 2);
        REQUIRE(dlg->getSelectedId() == std::optional<std::string>{"b"});
        REQUIRE(dlg->setSelectedId("a"));
        REQUIRE(dlg->getSelectedId() == std::optional<std::string>{"a"});
        REQUIRE_FALSE(dlg->setSelectedId("missing"));

        dlg->clearItems();
        REQUIRE(dlg->getItems().empty());
        REQUIRE(dlg->getListView()->getItemCount() == 0);
        REQUIRE_FALSE(dlg->getSelectedIndex().has_value());
    }

    SECTION("setSelectedId rejects disabled items") {
        ListDialog* dlg = addDialog(helper, {
            {"a", "Alpha", true, true},
            {"b", "Beta", false, false},
        });
        REQUIRE_FALSE(dlg->setSelectedId("b"));
        REQUIRE(dlg->getSelectedId() == std::optional<std::string>{"a"});
    }
}

TEST_CASE("ListDialog - confirm callbacks and results", "[list_dialog]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("OK button confirms current selection") {
        ListDialog* dlg = addDialog(helper, {
            {"a", "Alpha", true, false},
            {"b", "Beta", true, true},
        });
        std::string gotId = "unset";
        size_t gotIndex = SIZE_MAX;
        int calls = 0;
        dlg->setOnSelect([&](ListDialog*, const std::string& id, size_t index) {
            gotId = id;
            gotIndex = index;
            ++calls;
        });

        clickCenter(helper, dlg->getOkButton());

        REQUIRE(calls == 1);
        REQUIRE(gotId == "b");
        REQUIRE(gotIndex == 1);
        REQUIRE(dlg->getResult() == 1);
        REQUIRE_FALSE(dlg->isOpen());
        REQUIRE(dlg->isMarkedForDeletion());
    }

    SECTION("Enter on focused ListView confirms selected row") {
        ListDialog* dlg = addDialog(helper, {
            {"a", "Alpha", true, false},
            {"b", "Beta", true, false},
            {"c", "Gamma", true, true},
        });
        REQUIRE(manager.getKeyboardFocus() == dlg->getListView());

        std::string gotId;
        size_t gotIndex = SIZE_MAX;
        dlg->setOnSelect([&](ListDialog*, const std::string& id, size_t index) {
            gotId = id;
            gotIndex = index;
        });

        bool consumed = manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));

        REQUIRE(consumed);
        REQUIRE(gotId == "c");
        REQUIRE(gotIndex == 2);
        REQUIRE(dlg->getResult() == 2);
        REQUIRE_FALSE(dlg->isOpen());
    }

    SECTION("Enter via dialog focus confirms selection") {
        ListDialog* dlg = addDialog(helper, {
            {"a", "Alpha", true, false},
            {"b", "Beta", true, true},
        });
        manager.setKeyboardFocus(dlg);

        int calls = 0;
        size_t gotIndex = SIZE_MAX;
        dlg->setOnSelect([&](ListDialog*, const std::string&, size_t index) {
            gotIndex = index;
            ++calls;
        });

        bool consumed = manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));

        REQUIRE(consumed);
        REQUIRE(calls == 1);
        REQUIRE(gotIndex == 1);
        REQUIRE(dlg->getResult() == 1);
        REQUIRE_FALSE(dlg->isOpen());
    }

    SECTION("double-click row confirms that row") {
        ListDialog* dlg = addDialog(helper, {
            {"a", "Alpha", true, true},
            {"b", "Beta", true, false},
        });
        std::string gotId;
        size_t gotIndex = SIZE_MAX;
        dlg->setOnSelect([&](ListDialog*, const std::string& id, size_t index) {
            gotId = id;
            gotIndex = index;
        });

        constexpr int kRowHeight = 24;
        const SDL_Point pos = dlg->getListView()->getAbsolutePosition();
        const int x = pos.x + 10;
        const int y = pos.y + kRowHeight + kRowHeight / 2;

        SDL_Delay(510);
        clickAt(helper, x, y);
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y));

        REQUIRE(gotId == "b");
        REQUIRE(gotIndex == 1);
        REQUIRE(dlg->getResult() == 1);
        REQUIRE_FALSE(dlg->isOpen());
    }

    SECTION("focused OK button keeps button Enter semantics") {
        ListDialog* dlg = addDialog(helper, {
            {"a", "Alpha", true, false},
            {"b", "Beta", true, true},
        });
        size_t gotIndex = SIZE_MAX;
        int calls = 0;
        dlg->setOnSelect([&](ListDialog*, const std::string&, size_t index) {
            gotIndex = index;
            ++calls;
        });
        manager.setKeyboardFocus(dlg->getOkButton());

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
        REQUIRE(dlg->isOpen());
        REQUIRE(calls == 0);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_UP, SDLK_RETURN));
        REQUIRE(calls == 1);
        REQUIRE(gotIndex == 1);
        REQUIRE(dlg->getResult() == 1);
        REQUIRE_FALSE(dlg->isOpen());
    }

    SECTION("confirmSelection with no selection is a no-op") {
        ListDialog* dlg = addDialog(helper);
        bool fired = false;
        dlg->setOnSelect([&](ListDialog*, const std::string&, size_t) { fired = true; });

        REQUIRE_FALSE(dlg->confirmSelection());
        REQUIRE_FALSE(fired);
        REQUIRE(dlg->isOpen());
        REQUIRE(dlg->getResult() == -1);
    }
}

TEST_CASE("ListDialog - cancel callbacks and results", "[list_dialog]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Cancel button closes with -1 and fires callback") {
        ListDialog* dlg = addDialog(helper, {{"a", "Alpha", true, true}});
        int calls = 0;
        ListDialog* callbackSource = nullptr;
        dlg->setOnCancel([&](ListDialog* source) {
            callbackSource = source;
            ++calls;
        });

        clickCenter(helper, dlg->getCancelButton());

        REQUIRE(calls == 1);
        REQUIRE(callbackSource == dlg);
        REQUIRE(dlg->getResult() == -1);
        REQUIRE_FALSE(dlg->isOpen());
        REQUIRE(dlg->isMarkedForDeletion());
    }

    SECTION("Esc cancels with default ListView focus") {
        ListDialog* dlg = addDialog(helper, {{"a", "Alpha", true, true}});
        REQUIRE(manager.getKeyboardFocus() == dlg->getListView());
        int calls = 0;
        dlg->setOnCancel([&](ListDialog*) { ++calls; });

        bool consumed = manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_ESCAPE));

        REQUIRE(consumed);
        REQUIRE(calls == 1);
        REQUIRE(dlg->getResult() == -1);
        REQUIRE_FALSE(dlg->isOpen());
    }

    SECTION("Esc cancels via ModalDialog when dialog has focus") {
        ListDialog* dlg = addDialog(helper, {{"a", "Alpha", true, true}});
        manager.setKeyboardFocus(dlg);
        bool fired = false;
        dlg->setOnCancel([&](ListDialog*) { fired = true; });

        bool consumed = manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_ESCAPE));

        REQUIRE(consumed);
        REQUIRE(fired);
        REQUIRE(dlg->getResult() == -1);
        REQUIRE_FALSE(dlg->isOpen());
    }

    SECTION("Esc cancels while Cancel button has focus") {
        ListDialog* dlg = addDialog(helper, {{"a", "Alpha", true, true}});
        manager.setKeyboardFocus(dlg->getCancelButton());
        int calls = 0;
        dlg->setOnCancel([&](ListDialog*) { ++calls; });

        bool consumed = manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_ESCAPE));

        REQUIRE(consumed);
        REQUIRE(calls == 1);
        REQUIRE(dlg->getResult() == -1);
        REQUIRE_FALSE(dlg->isOpen());
    }
}

TEST_CASE("ListDialog - disabled items", "[list_dialog]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("navigation skips disabled items and disabled cannot be selected") {
        ListDialog* dlg = addDialog(helper, {
            {"a", "Alpha", true, false},
            {"b", "Beta", false, false},
            {"c", "Gamma", true, false},
        });
        REQUIRE(manager.getKeyboardFocus() == dlg->getListView());
        REQUIRE(dlg->getSelectedIndex() == std::optional<size_t>{0});

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));
        REQUIRE(dlg->getSelectedIndex() == std::optional<size_t>{2});

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_UP));
        REQUIRE(dlg->getSelectedIndex() == std::optional<size_t>{0});

        REQUIRE_FALSE(dlg->setSelectedId("b"));
        REQUIRE(dlg->getSelectedIndex() == std::optional<size_t>{0});
    }

    SECTION("clicking a disabled row does not select it") {
        ListDialog* dlg = addDialog(helper, {
            {"a", "Alpha", true, true},
            {"b", "Beta", false, false},
        });
        constexpr int kRowHeight = 24;
        const SDL_Point pos = dlg->getListView()->getAbsolutePosition();
        clickAt(helper, pos.x + 10, pos.y + kRowHeight + kRowHeight / 2);
        REQUIRE(dlg->getSelectedIndex() == std::optional<size_t>{0});
        REQUIRE(dlg->getListView()->getSelectedRow() == std::optional<size_t>{0});
    }

    SECTION("all disabled: OK/Enter/confirm are no-ops") {
        ListDialog* dlg = addDialog(helper, {
            {"a", "Alpha", false, true},
            {"b", "Beta", false, false},
        });
        bool selectFired = false;
        bool cancelFired = false;
        dlg->setOnSelect([&](ListDialog*, const std::string&, size_t) { selectFired = true; });
        dlg->setOnCancel([&](ListDialog*) { cancelFired = true; });

        REQUIRE_FALSE(dlg->getSelectedIndex().has_value());
        REQUIRE_FALSE(dlg->getSelectedId().has_value());
        REQUIRE_FALSE(dlg->confirmSelection());
        clickCenter(helper, dlg->getOkButton());

        manager.setKeyboardFocus(dlg);
        bool consumed = manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));

        REQUIRE(consumed);
        REQUIRE_FALSE(selectFired);
        REQUIRE_FALSE(cancelFired);
        REQUIRE(dlg->isOpen());
        REQUIRE(dlg->getResult() == -1);
        REQUIRE_FALSE(dlg->isMarkedForDeletion());
    }
}

TEST_CASE("ListDialog - keyboard navigation and selection callback", "[list_dialog]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("arrows, Home/End, typeahead and selection callback") {
        ListDialog* dlg = addDialog(helper, {
            {"a", "Alpha", true, false},
            {"b", "Beta", true, false},
            {"br", "Bravo", true, false},
            {"c", "Charlie", true, false},
        });
        ListView* lv = dlg->getListView();
        REQUIRE(manager.getKeyboardFocus() == lv);
        REQUIRE(lv->getSelectedRow() == std::optional<size_t>{0});

        std::string lastId;
        size_t lastIndex = SIZE_MAX;
        int changes = 0;
        dlg->setOnSelectionChange([&](ListDialog*, const std::string& id, size_t index) {
            lastId = id;
            lastIndex = index;
            ++changes;
        });

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));
        REQUIRE(lv->getSelectedRow() == std::optional<size_t>{1});
        REQUIRE(lastId == "b");
        REQUIRE(lastIndex == 1);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_UP));
        REQUIRE(lv->getSelectedRow() == std::optional<size_t>{0});

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_END));
        REQUIRE(lv->getSelectedRow() == std::optional<size_t>{3});
        REQUIRE(dlg->getSelectedId() == std::optional<std::string>{"c"});

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_HOME));
        REQUIRE(lv->getSelectedRow() == std::optional<size_t>{0});

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'b'));
        REQUIRE(lv->getSelectedRow() == std::optional<size_t>{1});
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'r'));
        REQUIRE(lv->getSelectedRow() == std::optional<size_t>{2});

        REQUIRE(dlg->setSelectedId("c"));
        REQUIRE(lastId == "c");
        REQUIRE(lastIndex == 3);
        REQUIRE(changes >= 5);
    }

    SECTION("PageUp/PageDown navigate through the ListView") {
        std::vector<ListDialogItem> items;
        for (int i = 0; i < 20; ++i) {
            const std::string suffix = std::to_string(i);
            items.push_back({"row-" + suffix, "Row " + suffix, true, false});
        }
        ListDialog* dlg = addDialog(helper, std::move(items));
        ListView* lv = dlg->getListView();
        REQUIRE(lv->getSelectedRow() == std::optional<size_t>{0});

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_PAGEDOWN));
        const auto afterPageDown = lv->getSelectedRow();
        REQUIRE(afterPageDown.has_value());
        REQUIRE(*afterPageDown > 0);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_PAGEUP));
        REQUIRE(lv->getSelectedRow() == std::optional<size_t>{0});
    }

    SECTION("Tab cycles focus inside the dialog") {
        ListDialog* dlg = addDialog(helper, {{"a", "Alpha", true, true}});
        REQUIRE(manager.getKeyboardFocus() == dlg->getListView());

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_TAB));
        REQUIRE(manager.getKeyboardFocus() == dlg->getOkButton());
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_TAB));
        REQUIRE(manager.getKeyboardFocus() == dlg->getCancelButton());
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_TAB));
        REQUIRE(manager.getKeyboardFocus() == dlg->getListView());
    }
}

TEST_CASE("ListDialog - ChoiceDialog alias", "[list_dialog]") {
    static_assert(std::is_same_v<ChoiceDialog, ListDialog>);

    TestHelper helper;
    GUIManager& manager = helper.getManager();
    auto dialog = std::make_unique<ChoiceDialog>(manager, 10, 20, 400, 300, "Choice", "Pick one");
    ChoiceDialog* dlg = dialog.get();
    manager.addElement(std::move(dialog));
    dlg->setItems({{"x", "X", true, true}, {"y", "Y", true, false}});

    REQUIRE(dlg->getComponentTypeId() == ComponentType::ListDialog);
    REQUIRE(dlg->getSelectedId() == std::optional<std::string>{"x"});
}

TEST_CASE("ListDialog - layout and resize", "[list_dialog]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto dialog = std::make_unique<ListDialog>(
        manager, 40, 30, 460, 340, "Title",
        "Choose the option that best matches the current situation and confirm with OK when ready.");
    ListDialog* dlg = dialog.get();
    manager.addElement(std::move(dialog));
    manager.update();

    auto* title = dynamic_cast<Label*>(dlg->findById("list_dialog_title"));
    auto* prompt = dynamic_cast<Label*>(dlg->findById("list_dialog_prompt"));
    REQUIRE(title != nullptr);
    REQUIRE(prompt != nullptr);
    REQUIRE(title->getText() == "Title");
    REQUIRE(prompt->getText() == dlg->getPrompt());
    REQUIRE(title->isVisible());
    REQUIRE(prompt->isVisible());

    ListView* lv = dlg->getListView();
    Button* ok = dlg->getOkButton();
    Button* cancel = dlg->getCancelButton();

    constexpr int kPad = 12;
    REQUIRE(title->getY() < prompt->getY());
    REQUIRE(prompt->getY() + prompt->getHeight() <= lv->getY());
    REQUIRE(lv->getY() + lv->getHeight() <= ok->getY());
    REQUIRE(lv->getWidth() == 460 - 2 * kPad);
    REQUIRE(prompt->getWrapWidth() == 460 - 2 * kPad);
    REQUIRE(prompt->getWidth() <= 460 - 2 * kPad);
    REQUIRE(ok->getY() == cancel->getY());
    REQUIRE(ok->getX() < cancel->getX());
    REQUIRE(cancel->getX() + cancel->getWidth() == 460 - kPad);
    REQUIRE(cancel->getY() + cancel->getHeight() <= 340 - kPad);

    const int oldListHeight = lv->getHeight();
    dlg->setSize(620, 460);
    manager.update();

    REQUIRE(lv->getWidth() == 620 - 2 * kPad);
    REQUIRE(prompt->getWrapWidth() == 620 - 2 * kPad);
    REQUIRE(lv->getHeight() > oldListHeight);
    REQUIRE(cancel->getX() + cancel->getWidth() == 620 - kPad);
    REQUIRE(lv->getY() + lv->getHeight() <= ok->getY());
    REQUIRE(ok->getY() + ok->getHeight() <= 460 - kPad);

    dlg->setTitle("Updated");
    dlg->setPrompt("Updated prompt");
    manager.update();
    REQUIRE(dlg->getTitle() == "Updated");
    REQUIRE(dlg->getPrompt() == "Updated prompt");
    REQUIRE(title->getText() == "Updated");
    REQUIRE(prompt->getText() == "Updated prompt");

    dlg->setButtonLabels("Apply", "Abort");
    manager.update();
    REQUIRE(ok->getText() == "Apply");
    REQUIRE(cancel->getText() == "Abort");
    REQUIRE(cancel->getX() + cancel->getWidth() == 620 - kPad);
    REQUIRE(ok->getX() + ok->getWidth() < cancel->getX());
}

TEST_CASE("ListDialog - theme switch and render", "[list_dialog][render]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(800, 600);

    auto dialog = std::make_unique<ListDialog>(manager, 100, 80, 460, 340, "Pick", "Prompt");
    ListDialog* dlg = dialog.get();
    manager.addElement(std::move(dialog));
    dlg->setItems({
        {"a", "Alpha", true, true},
        {"b", "Beta", false, false},
        {"c", "Gamma", true, false},
    });

    auto readPixel = [&](int x, int y) {
        SDL_Rect rect{x, y, 1, 1};
        SDL_Surface* surf = SDL_RenderReadPixels(helper.getRenderer(), &rect);
        REQUIRE(surf != nullptr);
        auto result = readbackPixel(surf);
        SDL_DestroySurface(surf);
        return result;
    };

    manager.update();
    manager.cleanup();
    manager.render();

    const int sampleX = dlg->getX() + 4;
    const int sampleY = dlg->getY() + dlg->getHeight() - 4;
    auto px = readPixel(sampleX, sampleY);
    REQUIRE(px[3] > 200);
    REQUIRE(px[0] == constants::kWin95Face.r);
    REQUIRE(px[1] == constants::kWin95Face.g);
    REQUIRE(px[2] == constants::kWin95Face.b);

    Theme custom = Theme::createDefaultTheme();
    Style listStyle;
    listStyle.backgroundColor = SDL_Color{10, 20, 30, 255};
    custom.setStyle(ComponentType::ListDialog, listStyle);
    manager.setTheme(custom);
    manager.update();
    manager.cleanup();
    manager.render();

    px = readPixel(sampleX, sampleY);
    REQUIRE(px[3] > 200);
    REQUIRE(px[0] == 10);
    REQUIRE(px[1] == 20);
    REQUIRE(px[2] == 30);

    manager.setTheme(ThemePresets::createLightTheme());
    manager.update();
    manager.cleanup();
    manager.render();
    REQUIRE(dlg->isOpen());
    REQUIRE(dlg->getListView()->getItemCount() == 3);
}

TEST_CASE("ListDialog - create helper", "[list_dialog]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    ListDialog* dlg = ListDialog::create(manager, "Create", "Prompt", {
        {"one", "One", true, false},
        {"two", "Two", true, true},
    });
    REQUIRE(dlg != nullptr);
    REQUIRE(dlg->isOpen());
    REQUIRE(dlg->isOverlay());
    REQUIRE(dlg->getTitle() == "Create");
    REQUIRE(dlg->getPrompt() == "Prompt");
    REQUIRE(dlg->getSelectedId() == std::optional<std::string>{"two"});
    REQUIRE(manager.getKeyboardFocus() == dlg->getListView());
    REQUIRE(dlg->getX() == (800 - ListDialog::kDefaultWidth) / 2);
    REQUIRE(dlg->getY() == (600 - ListDialog::kDefaultHeight) / 2);
}
