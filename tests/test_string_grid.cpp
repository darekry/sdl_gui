#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/string_grid.hpp"
#include "../src/gui_manager.hpp"

TEST_CASE("StringGrid - Construction", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Default construction creates empty grid") {
        StringGrid grid(manager, 10, 10, 400, 300);
        REQUIRE(grid.getRowCount() == 0);
        REQUIRE(grid.getColumnCount() == 0);
    }

    SECTION("Construction with initial rows and columns") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 3);
        REQUIRE(grid.getRowCount() == 5);
        REQUIRE(grid.getColumnCount() == 3);
    }

    SECTION("Construction with zero initial dimensions") {
        StringGrid grid(manager, 10, 10, 400, 300, 0, 0);
        REQUIRE(grid.getRowCount() == 0);
        REQUIRE(grid.getColumnCount() == 0);
    }

    SECTION("getComponentTypeIdId returns StringGrid") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        REQUIRE(grid.getComponentTypeId() == ComponentType::StringGrid);
    }
}

TEST_CASE("StringGrid - Data Management", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setRowCount increases row count") {
        StringGrid grid(manager, 10, 10, 400, 300, 2, 2);
        grid.setRowCount(5);
        REQUIRE(grid.getRowCount() == 5);
        REQUIRE(grid.getColumnCount() == 2);
    }

    SECTION("setRowCount decreases row count") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 2);
        grid.setCellText(0, 0, "Data");
        grid.setRowCount(2);
        REQUIRE(grid.getRowCount() == 2);
    }

    SECTION("setRowCount to zero clears rows") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setRowCount(0);
        REQUIRE(grid.getRowCount() == 0);
        REQUIRE(grid.getColumnCount() == 3);
    }

    SECTION("setColumnCount increases column count") {
        StringGrid grid(manager, 10, 10, 400, 300, 2, 2);
        grid.setColumnCount(5);
        REQUIRE(grid.getColumnCount() == 5);
        REQUIRE(grid.getRowCount() == 2);
    }

    SECTION("setColumnCount decreases column count") {
        StringGrid grid(manager, 10, 10, 400, 300, 2, 5);
        grid.setCellText(0, 0, "Data");
        grid.setColumnCount(2);
        REQUIRE(grid.getColumnCount() == 2);
    }

    SECTION("setColumnCount to zero clears columns") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setColumnCount(0);
        REQUIRE(grid.getColumnCount() == 0);
        REQUIRE(grid.getRowCount() == 3);
    }

    SECTION("getRowCount returns current value") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        REQUIRE(grid.getRowCount() == 3);
        grid.setRowCount(7);
        REQUIRE(grid.getRowCount() == 7);
    }

    SECTION("getColumnCount returns current value") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        REQUIRE(grid.getColumnCount() == 3);
        grid.setColumnCount(7);
        REQUIRE(grid.getColumnCount() == 7);
    }

    SECTION("setCellText stores cell content") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setCellText(1, 2, "Hello");
        REQUIRE(grid.getCellText(1, 2) == "Hello");
    }

    SECTION("getCellText returns empty for unset cells") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        REQUIRE(grid.getCellText(1, 1).empty());
    }

    SECTION("setCellText overwrites previous content") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setCellText(0, 0, "First");
        grid.setCellText(0, 0, "Second");
        REQUIRE(grid.getCellText(0, 0) == "Second");
    }

    SECTION("clear removes all data but preserves column count") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 3);
        grid.setCellText(0, 0, "Data1");
        grid.setCellText(1, 1, "Data2");
        grid.setCellText(2, 2, "Data3");
        
        grid.clear();
        
        REQUIRE(grid.getRowCount() == 0);
        REQUIRE(grid.getColumnCount() == 3);
    }

    SECTION("clear removes selection") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 3);
        grid.setSelectedCell(2, 1);
        REQUIRE(grid.getSelectedCell().has_value());
        
        grid.clear();
        
        REQUIRE_FALSE(grid.getSelectedCell().has_value());
    }
}

TEST_CASE("StringGrid - Headers", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setColumnHeader stores header text") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setColumnHeader(0, "Name");
        grid.setColumnHeader(1, "Age");
        grid.setColumnHeader(2, "City");
    }

    SECTION("setShowColumnHeaders toggles visibility") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setShowColumnHeaders(true);
        grid.setShowColumnHeaders(false);
    }

    SECTION("setShowRowHeaders toggles visibility") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setShowRowHeaders(true);
        grid.setShowRowHeaders(false);
    }
}

TEST_CASE("StringGrid - Selection", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setSelectedCell marks cell as selected") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        grid.setSelectedCell(2, 3);
        
        auto selected = grid.getSelectedCell();
        REQUIRE(selected.has_value());
        REQUIRE(selected->row == 2);
        REQUIRE(selected->col == 3);
    }

    SECTION("getSelectedCell returns empty when no selection") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        REQUIRE_FALSE(grid.getSelectedCell().has_value());
    }

    SECTION("setSelectionRange marks range as selected") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        grid.setSelectionRange(1, 1, 3, 3);
        
        auto range = grid.getSelectionRange();
        REQUIRE(range.has_value());
        REQUIRE(range->start.row == 1);
        REQUIRE(range->start.col == 1);
        REQUIRE(range->end.row == 3);
        REQUIRE(range->end.col == 3);
    }

    SECTION("getSelectionRange returns empty when no range selected") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        REQUIRE_FALSE(grid.getSelectionRange().has_value());
    }

    SECTION("clearSelection removes single cell selection") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        grid.setSelectedCell(2, 3);
        grid.clearSelection();
        
        REQUIRE_FALSE(grid.getSelectedCell().has_value());
    }

    SECTION("clearSelection removes range selection") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        grid.setSelectionRange(1, 1, 3, 3);
        grid.clearSelection();
        
        REQUIRE_FALSE(grid.getSelectionRange().has_value());
    }

    SECTION("Selection range stored as-is (start and end preserved)") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        grid.setSelectionRange(3, 3, 1, 1);
        
        auto range = grid.getSelectionRange();
        REQUIRE(range.has_value());
        REQUIRE(range->start.row == 3);
        REQUIRE(range->start.col == 3);
        REQUIRE(range->end.row == 1);
        REQUIRE(range->end.col == 1);
    }

    SECTION("Shrinking rows clamps selected cell and selection metadata") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 3);
        grid.setSelectedCell(4, 2);
        int callbacks = 0;
        grid.setOnSelectionChange([&](StringGrid*, SelectionRange) { ++callbacks; });
        grid.setOnSelectionChangeWithId([&](StringGrid*, SelectionRange, const std::string&) {
            ++callbacks;
        });

        grid.setRowCount(2);

        auto selected = grid.getSelectedCell();
        REQUIRE(selected.has_value());
        REQUIRE(selected->row == 1);
        REQUIRE(selected->col == 2);
        auto range = grid.getSelectionRange();
        REQUIRE(range.has_value());
        REQUIRE(range->start.row == 1);
        REQUIRE(range->end.row == 1);
        REQUIRE(grid.isRowSelected(1));
        REQUIRE(grid.isRowCurrent(1));
        REQUIRE_FALSE(grid.isRowSelected(0));
        REQUIRE_FALSE(grid.isRowCurrent(0));
        REQUIRE(callbacks == 0);
    }

    SECTION("Shrinking rows clamps selection ranges") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 3);
        grid.setSelectionRange(3, 1, 4, 2);

        grid.setRowCount(2);

        auto range = grid.getSelectionRange();
        REQUIRE(range.has_value());
        REQUIRE(range->start.row == 1);
        REQUIRE(range->start.col == 1);
        REQUIRE(range->end.row == 1);
        REQUIRE(range->end.col == 2);
        REQUIRE(grid.getSelectedCell()->row == 1);
        REQUIRE(grid.getSelectedCell()->col == 1);
        REQUIRE(grid.isRowSelected(1));
        REQUIRE(grid.isRowCurrent(1));
        REQUIRE_FALSE(grid.isRowSelected(0));
    }

    SECTION("Shrinking rows or columns to zero clears the selection") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 2);
        grid.setSelectedCell(1, 1);
        int callbacks = 0;
        grid.setOnSelectionChange([&](StringGrid*, SelectionRange) { ++callbacks; });
        grid.setRowCount(0);
        REQUIRE_FALSE(grid.getSelectedCell().has_value());
        REQUIRE_FALSE(grid.getSelectionRange().has_value());

        grid.setRowCount(3);
        grid.setSelectedCell(1, 1);
        callbacks = 0;
        grid.setColumnCount(0);
        REQUIRE_FALSE(grid.getSelectedCell().has_value());
        REQUIRE_FALSE(grid.getSelectionRange().has_value());
        REQUIRE(callbacks == 0);
    }

    SECTION("Shrinking columns clamps selected cell and range") {
        StringGrid grid(manager, 10, 10, 400, 300, 2, 4);
        grid.setSelectionRange(1, 2, 1, 3);

        grid.setColumnCount(2);

        auto selected = grid.getSelectedCell();
        REQUIRE(selected.has_value());
        REQUIRE(selected->row == 1);
        REQUIRE(selected->col == 1);
        auto range = grid.getSelectionRange();
        REQUIRE(range.has_value());
        REQUIRE(range->start.col == 1);
        REQUIRE(range->end.col == 1);
        REQUIRE(grid.isRowSelected(1));
        REQUIRE(grid.isRowCurrent(1));
    }
}

TEST_CASE("StringGrid - Editing", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setEditable enables editing") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        grid.setEditable(true);
        REQUIRE(grid.isEditable());
    }

    SECTION("setEditable disables editing") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        grid.setEditable(false);
        REQUIRE_FALSE(grid.isEditable());
    }

    SECTION("Default editable state is true") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        REQUIRE(grid.isEditable());
    }

    SECTION("startEditing begins cell edit mode") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        grid.startEditing(2, 2);
        REQUIRE(grid.isEditing());
    }

    SECTION("stopEditing ends edit mode") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        grid.startEditing(2, 2);
        grid.stopEditing();
        REQUIRE_FALSE(grid.isEditing());
    }

    SECTION("isEditing returns false initially") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        REQUIRE_FALSE(grid.isEditing());
    }

    SECTION("isOverlay returns true when editing") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        grid.startEditing(2, 2);
        REQUIRE(grid.isOverlay());
    }

    SECTION("isOverlay returns false when not editing") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        REQUIRE_FALSE(grid.isOverlay());
    }
}

TEST_CASE("StringGrid - Editing blocks grid typeahead and navigation",
          "[string_grid][editing]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto owned = std::make_unique<StringGrid>(manager, 10, 10, 400, 300, 3, 2);
    StringGrid* grid = owned.get();
    manager.addElement(std::move(owned));
    grid->setCellText(0, 0, "Alpha");
    grid->setCellText(1, 0, "Beta");
    grid->setCellText(2, 0, "Bravo");
    grid->setSelectedCell(1, 0);
    grid->startEditing(1, 0);
    REQUIRE(grid->isEditing());
    REQUIRE(manager.getKeyboardFocus() != grid);

    // TextInput leaves printable KEY_DOWN unconsumed (text arrives through
    // TEXT_INPUT). Neither the dispatcher path nor a direct grid delivery may
    // let typeahead or navigation change the row being edited.
    manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'b'));
    grid->handleEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'b'));
    grid->handleEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));
    REQUIRE(grid->getSelectedCell().has_value());
    REQUIRE(grid->getSelectedCell()->row == 1);
    REQUIRE(grid->getSelectedCell()->col == 0);

    // Text input still reaches the focused cell editor and edits the cell.
    manager.processEvent(helper.createTextInputEvent("x"));
    grid->stopEditing();
    REQUIRE_FALSE(grid->isEditing());
    REQUIRE(grid->getCellText(1, 0) == "xBeta");
}

TEST_CASE("StringGrid - Sorting", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("sortByColumn Ascending sorts text alphabetically") {
        StringGrid grid(manager, 10, 10, 400, 300, 4, 2);
        grid.setCellText(0, 0, "Charlie");
        grid.setCellText(1, 0, "Alpha");
        grid.setCellText(2, 0, "Bravo");
        grid.setCellText(3, 0, "Delta");
        
        grid.sortByColumn(0, SortDirection::Ascending);
        
        REQUIRE(grid.getCellText(0, 0) == "Alpha");
        REQUIRE(grid.getCellText(1, 0) == "Bravo");
        REQUIRE(grid.getCellText(2, 0) == "Charlie");
        REQUIRE(grid.getCellText(3, 0) == "Delta");
    }

    SECTION("sortByColumn Descending sorts text reverse alphabetically") {
        StringGrid grid(manager, 10, 10, 400, 300, 4, 2);
        grid.setCellText(0, 0, "Charlie");
        grid.setCellText(1, 0, "Alpha");
        grid.setCellText(2, 0, "Bravo");
        grid.setCellText(3, 0, "Delta");
        
        grid.sortByColumn(0, SortDirection::Descending);
        
        REQUIRE(grid.getCellText(0, 0) == "Delta");
        REQUIRE(grid.getCellText(1, 0) == "Charlie");
        REQUIRE(grid.getCellText(2, 0) == "Bravo");
        REQUIRE(grid.getCellText(3, 0) == "Alpha");
    }

    SECTION("sortByColumn Ascending sorts numbers numerically") {
        StringGrid grid(manager, 10, 10, 400, 300, 4, 2);
        grid.setCellText(0, 1, "30");
        grid.setCellText(1, 1, "10");
        grid.setCellText(2, 1, "20");
        grid.setCellText(3, 1, "5");
        
        grid.sortByColumn(1, SortDirection::Ascending);
        
        REQUIRE(grid.getCellText(0, 1) == "5");
        REQUIRE(grid.getCellText(1, 1) == "10");
        REQUIRE(grid.getCellText(2, 1) == "20");
        REQUIRE(grid.getCellText(3, 1) == "30");
    }

    SECTION("sortByColumn Descending sorts numbers reverse numerically") {
        StringGrid grid(manager, 10, 10, 400, 300, 4, 2);
        grid.setCellText(0, 1, "30");
        grid.setCellText(1, 1, "10");
        grid.setCellText(2, 1, "20");
        grid.setCellText(3, 1, "5");
        
        grid.sortByColumn(1, SortDirection::Descending);
        
        REQUIRE(grid.getCellText(0, 1) == "30");
        REQUIRE(grid.getCellText(1, 1) == "20");
        REQUIRE(grid.getCellText(2, 1) == "10");
        REQUIRE(grid.getCellText(3, 1) == "5");
    }

    SECTION("sortByColumn None does nothing") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 2);
        grid.setCellText(0, 0, "Charlie");
        grid.setCellText(1, 0, "Alpha");
        grid.setCellText(2, 0, "Bravo");
        
        grid.sortByColumn(0, SortDirection::None);
        
        REQUIRE(grid.getCellText(0, 0) == "Charlie");
        REQUIRE(grid.getCellText(1, 0) == "Alpha");
        REQUIRE(grid.getCellText(2, 0) == "Bravo");
    }

    SECTION("getSortDirection returns current direction") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        
        REQUIRE(grid.getSortDirection() == SortDirection::None);
        
        grid.sortByColumn(0, SortDirection::Ascending);
        REQUIRE(grid.getSortDirection() == SortDirection::Ascending);
        
        grid.sortByColumn(0, SortDirection::Descending);
        REQUIRE(grid.getSortDirection() == SortDirection::Descending);
        
        grid.sortByColumn(0, SortDirection::None);
        REQUIRE(grid.getSortDirection() == SortDirection::None);
    }

    SECTION("getSortColumn returns current sorted column") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        
        REQUIRE(grid.getSortColumn() == SIZE_MAX);
        
        grid.sortByColumn(1, SortDirection::Ascending);
        REQUIRE(grid.getSortColumn() == 1);
        
        grid.sortByColumn(2, SortDirection::Descending);
        REQUIRE(grid.getSortColumn() == 2);
    }
}

TEST_CASE("StringGrid - Custom Comparators", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setCustomComparator registers comparator") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        
        REQUIRE_FALSE(grid.hasCustomComparator(0));
        
        grid.setCustomComparator(0, [](const std::string& a, const std::string& b) {
            return a < b;
        });
        
        REQUIRE(grid.hasCustomComparator(0));
        REQUIRE_FALSE(grid.hasCustomComparator(1));
    }

    SECTION("clearCustomComparator removes specific comparator") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        
        grid.setCustomComparator(0, [](const std::string& a, const std::string& b) {
            return a < b;
        });
        
        REQUIRE(grid.hasCustomComparator(0));
        
        grid.clearCustomComparator(0);
        
        REQUIRE_FALSE(grid.hasCustomComparator(0));
    }

    SECTION("clearAllCustomComparators removes all comparators") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        
        grid.setCustomComparator(0, [](const std::string& a, const std::string& b) {
            return a < b;
        });
        grid.setCustomComparator(1, [](const std::string& a, const std::string& b) {
            return a > b;
        });
        
        REQUIRE(grid.hasCustomComparator(0));
        REQUIRE(grid.hasCustomComparator(1));
        
        grid.clearAllCustomComparators();
        
        REQUIRE_FALSE(grid.hasCustomComparator(0));
        REQUIRE_FALSE(grid.hasCustomComparator(1));
    }

    SECTION("Custom comparator is used for Ascending sort") {
        StringGrid grid(manager, 10, 10, 400, 300, 4, 2);
        
        grid.setCustomComparator(0, [](const std::string& a, const std::string& b) {
            return a.length() < b.length();
        });
        
        grid.setCellText(0, 0, "Elephant");
        grid.setCellText(1, 0, "Cat");
        grid.setCellText(2, 0, "Dog");
        grid.setCellText(3, 0, "Hippopotamus");
        
        grid.sortByColumn(0, SortDirection::Ascending);
        
        REQUIRE(grid.getCellText(0, 0).length() <= grid.getCellText(1, 0).length());
        REQUIRE(grid.getCellText(1, 0).length() <= grid.getCellText(2, 0).length());
        REQUIRE(grid.getCellText(2, 0).length() <= grid.getCellText(3, 0).length());
    }

    SECTION("Custom comparator is used for Descending sort") {
        StringGrid grid(manager, 10, 10, 400, 300, 4, 2);
        
        grid.setCustomComparator(0, [](const std::string& a, const std::string& b) {
            return a.length() < b.length();
        });
        
        grid.setCellText(0, 0, "Elephant");
        grid.setCellText(1, 0, "Cat");
        grid.setCellText(2, 0, "Hippopotamus");
        grid.setCellText(3, 0, "Dog");
        
        grid.sortByColumn(0, SortDirection::Descending);
        
        REQUIRE(grid.getCellText(0, 0).length() >= grid.getCellText(1, 0).length());
        REQUIRE(grid.getCellText(1, 0).length() >= grid.getCellText(2, 0).length());
        REQUIRE(grid.getCellText(2, 0).length() >= grid.getCellText(3, 0).length());
    }

    SECTION("Custom comparator overrides numeric detection") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 2);
        
        grid.setCustomComparator(1, [](const std::string& a, const std::string& b) {
            return a < b;
        });
        
        grid.setCellText(0, 1, "100");
        grid.setCellText(1, 1, "20");
        grid.setCellText(2, 1, "3");
        
        grid.sortByColumn(1, SortDirection::Ascending);
        
        REQUIRE(grid.getCellText(0, 1) == "100");
        REQUIRE(grid.getCellText(1, 1) == "20");
        REQUIRE(grid.getCellText(2, 1) == "3");
    }

    SECTION("No custom comparator uses default numeric sorting") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 2);
        
        grid.setCellText(0, 1, "30");
        grid.setCellText(1, 1, "10");
        grid.setCellText(2, 1, "20");
        
        grid.sortByColumn(1, SortDirection::Ascending);
        
        REQUIRE(grid.getCellText(0, 1) == "10");
        REQUIRE(grid.getCellText(1, 1) == "20");
        REQUIRE(grid.getCellText(2, 1) == "30");
    }
}

TEST_CASE("StringGrid - Geometry", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setColumnWidth sets column width") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setColumnWidth(0, 100);
        grid.setColumnWidth(1, 150);
        grid.setColumnWidth(2, 200);
    }

    SECTION("setRowHeight sets default row height") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setRowHeight(30);
        REQUIRE(grid.getRowHeight() == 30);
    }

    SECTION("setHeaderHeight sets header row height") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setHeaderHeight(40);
    }

    SECTION("setRowHeaderWidth sets row header column width") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setRowHeaderWidth(60);
    }

    SECTION("getRowHeight returns current value") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        REQUIRE(grid.getRowHeight() == 24);
        grid.setRowHeight(32);
        REQUIRE(grid.getRowHeight() == 32);
    }
}

TEST_CASE("StringGrid - Scrolling", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setHorizontalScrollEnabled toggles horizontal slider") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setHorizontalScrollEnabled(true);
        REQUIRE(grid.isHorizontalScrollEnabled());
        
        grid.setHorizontalScrollEnabled(false);
        REQUIRE_FALSE(grid.isHorizontalScrollEnabled());
    }

    SECTION("setVerticalScrollEnabled toggles vertical slider") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        grid.setVerticalScrollEnabled(true);
        REQUIRE(grid.isVerticalScrollEnabled());
        
        grid.setVerticalScrollEnabled(false);
        REQUIRE_FALSE(grid.isVerticalScrollEnabled());
    }

    SECTION("Horizontal scroll enabled by default") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        REQUIRE(grid.isHorizontalScrollEnabled());
    }

    SECTION("Vertical scroll enabled by default") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        REQUIRE(grid.isVerticalScrollEnabled());
    }

    SECTION("getVerticalScrollOffset returns current offset") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        REQUIRE(grid.getVerticalScrollOffset() == 0);
    }
}

TEST_CASE("CellCoord - Structure", "[string_grid]") {
    SECTION("Valid CellCoord returns isValid true") {
        CellCoord coord{2, 3};
        REQUIRE(coord.isValid());
    }

    SECTION("Invalid CellCoord returns isValid false") {
        CellCoord coord = CellCoord::invalid();
        REQUIRE_FALSE(coord.isValid());
    }

    SECTION("CellCoord equality comparison") {
        CellCoord a{2, 3};
        CellCoord b{2, 3};
        CellCoord c{3, 2};
        
        REQUIRE(a == b);
        REQUIRE_FALSE(a == c);
    }

    SECTION("CellCoord inequality comparison") {
        CellCoord a{2, 3};
        CellCoord b{3, 2};
        
        REQUIRE(a != b);
    }

    SECTION("invalid() creates invalid coordinate") {
        CellCoord coord = CellCoord::invalid();
        REQUIRE(coord.row == SIZE_MAX);
        REQUIRE(coord.col == SIZE_MAX);
        REQUIRE_FALSE(coord.isValid());
    }
}

TEST_CASE("SelectionRange - Structure", "[string_grid]") {
    SECTION("Valid SelectionRange returns isValid true") {
        SelectionRange range{{1, 1}, {3, 3}};
        REQUIRE(range.isValid());
    }

    SECTION("Invalid start makes SelectionRange invalid") {
        SelectionRange range{CellCoord::invalid(), {3, 3}};
        REQUIRE_FALSE(range.isValid());
    }

    SECTION("Invalid end makes SelectionRange invalid") {
        SelectionRange range{{1, 1}, CellCoord::invalid()};
        REQUIRE_FALSE(range.isValid());
    }

    SECTION("normalized() returns ordered range") {
        SelectionRange range{{3, 3}, {1, 1}};
        SelectionRange normalized = range.normalized();
        
        REQUIRE(normalized.start.row == 1);
        REQUIRE(normalized.start.col == 1);
        REQUIRE(normalized.end.row == 3);
        REQUIRE(normalized.end.col == 3);
    }

    SECTION("normalized() preserves already ordered range") {
        SelectionRange range{{1, 1}, {3, 3}};
        SelectionRange normalized = range.normalized();
        
        REQUIRE(normalized.start.row == 1);
        REQUIRE(normalized.start.col == 1);
        REQUIRE(normalized.end.row == 3);
        REQUIRE(normalized.end.col == 3);
    }
}

TEST_CASE("StringGrid - Callbacks", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setOnCellClick stores callback") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        
        bool callbackCalled = false;
        CellCoord clickedCell = CellCoord::invalid();
        
        grid.setOnCellClick([&](StringGrid*, CellCoord coord) {
            callbackCalled = true;
            clickedCell = coord;
        });
    }

    SECTION("setOnCellDoubleClick stores callback") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        
        grid.setOnCellDoubleClick([](StringGrid*, CellCoord) {});
    }

    SECTION("setOnCellEdit stores callback") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        
        grid.setOnCellEdit([](StringGrid*, CellCoord, std::string) {});
    }

    SECTION("setOnSelectionChange stores callback") {
        StringGrid grid(manager, 10, 10, 400, 300, 5, 5);
        
        grid.setOnSelectionChange([](StringGrid*, SelectionRange) {});
    }
}

TEST_CASE("StringGrid - Colors", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setSelectionColor changes selection color") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        SDL_Color color{100, 200, 50, 128};
        grid.setSelectionColor(color);
        
        SDL_Color retrieved = grid.getSelectionColor();
        REQUIRE(retrieved.r == color.r);
        REQUIRE(retrieved.g == color.g);
        REQUIRE(retrieved.b == color.b);
        REQUIRE(retrieved.a == color.a);
    }

    SECTION("setSelectedCellBorderColor changes border color") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        SDL_Color color{255, 0, 0, 255};
        grid.setSelectedCellBorderColor(color);
        
        SDL_Color retrieved = grid.getSelectedCellBorderColor();
        REQUIRE(retrieved.r == color.r);
        REQUIRE(retrieved.g == color.g);
        REQUIRE(retrieved.b == color.b);
        REQUIRE(retrieved.a == color.a);
    }

    SECTION("getSelectionColor returns default initially") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 3);
        SDL_Color color = grid.getSelectionColor();
        REQUIRE(color.r == 51);
        REQUIRE(color.g == 153);
        REQUIRE(color.b == 255);
        REQUIRE(color.a == 100);
    }
}

TEST_CASE("StringGrid - Scroll State", "[string_grid]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("getVerticalScrollOffset returns initial offset of 0") {
        StringGrid grid(manager, 10, 10, 400, 300, 50, 3);
        REQUIRE(grid.getVerticalScrollOffset() == 0);
    }

    SECTION("Scroll enabled state persists after toggle") {
        StringGrid grid(manager, 10, 10, 400, 300, 50, 3);
        
        grid.setVerticalScrollEnabled(false);
        REQUIRE_FALSE(grid.isVerticalScrollEnabled());
        
        grid.setVerticalScrollEnabled(true);
        REQUIRE(grid.isVerticalScrollEnabled());
        
        grid.setHorizontalScrollEnabled(false);
        REQUIRE_FALSE(grid.isHorizontalScrollEnabled());
        
        grid.setHorizontalScrollEnabled(true);
        REQUIRE(grid.isHorizontalScrollEnabled());
    }
}
TEST_CASE("StringGrid - Mouse capture during selection", "[string_grid][capture]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto grid = std::make_unique<StringGrid>(manager, 10, 10, 300, 200, 5, 3);
    StringGrid* ptr = grid.get();
    manager.addElement(std::move(grid));
    for (size_t r = 0; r < 5; ++r) {
        for (size_t c = 0; c < 3; ++c) {
            ptr->setCellText(r, c, "cell");
        }
    }

    // Cell area starts at rowHeaderWidth (50) / headerHeight (28).
    manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 70, 50));
    REQUIRE(ptr->hasMouseCapture());
    REQUIRE(manager.getMouseCapture() == ptr);

    manager.processEvent(helper.createMouseMotion(600, 400));
    REQUIRE(ptr->hasMouseCapture());

    manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 600, 400));
    REQUIRE_FALSE(ptr->hasMouseCapture());
    REQUIRE(manager.getMouseCapture() == nullptr);
}

TEST_CASE("StringGrid - text textures are leased across frames", "[string_grid][cache]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(640, 480);

    auto grid = std::make_unique<StringGrid>(manager, 10, 10, 300, 200, 3, 3);
    StringGrid* ptr = grid.get();
    ptr->setShowRowHeaders(false);
    manager.addElement(std::move(grid));
    for (size_t r = 0; r < 3; ++r) {
        for (size_t c = 0; c < 3; ++c) {
            ptr->setCellText(r, c, "cell-" + std::to_string(r * 3 + c));
        }
    }

    auto frame = [&] {
        manager.update();
        manager.cleanup();
        manager.render();
    };
    frame();
    const size_t afterFirst = manager.getTextureManager().getTextCacheSize();
    REQUIRE(afterFirst > 0);
    for (int i = 0; i < 3; ++i) frame();
    REQUIRE(manager.getTextureManager().getTextCacheSize() == afterFirst);

    // Changing one cell releases its old lease and acquires exactly one new one.
    ptr->setCellText(1, 1, "changed");
    frame();
    REQUIRE(manager.getTextureManager().getTextCacheSize() == afterFirst);

    // Sorting moves rows around: all cell leases are rebuilt lazily, no growth.
    ptr->sortByColumn(0, SortDirection::Descending);
    frame();
    REQUIRE(manager.getTextureManager().getTextCacheSize() == afterFirst);
}

TEST_CASE("StringGrid - Row and cell metadata", "[string_grid][metadata]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setRows populates cells, ids and metadata") {
        StringGrid grid(manager, 10, 10, 400, 300);
        RowMetadata first;
        first.id = "row-a";
        first.enabled = true;
        first.backgroundColor = SDL_Color{10, 20, 30, 255};
        first.textColor = SDL_Color{200, 210, 220, 255};
        first.icon = "icon-a";
        CellMetadata cellMeta;
        cellMeta.backgroundColor = SDL_Color{1, 2, 3, 255};
        cellMeta.textColor = SDL_Color{4, 5, 6, 255};
        cellMeta.icon = "cell-icon";

        grid.setRows({
            GridRow{{"A1", "A2", "A3"}, first},
            GridRow{{"B1", "B2"}, RowMetadata{.id = "row-b", .enabled = false}}
        });

        REQUIRE(grid.getRowCount() == 2);
        REQUIRE(grid.getColumnCount() == 3);
        REQUIRE(grid.getCellText(0, 0) == "A1");
        REQUIRE(grid.getCellText(0, 2) == "A3");
        REQUIRE(grid.getCellText(1, 1) == "B2");
        REQUIRE(grid.getCellText(1, 2).empty());
        REQUIRE(grid.getRowId(0) == "row-a");
        REQUIRE(grid.getRowId(1) == "row-b");
        REQUIRE(grid.isRowEnabled(0));
        REQUIRE_FALSE(grid.isRowEnabled(1));
        auto meta = grid.getRowMetadata(0);
        REQUIRE(meta.backgroundColor.has_value());
        REQUIRE(meta.backgroundColor->r == 10);
        REQUIRE(meta.textColor->g == 210);
        REQUIRE(meta.icon == "icon-a");

        grid.setCellMetadata(0, 1, cellMeta);
        auto storedCell = grid.getCellMetadata(0, 1);
        REQUIRE(storedCell.backgroundColor->b == 3);
        REQUIRE(storedCell.textColor->r == 4);
        REQUIRE(storedCell.icon == "cell-icon");
    }

    SECTION("setRow updates row cells and metadata") {
        StringGrid grid(manager, 10, 10, 400, 300, 2, 3);
        grid.setRowId(0, "keep-me");
        grid.setRow(0, {"one", "two"}, RowMetadata{.enabled = false});
        REQUIRE(grid.getCellText(0, 0) == "one");
        REQUIRE(grid.getCellText(0, 1) == "two");
        REQUIRE(grid.getCellText(0, 2).empty());
        // Empty id in update preserves the existing stable id.
        REQUIRE(grid.getRowId(0) == "keep-me");
        REQUIRE_FALSE(grid.isRowEnabled(0));
        grid.setRow(0, {"x"}, RowMetadata{.id = "new-id", .enabled = true});
        REQUIRE(grid.getRowId(0) == "new-id");
        REQUIRE(grid.isRowEnabled(0));
    }

    SECTION("insertRow and removeRow keep metadata aligned") {
        StringGrid grid(manager, 10, 10, 400, 400, 2, 2);
        grid.setRowId(0, "r0");
        grid.setRowId(1, "r1");
        grid.setCellText(0, 0, "first");
        grid.setCellText(1, 0, "second");
        grid.setCellBackgroundColor(1, 1, SDL_Color{9, 8, 7, 255});

        grid.insertRow(1, {"inserted", "cell"}, RowMetadata{.id = "inserted-id"});
        REQUIRE(grid.getRowCount() == 3);
        REQUIRE(grid.getRowId(0) == "r0");
        REQUIRE(grid.getRowId(1) == "inserted-id");
        REQUIRE(grid.getRowId(2) == "r1");
        REQUIRE(grid.getCellText(2, 0) == "second");
        REQUIRE(grid.getCellMetadata(2, 1).backgroundColor->r == 9);
        REQUIRE(grid.getCellText(1, 0) == "inserted");

        grid.removeRow(1);
        REQUIRE(grid.getRowCount() == 2);
        REQUIRE(grid.getRowId(0) == "r0");
        REQUIRE(grid.getRowId(1) == "r1");
        REQUIRE(grid.getCellText(1, 0) == "second");
        REQUIRE(grid.getCellMetadata(1, 1).backgroundColor->g == 8);
    }

    SECTION("Resizes preserve metadata and keep cell metadata aligned") {
        StringGrid grid(manager, 10, 10, 400, 300, 2, 2);
        grid.setRowId(1, "second");
        grid.setCellBackgroundColor(1, 1, SDL_Color{50, 60, 70, 255});
        grid.setRowCount(4);
        REQUIRE(grid.getRowId(1) == "second");
        REQUIRE(grid.getCellMetadata(1, 1).backgroundColor->r == 50);
        REQUIRE(grid.getRowMetadata(2).enabled);
        REQUIRE_FALSE(grid.getCellMetadata(2, 0).backgroundColor.has_value());

        grid.setColumnCount(4);
        REQUIRE(grid.getCellMetadata(1, 1).backgroundColor->g == 60);
        REQUIRE(grid.getCellMetadata(3, 3).icon == std::nullopt);
        grid.setColumnCount(1);
        REQUIRE(grid.getCellMetadata(1, 0).backgroundColor == std::nullopt);
        CHECK_NOTHROW(grid.setCellBackgroundColor(1, 3, SDL_Color{1, 1, 1, 255}));
        grid.setRowCount(1);
        REQUIRE(grid.getRowCount() == 1);
        REQUIRE(grid.getRowId(0).empty());
    }

    SECTION("sortByColumn preserves row ids and metadata with data") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 2);
        grid.setRows({
            GridRow{{"30", "thirty"}, RowMetadata{.id = "id-30"}},
            GridRow{{"10", "ten"}, RowMetadata{.id = "id-10"}},
            GridRow{{"20", "twenty"}, RowMetadata{.id = "id-20"}}
        });
        grid.setCellBackgroundColor(1, 0, SDL_Color{11, 22, 33, 255});
        grid.sortByColumn(0, SortDirection::Ascending);
        REQUIRE(grid.getCellText(0, 0) == "10");
        REQUIRE(grid.getCellText(1, 0) == "20");
        REQUIRE(grid.getCellText(2, 0) == "30");
        REQUIRE(grid.getRowId(0) == "id-10");
        REQUIRE(grid.getRowId(1) == "id-20");
        REQUIRE(grid.getRowId(2) == "id-30");
        REQUIRE(grid.getCellText(0, 1) == "ten");
        REQUIRE(grid.getCellMetadata(0, 0).backgroundColor->r == 11);
        REQUIRE_FALSE(grid.getCellMetadata(1, 0).backgroundColor.has_value());
    }

    SECTION("clear removes row and cell metadata") {
        StringGrid grid(manager, 10, 10, 400, 300, 2, 2);
        grid.setRows({GridRow{{"a", "b"}, RowMetadata{.id = "r"}}});
        grid.setCellIcon(0, 0, "icon");
        grid.clear();
        REQUIRE(grid.getRowCount() == 0);
        REQUIRE(grid.getRowId(0).empty());
        REQUIRE_FALSE(grid.isRowEnabled(0));
        auto cleared = grid.getCellMetadata(0, 0);
        REQUIRE_FALSE(cleared.icon.has_value());
    }
}

TEST_CASE("StringGrid - Selection metadata and callbacks with row id", "[string_grid][metadata][callback]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Selection updates row selected/current metadata") {
        StringGrid grid(manager, 10, 10, 400, 300, 4, 2);
        grid.setRowId(0, "r0");
        grid.setRowId(1, "r1");
        grid.setRowId(2, "r2");

        grid.setSelectedCell(1, 0);
        REQUIRE(grid.isRowSelected(1));
        REQUIRE(grid.isRowCurrent(1));
        REQUIRE_FALSE(grid.isRowSelected(0));
        REQUIRE_FALSE(grid.isRowCurrent(0));

        grid.setSelectionRange(0, 0, 2, 0);
        REQUIRE(grid.isRowSelected(0));
        REQUIRE(grid.isRowSelected(1));
        REQUIRE(grid.isRowSelected(2));
        REQUIRE(grid.isRowCurrent(0));
        REQUIRE_FALSE(grid.isRowCurrent(2));

        grid.clearSelection();
        REQUIRE_FALSE(grid.isRowSelected(0));
        REQUIRE_FALSE(grid.isRowCurrent(0));

        grid.setRowSelected(2, true);
        REQUIRE(grid.getSelectedCell()->row == 2);
        REQUIRE(grid.isRowSelected(2));
        grid.setRowSelected(2, false);
        REQUIRE_FALSE(grid.getSelectedCell().has_value());
        REQUIRE_FALSE(grid.isRowSelected(2));
    }

    SECTION("Disabled rows reject programmatic and mouse selection") {
        auto grid = std::make_unique<StringGrid>(manager, 10, 10, 300, 200, 3, 2);
        StringGrid* ptr = grid.get();
        manager.addElement(std::move(grid));
        ptr->setRowId(0, "disabled-row");
        ptr->setRowEnabled(0, false);
        ptr->setCellText(0, 0, "blocked");

        ptr->setSelectedCell(0, 0);
        REQUIRE_FALSE(ptr->getSelectedCell().has_value());
        ptr->setSelectionRange(0, 0, 1, 0);
        REQUIRE_FALSE(ptr->getSelectionRange().has_value());

        int clicks = 0;
        ptr->setOnCellClickWithId([&](StringGrid*, CellCoord, const std::string&) { ++clicks; });
        // Row 0 cell area starts at (50, 28); row height 24.
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 65, 40));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 65, 40));
        REQUIRE(clicks == 0);
        REQUIRE_FALSE(ptr->getSelectedCell().has_value());

        ptr->setSelectedCell(1, 0);
        REQUIRE(ptr->getSelectedCell()->row == 1);
        ptr->setRowEnabled(1, false);
        REQUIRE_FALSE(ptr->getSelectedCell().has_value());
    }

    SECTION("Cell click and double click carry row id") {
        auto grid = std::make_unique<StringGrid>(manager, 10, 10, 300, 200, 2, 2);
        StringGrid* ptr = grid.get();
        manager.addElement(std::move(grid));
        ptr->setRowId(0, "alpha-id");
        ptr->setRowId(1, "beta-id");

        std::string clickedId;
        std::string doubleClickedId;
        ptr->setOnCellClickWithId([&](StringGrid*, CellCoord cell, const std::string& id) {
            clickedId = id;
            REQUIRE(cell.row == 1);
        });
        ptr->setOnCellDoubleClickWithId([&](StringGrid*, CellCoord cell, const std::string& id) {
            doubleClickedId = id;
            REQUIRE(cell.row == 1);
        });

        const int clickX = 65;
        const int clickY = 10 + 28 + 24 + 12;
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, clickX, clickY));
        REQUIRE(clickedId == "beta-id");
        REQUIRE(ptr->getSelectedCell()->row == 1);

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, clickX, clickY));
        REQUIRE(doubleClickedId == "beta-id");
        ptr->stopEditing();
    }

    SECTION("Selection callbacks carry row id") {
        StringGrid grid(manager, 10, 10, 400, 300, 3, 2);
        grid.setRowId(0, "id-zero");
        grid.setRowId(1, "id-one");

        SelectionRange range{};
        std::string rowId;
        int bothCalls = 0;
        grid.setOnSelectionChange([&](StringGrid*, SelectionRange r) {
            range = r;
            ++bothCalls;
        });
        grid.setOnSelectionChangeWithId([&](StringGrid*, SelectionRange r, const std::string& id) {
            range = r;
            rowId = id;
            ++bothCalls;
        });

        grid.setSelectedCell(1, 0);
        REQUIRE(bothCalls == 2);
        REQUIRE(range.start.row == 1);
        REQUIRE(rowId == "id-one");

        grid.setSelectionRange(0, 0, 1, 0);
        REQUIRE(rowId == "id-zero");
        REQUIRE(range.end.row == 1);
    }

    SECTION("Enter activates selected cell with row id") {
        auto grid = std::make_unique<StringGrid>(manager, 10, 10, 300, 200, 3, 2);
        StringGrid* ptr = grid.get();
        manager.addElement(std::move(grid));
        manager.setKeyboardFocus(ptr);
        ptr->setRowId(0, "a");
        ptr->setRowId(1, "b");
        ptr->setRowId(2, "c");
        ptr->setSelectedCell(2, 0);

        CellCoord activated = CellCoord::invalid();
        std::string activatedId;
        int plainActivated = 0;
        ptr->setOnCellActivate([&](StringGrid*, CellCoord cell) {
            activated = cell;
            ++plainActivated;
        });
        ptr->setOnCellActivateWithId([&](StringGrid*, CellCoord cell, const std::string& id) {
            activated = cell;
            activatedId = id;
        });

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
        REQUIRE(plainActivated == 1);
        REQUIRE(activated.row == 2);
        REQUIRE(activatedId == "c");
        REQUIRE_FALSE(ptr->isEditing());
    }
}

TEST_CASE("StringGrid - Extended keyboard navigation", "[string_grid][keyboard]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto makeGrid = [&](size_t rows, int height = 200) {
        auto grid = std::make_unique<StringGrid>(manager, 0, 0, 300, height, rows, 2);
        grid->setShowColumnHeaders(false);
        StringGrid* ptr = grid.get();
        manager.addElement(std::move(grid));
        manager.setKeyboardFocus(ptr);
        return ptr;
    };

    SECTION("Arrow keys skip disabled rows") {
        StringGrid* grid = makeGrid(5);
        grid->setRowEnabled(1, false);
        grid->setSelectedCell(0, 0);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_DOWN));
        REQUIRE(grid->getSelectedCell()->row == 2);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_UP));
        REQUIRE(grid->getSelectedCell()->row == 0);
    }

    SECTION("Home and End jump to first/last enabled row") {
        StringGrid* grid = makeGrid(6);
        grid->setRowEnabled(0, false);
        grid->setRowEnabled(5, false);
        grid->setSelectedCell(2, 0);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_END));
        REQUIRE(grid->getSelectedCell()->row == 4);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_HOME));
        REQUIRE(grid->getSelectedCell()->row == 1);
    }

    SECTION("PageUp/PageDown move by visible page and skip disabled") {
        StringGrid* grid = makeGrid(10, 100);
        grid->setRowEnabled(1, false);
        grid->setSelectedCell(0, 0);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_PAGEDOWN));
        REQUIRE(grid->getSelectedCell()->row == 4);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_PAGEUP));
        REQUIRE(grid->getSelectedCell()->row == 0);
    }

    SECTION("Typeahead is case-insensitive and multi-char") {
        StringGrid* grid = makeGrid(4);
        grid->setRowId(0, "a");
        grid->setCellText(0, 0, "Alpha");
        grid->setCellText(1, 0, "Beta");
        grid->setCellText(2, 0, "Bravo");
        grid->setCellText(3, 0, "Charlie");
        grid->setSelectedCell(0, 0);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'b'));
        REQUIRE(grid->getSelectedCell()->row == 1);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'r'));
        REQUIRE(grid->getSelectedCell()->row == 2);
        REQUIRE(grid->isRowCurrent(2));
    }

    SECTION("Typeahead wraps and skips disabled rows") {
        StringGrid* grid = makeGrid(4);
        grid->setCellText(0, 0, "Alpha");
        grid->setCellText(1, 0, "Beta");
        grid->setCellText(2, 0, "Bravo");
        grid->setCellText(3, 0, "Charlie");
        grid->setRowEnabled(1, false);

        grid->setSelectedCell(3, 0);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'a'));
        REQUIRE(grid->getSelectedCell()->row == 0);

        StringGrid* grid2 = makeGrid(4);
        grid2->setCellText(0, 0, "Alpha");
        grid2->setCellText(1, 0, "Beta");
        grid2->setCellText(2, 0, "Bravo");
        grid2->setCellText(3, 0, "Charlie");
        grid2->setRowEnabled(1, false);
        grid2->setSelectedCell(0, 0);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'B'));
        REQUIRE(grid2->getSelectedCell()->row == 2);
    }

    SECTION("Typeahead works without selection") {
        StringGrid* grid = makeGrid(4);
        grid->setCellText(0, 0, "Alpha");
        grid->setCellText(1, 0, "Beta");
        grid->setCellText(2, 0, "Bravo");
        grid->setCellText(3, 0, "Charlie");
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'c'));
        REQUIRE(grid->getSelectedCell()->row == 3);
    }

    SECTION("Typeahead resets after idle") {
        StringGrid* grid = makeGrid(4);
        grid->setCellText(0, 0, "Alpha");
        grid->setCellText(1, 0, "Beta");
        grid->setCellText(2, 0, "Bravo");
        grid->setCellText(3, 0, "Charlie");
        grid->setSelectedCell(0, 0);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'b'));
        REQUIRE(grid->getSelectedCell()->row == 1);
        SDL_Delay(550);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, 'b'));
        REQUIRE(grid->getSelectedCell()->row == 2);
    }

    SECTION("Enter still starts editing when no activation callback") {
        StringGrid* grid = makeGrid(3);
        grid->setSelectedCell(1, 1);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
        REQUIRE(grid->isEditing());
        grid->stopEditing();
    }

    SECTION("Home/End/PgUp/PgDn do nothing without selection") {
        StringGrid* grid = makeGrid(5);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_HOME));
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_END));
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_PAGEDOWN));
        REQUIRE_FALSE(grid->getSelectedCell().has_value());
    }
}

TEST_CASE("StringGrid - Metadata rendering and cell draw hook", "[string_grid][metadata][render]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(640, 480);
    helper.primeTextureAs("row-icon", helper.makeStubTexture(8, 8, 200, 100, 50, 255));

    auto grid = std::make_unique<StringGrid>(manager, 10, 10, 300, 200, 3, 2);
    StringGrid* ptr = grid.get();
    manager.addElement(std::move(grid));

    RowMetadata colored;
    colored.id = "styled";
    colored.backgroundColor = SDL_Color{20, 30, 40, 255};
    colored.textColor = SDL_Color{230, 220, 210, 255};
    colored.icon = "row-icon";
    ptr->setRows({
        GridRow{{"one", "two"}, colored},
        GridRow{{"disabled", "row"}, RowMetadata{.id = "off", .enabled = false}},
        GridRow{{"missing-icon", "cell-icon"}, RowMetadata{.id = "missing", .icon = "does-not-exist.png"}}
    });
    ptr->setCellBackgroundColor(0, 1, SDL_Color{80, 90, 100, 255});
    ptr->setCellTextColor(0, 1, SDL_Color{255, 10, 10, 255});
    ptr->setCellIcon(1, 0, "row-icon");

    int hookCalls = 0;
    CellCoord lastCell = CellCoord::invalid();
    ptr->setCellDrawHook([&](StringGrid*, SDL_Renderer* renderer, CellCoord cell, const SDL_Rect& rect) {
        ++hookCalls;
        lastCell = cell;
        SDL_SetRenderDrawColor(renderer, 12, 34, 56, 255);
        SDL_FRect frect{static_cast<float>(rect.x), static_cast<float>(rect.y),
                        static_cast<float>(rect.w), static_cast<float>(rect.h)};
        SDL_RenderFillRect(renderer, &frect);
    });
    REQUIRE(ptr->hasCellDrawHook());

    manager.update();
    manager.cleanup();
    manager.render();
    REQUIRE(hookCalls == 6);
    REQUIRE(lastCell.row == 2);
    REQUIRE(lastCell.col == 1);

    ptr->clearCellDrawHook();
    REQUIRE_FALSE(ptr->hasCellDrawHook());
    manager.update();
    manager.cleanup();
    manager.render();
}

TEST_CASE("StringGrid - cell draw hook is clipped to its cell",
          "[string_grid][metadata][render][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto grid = std::make_unique<StringGrid>(manager, 10, 10, 200, 80, 1, 2);
    StringGrid* ptr = grid.get();
    manager.addElement(std::move(grid));
    ptr->setShowRowHeaders(false);
    ptr->setShowColumnHeaders(false);
    ptr->setHorizontalScrollEnabled(false);
    ptr->setVerticalScrollEnabled(false);

    const SDL_Color untouched{10, 20, 30, 255};
    const SDL_Color hookColor{220, 30, 40, 255};
    ptr->setCellBackgroundColor(0, 0, untouched);
    ptr->setCellBackgroundColor(0, 1, untouched);
    ptr->setCellDrawHook([&](StringGrid*, SDL_Renderer* renderer, CellCoord cell, const SDL_Rect& rect) {
        if (cell.row == 0 && cell.col == 1) {
            // Paint left into the neighboring cell (which was drawn first).
            SDL_SetRenderDrawColor(renderer, hookColor.r, hookColor.g, hookColor.b, hookColor.a);
            SDL_FRect bleed{static_cast<float>(rect.x - 80), static_cast<float>(rect.y),
                            static_cast<float>(rect.w + 80), static_cast<float>(rect.h)};
            SDL_RenderFillRect(renderer, &bleed);
        }
    });

    manager.update();
    manager.cleanup();
    manager.render();

    auto readPixel = [&](int x, int y) {
        SDL_Rect r{x, y, 1, 1};
        SDL_Surface* surf = SDL_RenderReadPixels(helper.getRenderer(), &r);
        REQUIRE(surf != nullptr);
        auto px = readbackPixel(surf);
        SDL_DestroySurface(surf);
        return px;
    };

    // The hook's own cell is painted.
    auto hooked = readPixel(130, 20);
    REQUIRE(hooked[0] == hookColor.r);
    REQUIRE(hooked[1] == hookColor.g);
    REQUIRE(hooked[2] == hookColor.b);

    // The neighboring cell keeps its background: the hook was clipped.
    auto neighbor = readPixel(30, 20);
    REQUIRE(neighbor[0] == untouched.r);
    REQUIRE(neighbor[1] == untouched.g);
    REQUIRE(neighbor[2] == untouched.b);
}
