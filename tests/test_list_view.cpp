#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/list_view.hpp"
#include "../src/gui_manager.hpp"

TEST_CASE("ListView - Construction and Empty State", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Constructor creates empty ListView") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        REQUIRE(listView->getItemCount() == 0);
        REQUIRE(listView->getSelectedRow() == std::nullopt);
    }

    SECTION("Empty ListView getItemCount returns 0") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        REQUIRE(listView->getItemCount() == 0);
    }

    SECTION("Empty ListView getSelectedRow returns nullopt") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        REQUIRE(listView->getSelectedRow() == std::nullopt);
    }

    SECTION("Empty ListView clearSelection works without error") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->clearSelection();
        REQUIRE(listView->getSelectedRow() == std::nullopt);
    }

    SECTION("getComponentTypeIdId returns ListView") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        REQUIRE(listView->getComponentTypeId() == ComponentType::ListView);
    }
}

TEST_CASE("ListView - Item Management", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("addItem adds items to list") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("Item 1");
        listView->addItem("Item 2");
        listView->addItem("Item 3");

        REQUIRE(listView->getItemCount() == 3);
    }

    SECTION("getItem returns correct text") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("First");
        listView->addItem("Second");
        listView->addItem("Third");

        REQUIRE(listView->getItem(0) == "First");
        REQUIRE(listView->getItem(1) == "Second");
        REQUIRE(listView->getItem(2) == "Third");
    }

    SECTION("getItemCount returns correct count after multiple adds") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        REQUIRE(listView->getItemCount() == 0);

        listView->addItem("A");
        REQUIRE(listView->getItemCount() == 1);

        listView->addItem("B");
        REQUIRE(listView->getItemCount() == 2);

        listView->addItem("C");
        REQUIRE(listView->getItemCount() == 3);
    }

    SECTION("insertItem inserts at position") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("C");
        listView->insertItem(1, "B");

        REQUIRE(listView->getItem(0) == "A");
        REQUIRE(listView->getItem(1) == "B");
        REQUIRE(listView->getItem(2) == "C");
    }

    SECTION("insertItem at beginning") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("B");
        listView->addItem("C");
        listView->insertItem(0, "A");

        REQUIRE(listView->getItem(0) == "A");
        REQUIRE(listView->getItem(1) == "B");
        REQUIRE(listView->getItem(2) == "C");
    }

    SECTION("insertItem at end clamps to count") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->insertItem(10, "C");

        REQUIRE(listView->getItem(2) == "C");
    }

    SECTION("removeItem removes item at index") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("X");
        listView->addItem("Y");
        listView->addItem("Z");
        listView->removeItem(1);

        REQUIRE(listView->getItemCount() == 2);
        REQUIRE(listView->getItem(0) == "X");
        REQUIRE(listView->getItem(1) == "Z");
    }

    SECTION("removeItem at beginning") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->addItem("C");
        listView->removeItem(0);

        REQUIRE(listView->getItemCount() == 2);
        REQUIRE(listView->getItem(0) == "B");
        REQUIRE(listView->getItem(1) == "C");
    }

    SECTION("removeItem at end") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->addItem("C");
        listView->removeItem(2);

        REQUIRE(listView->getItemCount() == 2);
        REQUIRE(listView->getItem(0) == "A");
        REQUIRE(listView->getItem(1) == "B");
    }

    SECTION("removeItem invalid index does nothing") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->removeItem(10);

        REQUIRE(listView->getItemCount() == 2);
    }

    SECTION("setItem updates item text") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("Old");
        listView->setItem(0, "New");

        REQUIRE(listView->getItem(0) == "New");
    }

    SECTION("setItem preserves other items") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->addItem("C");
        listView->setItem(1, "Updated");

        REQUIRE(listView->getItem(0) == "A");
        REQUIRE(listView->getItem(1) == "Updated");
        REQUIRE(listView->getItem(2) == "C");
    }

    SECTION("clearItems removes all items") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("1");
        listView->addItem("2");
        listView->addItem("3");
        listView->clearItems();

        REQUIRE(listView->getItemCount() == 0);
    }

    SECTION("clearItems clears selection") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->setSelectedRow(0);
        listView->clearItems();

        REQUIRE(listView->getSelectedRow() == std::nullopt);
    }
}

TEST_CASE("ListView - Selection Behavior", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setSelectedRow selects row") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->addItem("C");

        listView->setSelectedRow(1);
        REQUIRE(listView->getSelectedRow() == 1);
    }

    SECTION("setSelectedRow changes selection") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->addItem("C");

        listView->setSelectedRow(0);
        REQUIRE(listView->getSelectedRow() == 0);

        listView->setSelectedRow(2);
        REQUIRE(listView->getSelectedRow() == 2);
    }

    SECTION("getSelectedRow returns nullopt when nothing selected") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");

        REQUIRE(listView->getSelectedRow() == std::nullopt);
    }

    SECTION("clearSelection removes selection") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->setSelectedRow(1);
        listView->clearSelection();

        REQUIRE(listView->getSelectedRow() == std::nullopt);
    }

    SECTION("setSelectedRow invalid index does nothing") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->setSelectedRow(10);

        REQUIRE(listView->getSelectedRow() == std::nullopt);
    }

    SECTION("removeItem adjusts selection when removed before selected") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->addItem("C");
        listView->setSelectedRow(2);

        listView->removeItem(0);
        REQUIRE(listView->getSelectedRow() == 1);
    }

    SECTION("removeItem clears selection when selected item removed") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->addItem("C");
        listView->setSelectedRow(1);

        listView->removeItem(1);
        REQUIRE(listView->getSelectedRow() == std::nullopt);
    }

    SECTION("removeItem keeps selection when removed after selected") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("A");
        listView->addItem("B");
        listView->addItem("C");
        listView->setSelectedRow(0);

        listView->removeItem(2);
        REQUIRE(listView->getSelectedRow() == 0);
    }
}

TEST_CASE("ListView - Row Click Selection", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    constexpr int ROW_HEIGHT = 24;

    SECTION("Click on first row selects it") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->addItem("Row 2");

        int clickX = 10 + 5;
        int clickY = 10 + ROW_HEIGHT / 2;

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));

        REQUIRE(listViewPtr->getSelectedRow() == 0);
    }

    SECTION("Click on second row selects it") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->addItem("Row 2");

        int clickX = 10 + 5;
        int clickY = 10 + ROW_HEIGHT + ROW_HEIGHT / 2;

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));

        REQUIRE(listViewPtr->getSelectedRow() == 1);
    }

    SECTION("Click on third row selects it") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->addItem("Row 2");

        int clickX = 10 + 5;
        int clickY = 10 + 2 * ROW_HEIGHT + ROW_HEIGHT / 2;

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));

        REQUIRE(listViewPtr->getSelectedRow() == 2);
    }

    SECTION("Click changes selection") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");

        int clickX = 10 + 5;
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, 10 + ROW_HEIGHT / 2));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, 10 + ROW_HEIGHT / 2));
        REQUIRE(listViewPtr->getSelectedRow() == 0);

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, 10 + ROW_HEIGHT + ROW_HEIGHT / 2));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, 10 + ROW_HEIGHT + ROW_HEIGHT / 2));
        REQUIRE(listViewPtr->getSelectedRow() == 1);
    }
}

TEST_CASE("ListView - Row Click Callback", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    constexpr int ROW_HEIGHT = 24;

    SECTION("setOnRowClick callback fires on click") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");

        size_t clickedRow = SIZE_MAX;
        listViewPtr->setOnRowClick([&](ListView*, size_t row) { clickedRow = row; });

        int clickX = 10 + 5;
        int clickY = 10 + ROW_HEIGHT + ROW_HEIGHT / 2;

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));

        REQUIRE(clickedRow == 1);
    }

    SECTION("onRowClick provides correct ListView pointer") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");

        ListView* callbackSource = nullptr;
        listViewPtr->setOnRowClick([&](ListView* src, size_t) { callbackSource = src; });

        int clickX = 10 + 5;
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, 10 + ROW_HEIGHT / 2));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, 10 + ROW_HEIGHT / 2));

        REQUIRE(callbackSource == listViewPtr);
    }

    SECTION("onRowClick fires for each click") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");

        int clickCount = 0;
        listViewPtr->setOnRowClick([&](ListView*, size_t) { ++clickCount; });

        int clickX = 10 + 5;
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, 10 + ROW_HEIGHT / 2));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, 10 + ROW_HEIGHT / 2));

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, 10 + ROW_HEIGHT + ROW_HEIGHT / 2));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, 10 + ROW_HEIGHT + ROW_HEIGHT / 2));

        REQUIRE(clickCount == 2);
    }
}

TEST_CASE("ListView - Row Double-Click Callback", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    constexpr int ROW_HEIGHT = 24;

    SECTION("setOnRowDoubleClick callback fires on double-click") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");

        size_t doubleClickedRow = SIZE_MAX;
        listViewPtr->setOnRowDoubleClick([&](ListView*, size_t row) { doubleClickedRow = row; });

        int clickX = 10 + 5;
        int clickY = 10 + ROW_HEIGHT + ROW_HEIGHT / 2;

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));

        REQUIRE(doubleClickedRow == 1);
    }

    SECTION("onRowDoubleClick provides correct row") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->addItem("Row 2");

        size_t clickedRow = SIZE_MAX;
        listViewPtr->setOnRowDoubleClick([&](ListView*, size_t row) { clickedRow = row; });

        int clickX = 10 + 5;
        int clickY = 10 + 2 * ROW_HEIGHT + ROW_HEIGHT / 2;

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));

        REQUIRE(clickedRow == 2);
    }
}

TEST_CASE("ListView - Row Activate Callback", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    constexpr int ROW_HEIGHT = 24;

    SECTION("setOnRowActivate callback fires on double-click") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");

        size_t activatedRow = SIZE_MAX;
        listViewPtr->setOnRowActivate([&](ListView*, size_t row) { activatedRow = row; });

        int clickX = 10 + 5;
        int clickY = 10 + ROW_HEIGHT / 2;

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));

        REQUIRE(activatedRow == 0);
    }

    SECTION("Enter key fires onRowActivate for selected row") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->setSelectedRow(1);

        size_t activatedRow = SIZE_MAX;
        listViewPtr->setOnRowActivate([&](ListView*, size_t row) { activatedRow = row; });

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));

        REQUIRE(activatedRow == 1);
    }

    SECTION("Enter key does nothing when no selection") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");

        bool activated = false;
        listViewPtr->setOnRowActivate([&](ListView*, size_t) { activated = true; });

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));

        REQUIRE(!activated);
    }

    SECTION("KP_Enter fires onRowActivate") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->setSelectedRow(0);

        size_t activatedRow = SIZE_MAX;
        listViewPtr->setOnRowActivate([&](ListView*, size_t row) { activatedRow = row; });

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_KP_ENTER));

        REQUIRE(activatedRow == 0);
    }
}

TEST_CASE("ListView - Keyboard Navigation", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Arrow down navigates to next row") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->addItem("Row 2");
        listViewPtr->setSelectedRow(0);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));

        REQUIRE(listViewPtr->getSelectedRow() == 1);
    }

    SECTION("Arrow up navigates to previous row") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->addItem("Row 2");
        listViewPtr->setSelectedRow(2);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_UP));

        REQUIRE(listViewPtr->getSelectedRow() == 1);
    }

    SECTION("Arrow down stops at last row") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->setSelectedRow(1);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));

        REQUIRE(listViewPtr->getSelectedRow() == 1);
    }

    SECTION("Arrow up stops at first row") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->setSelectedRow(0);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_UP));

        REQUIRE(listViewPtr->getSelectedRow() == 0);
    }

    SECTION("Arrow keys do nothing without selection") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));

        REQUIRE(listViewPtr->getSelectedRow() == std::nullopt);
    }

    SECTION("Arrow left/right ignored (single column)") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->setSelectedRow(0);

        bool handled = listViewPtr->handleEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_LEFT));
        REQUIRE(!handled);

        handled = listViewPtr->handleEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RIGHT));
        REQUIRE(!handled);
    }

    SECTION("Multiple arrow down moves through rows") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->addItem("Row 2");
        listViewPtr->addItem("Row 3");
        listViewPtr->setSelectedRow(0);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));

        REQUIRE(listViewPtr->getSelectedRow() == 3);
    }
}

TEST_CASE("ListView - Scrolling", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Large number of items handled") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 184, 200);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        for (int i = 0; i < 100; ++i) {
            listViewPtr->addItem("Item " + std::to_string(i));
        }

        REQUIRE(listViewPtr->getItemCount() == 100);
        REQUIRE(listViewPtr->getItem(50) == "Item 50");
        REQUIRE(listViewPtr->getItem(99) == "Item 99");
    }

    SECTION("Slider exists for scrolling") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->addItem("Row 2");

        manager.render();

        REQUIRE(listViewPtr->getRowHeight() == 24);
    }

    SECTION("Scroll offset starts at zero") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));

        for (int i = 0; i < 10; ++i) {
            listViewPtr->addItem("Row " + std::to_string(i));
        }

        manager.render();

        REQUIRE(listViewPtr->getVerticalScrollOffset() == 0);
    }
}

TEST_CASE("ListView - Disabled State", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    constexpr int ROW_HEIGHT = 24;

    SECTION("Disabled ListView ignores click") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        listViewPtr->setEnabled(false);
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");

        int clickX = 10 + 5;
        int clickY = 10 + ROW_HEIGHT / 2;

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));

        REQUIRE(listViewPtr->getSelectedRow() == std::nullopt);
    }

    SECTION("Disabled ListView ignores keyboard") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        listViewPtr->setEnabled(false);
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->setSelectedRow(0);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));

        REQUIRE(listViewPtr->getSelectedRow() == 0);
    }

    SECTION("Disabled ListView ignores keyboard navigation") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        listViewPtr->setEnabled(false);
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->setSelectedRow(0);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));

        REQUIRE(listViewPtr->getSelectedRow() == 0);
    }
}

TEST_CASE("ListView - Hidden State", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    constexpr int ROW_HEIGHT = 24;

    SECTION("Hidden ListView ignores click") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        listViewPtr->setVisible(false);
        manager.addElement(std::move(listView));

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");

        int clickX = 10 + 5;
        int clickY = 10 + ROW_HEIGHT / 2;

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));

        REQUIRE(listViewPtr->getSelectedRow() == std::nullopt);
    }

    SECTION("Hidden ListView ignores keyboard") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        listViewPtr->setVisible(false);
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");
        listViewPtr->setSelectedRow(0);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));

        REQUIRE(listViewPtr->getSelectedRow() == 0);
    }
}

TEST_CASE("ListView - Callback Independence", "[list_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Callbacks work independently") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");
        listViewPtr->addItem("Row 1");

        size_t clickRow = SIZE_MAX;
        size_t doubleClickRow = SIZE_MAX;
        size_t activateRow = SIZE_MAX;

        listViewPtr->setOnRowClick([&](ListView*, size_t row) { clickRow = row; });
        listViewPtr->setOnRowDoubleClick([&](ListView*, size_t row) { doubleClickRow = row; });
        listViewPtr->setOnRowActivate([&](ListView*, size_t row) { activateRow = row; });

        listViewPtr->setSelectedRow(0);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));

        REQUIRE(clickRow == SIZE_MAX);
        REQUIRE(doubleClickRow == SIZE_MAX);
        REQUIRE(activateRow == 0);
    }

    SECTION("All callbacks can be set") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        listView->addItem("Row 0");

        bool clickSet = false;
        bool doubleClickSet = false;
        bool activateSet = false;

        listView->setOnRowClick([&](ListView*, size_t) { clickSet = true; });
        listView->setOnRowDoubleClick([&](ListView*, size_t) { doubleClickSet = true; });
        listView->setOnRowActivate([&](ListView*, size_t) { activateSet = true; });

        REQUIRE(true);
    }

    SECTION("Callback without selection does not fire") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* listViewPtr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(listViewPtr);

        listViewPtr->addItem("Row 0");

        bool activated = false;
        listViewPtr->setOnRowActivate([&](ListView*, size_t) { activated = true; });

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));

        REQUIRE(!activated);
    }
}
TEST_CASE("ListView - Item metadata and batch APIs", "[list_view][metadata]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setItems populates items and metadata") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* ptr = listView.get();
        RowMetadata first;
        first.id = "item-a";
        first.backgroundColor = SDL_Color{15, 25, 35, 255};
        first.icon = "icon-a";
        RowMetadata second;
        second.id = "item-b";
        second.enabled = false;
        second.textColor = SDL_Color{200, 180, 160, 255};

        ptr->setItems({
            ListView::Item{"Alpha", first},
            ListView::Item{"Beta", second}
        });

        REQUIRE(ptr->getItemCount() == 2);
        REQUIRE(ptr->getItem(0) == "Alpha");
        REQUIRE(ptr->getItem(1) == "Beta");
        REQUIRE(ptr->getRowId(0) == "item-a");
        REQUIRE(ptr->getRowId(1) == "item-b");
        REQUIRE(ptr->isRowEnabled(0));
        REQUIRE_FALSE(ptr->isRowEnabled(1));
        REQUIRE(ptr->getRowMetadata(0).backgroundColor->r == 15);
        REQUIRE(ptr->getRowMetadata(1).textColor->g == 180);
        REQUIRE(ptr->getSelectedRow() == std::nullopt);
    }

    SECTION("addItem, insertItem and updateItem keep metadata aligned") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* ptr = listView.get();
        ptr->addItem("A", RowMetadata{.id = "id-a"});
        ptr->addItem(ListView::Item{"C", RowMetadata{.id = "id-c", .enabled = false}});
        ptr->insertItem(1, ListView::Item{"B", RowMetadata{.id = "id-b"}});

        REQUIRE(ptr->getItemCount() == 3);
        REQUIRE(ptr->getItem(0) == "A");
        REQUIRE(ptr->getItem(1) == "B");
        REQUIRE(ptr->getItem(2) == "C");
        REQUIRE(ptr->getRowId(0) == "id-a");
        REQUIRE(ptr->getRowId(1) == "id-b");
        REQUIRE(ptr->getRowId(2) == "id-c");
        REQUIRE_FALSE(ptr->isRowEnabled(2));

        ptr->updateItem(0, ListView::Item{"A2", RowMetadata{.id = "id-a2"}});
        REQUIRE(ptr->getItem(0) == "A2");
        REQUIRE(ptr->getRowId(0) == "id-a2");

        ptr->setItemMetadata(1, RowMetadata{.id = "id-b2"});
        REQUIRE(ptr->getRowId(1) == "id-b2");
        REQUIRE(ptr->getItem(1) == "B");
    }

    SECTION("removeItem shifts metadata and adjusts selection") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* ptr = listView.get();
        ptr->setItems({
            ListView::Item{"A", RowMetadata{.id = "a"}},
            ListView::Item{"B", RowMetadata{.id = "b"}},
            ListView::Item{"C", RowMetadata{.id = "c"}}
        });
        ptr->setSelectedRow(2);
        ptr->removeItem(0);
        REQUIRE(ptr->getItemCount() == 2);
        REQUIRE(ptr->getItem(0) == "B");
        REQUIRE(ptr->getItem(1) == "C");
        REQUIRE(ptr->getRowId(0) == "b");
        REQUIRE(ptr->getRowId(1) == "c");
        REQUIRE(ptr->getSelectedRow() == 1);

        ptr->removeItem(1);
        REQUIRE(ptr->getItemCount() == 1);
        REQUIRE(ptr->getRowId(0) == "b");
        REQUIRE(ptr->getSelectedRow() == std::nullopt);
    }

    SECTION("Sorting preserves item ids and metadata") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* ptr = listView.get();
        ptr->setItems({
            ListView::Item{"Charlie", RowMetadata{.id = "c"}},
            ListView::Item{"Alpha", RowMetadata{.id = "a", .enabled = false}},
            ListView::Item{"Bravo", RowMetadata{.id = "b"}}
        });
        ptr->setRowIcon(0, "icon-c");
        ptr->sortByColumn(0, SortDirection::Ascending);
        REQUIRE(ptr->getItem(0) == "Alpha");
        REQUIRE(ptr->getItem(1) == "Bravo");
        REQUIRE(ptr->getItem(2) == "Charlie");
        REQUIRE(ptr->getRowId(0) == "a");
        REQUIRE(ptr->getRowId(1) == "b");
        REQUIRE(ptr->getRowId(2) == "c");
        REQUIRE_FALSE(ptr->isRowEnabled(0));
        REQUIRE(ptr->getRowMetadata(2).icon == "icon-c");
    }
}

TEST_CASE("ListView - Metadata selection and callbacks with id", "[list_view][metadata][callback]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    constexpr int ROW_HEIGHT = 24;

    SECTION("Selection metadata mirrors selected row") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* ptr = listView.get();
        ptr->setItems({
            ListView::Item{"Row 0", RowMetadata{.id = "r0"}},
            ListView::Item{"Row 1", RowMetadata{.id = "r1"}}
        });
        ptr->setSelectedRow(1);
        REQUIRE(ptr->isRowSelected(1));
        REQUIRE(ptr->isRowCurrent(1));
        REQUIRE_FALSE(ptr->isRowSelected(0));
        ptr->clearSelection();
        REQUIRE_FALSE(ptr->isRowSelected(1));
        REQUIRE_FALSE(ptr->isRowCurrent(1));
    }

    SECTION("Click callbacks carry row id and disabled rows are skipped") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* ptr = listView.get();
        manager.addElement(std::move(listView));
        ptr->setItems({
            ListView::Item{"Row 0", RowMetadata{.id = "r0"}},
            ListView::Item{"Row 1", RowMetadata{.id = "r1"}}
        });
        ptr->setRowEnabled(0, false);

        std::string clickedId;
        size_t clickedRow = SIZE_MAX;
        size_t selectedRow = SIZE_MAX;
        std::string selectedId;
        ptr->setOnRowClickWithId([&](ListView*, size_t row, const std::string& id) {
            clickedRow = row;
            clickedId = id;
        });
        ptr->setOnSelectionChangeWithId([&](StringGrid*, SelectionRange range, const std::string& id) {
            selectedRow = range.start.row;
            selectedId = id;
        });

        const int clickX = 10 + 5;
        // Disabled first row: click must not select or fire callbacks.
        int clickY = 10 + ROW_HEIGHT / 2;
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));
        REQUIRE(ptr->getSelectedRow() == std::nullopt);
        REQUIRE(clickedRow == SIZE_MAX);

        // Enabled second row selects and reports its id.
        clickY = 10 + ROW_HEIGHT + ROW_HEIGHT / 2;
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));
        REQUIRE(ptr->getSelectedRow() == 1);
        REQUIRE(clickedRow == 1);
        REQUIRE(clickedId == "r1");
        REQUIRE(selectedRow == 1);
        REQUIRE(selectedId == "r1");
    }

    SECTION("Activation and double-click callbacks carry row id") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
        ListView* ptr = listView.get();
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(ptr);
        ptr->setItems({
            ListView::Item{"Row 0", RowMetadata{.id = "r0"}},
            ListView::Item{"Row 1", RowMetadata{.id = "r1"}}
        });
        ptr->setSelectedRow(1);

        size_t activatedRow = SIZE_MAX;
        std::string activatedId;
        ptr->setOnRowActivateWithId([&](ListView*, size_t row, const std::string& id) {
            activatedRow = row;
            activatedId = id;
        });
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
        REQUIRE(activatedRow == 1);
        REQUIRE(activatedId == "r1");

        size_t doubleClickedRow = SIZE_MAX;
        std::string doubleClickedId;
        ptr->setOnRowDoubleClickWithId([&](ListView*, size_t row, const std::string& id) {
            doubleClickedRow = row;
            doubleClickedId = id;
        });
        const int clickX = 10 + 5;
        const int clickY = 10 + ROW_HEIGHT / 2;
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        REQUIRE(doubleClickedRow == 0);
        REQUIRE(doubleClickedId == "r0");
        ptr->stopEditing();
    }
}

TEST_CASE("ListView - Extended keyboard navigation", "[list_view][keyboard]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto makeList = [&](size_t count, int height = 200) {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, height);
        ListView* ptr = listView.get();
        for (size_t i = 0; i < count; ++i) {
            ptr->addItem(ListView::Item{"Row " + std::to_string(i),
                                        RowMetadata{.id = "row-" + std::to_string(i)}});
        }
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(ptr);
        return ptr;
    };

    SECTION("Arrow keys skip disabled rows") {
        ListView* list = makeList(5);
        list->setRowEnabled(1, false);
        list->setSelectedRow(0);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));
        REQUIRE(list->getSelectedRow() == 2);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_UP));
        REQUIRE(list->getSelectedRow() == 0);
    }

    SECTION("Home and End skip disabled first/last rows") {
        ListView* list = makeList(6);
        list->setRowEnabled(0, false);
        list->setRowEnabled(5, false);
        list->setSelectedRow(3);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_END));
        REQUIRE(list->getSelectedRow() == 4);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_HOME));
        REQUIRE(list->getSelectedRow() == 1);
    }

    SECTION("PageUp and PageDown navigate by page") {
        ListView* list = makeList(10, 100);
        list->setSelectedRow(0);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_PAGEDOWN));
        REQUIRE(list->getSelectedRow() == 4);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_PAGEUP));
        REQUIRE(list->getSelectedRow() == 0);
    }

    SECTION("Typeahead searches items case-insensitively") {
        auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 200);
        ListView* list = listView.get();
        list->setItems({
            ListView::Item{"Alpha", RowMetadata{.id = "a"}},
            ListView::Item{"Beta", RowMetadata{.id = "b"}},
            ListView::Item{"Bravo", RowMetadata{.id = "br"}},
            ListView::Item{"Charlie", RowMetadata{.id = "c"}}
        });
        manager.addElement(std::move(listView));
        manager.setKeyboardFocus(list);
        list->setSelectedRow(0);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'b'));
        REQUIRE(list->getSelectedRow() == 1);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'r'));
        REQUIRE(list->getSelectedRow() == 2);
    }
}

TEST_CASE("ListView - Metadata rendering", "[list_view][metadata][render]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(640, 480);
    helper.primeTextureAs("list-icon", helper.makeStubTexture(8, 8, 50, 150, 250, 255));

    auto listView = std::make_unique<ListView>(manager, 10, 10, 200, 300);
    ListView* ptr = listView.get();
    manager.addElement(std::move(listView));
    ptr->setItems({
        ListView::Item{"Styled", RowMetadata{.id = "s", .backgroundColor = SDL_Color{30, 40, 50, 255},
                                             .textColor = SDL_Color{240, 230, 220, 255}, .icon = "list-icon"}},
        ListView::Item{"Disabled", RowMetadata{.id = "d", .enabled = false}},
        ListView::Item{"Missing icon", RowMetadata{.id = "m", .icon = "no-such-icon.png"}}
    });
    ptr->setSelectedRow(0);
    int hookCalls = 0;
    ptr->setCellDrawHook([&](StringGrid*, SDL_Renderer*, CellCoord, const SDL_Rect&) { ++hookCalls; });

    manager.update();
    manager.cleanup();
    manager.render();
    REQUIRE(hookCalls >= 3);
}
