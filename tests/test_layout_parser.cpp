#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/json_parser.hpp"
#include "../src/sgml_parser.hpp"
#include "../src/gui_manager.hpp"
#include "../src/panel.hpp"
#include "../src/button.hpp"
#include "../src/label.hpp"
#include "../src/checkbox.hpp"
#include "../src/constants.hpp"
#include "../src/radio_button.hpp"
#include "../src/combobox.hpp"
#include "../src/list_view.hpp"
#include "../src/slider.hpp"
#include "../src/range_slider.hpp"
#include "../src/text_input.hpp"
#include "../src/arc_container.hpp"
#include "../src/scroll_area.hpp"
#include "../src/image.hpp"
#include "../src/menu_bar.hpp"
#include "../src/canvas2d.hpp"
#include "../src/text_area.hpp"
#include "../src/menu_item.hpp"
#include "../src/composite/list_dialog.hpp"

#include <string>

// LayoutParser is abstract; these tests exercise the shared parsing pipeline
// (resources, styles, children, widget types) through both concrete parsers.

TEST_CASE("LayoutParser - shared behavior", "[layout_parser]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("both parsers produce the same root") {
        JsonParser jp(manager);
        SGMLParser sp(manager);

        auto jroot = jp.loadLayout("tests/data/layout.json");
        auto sroot = sp.loadLayout("tests/data/layout.xml");

        REQUIRE(jroot != nullptr);
        REQUIRE(sroot != nullptr);
        REQUIRE(jroot->getComponentTypeId() == ComponentType::Panel);
        REQUIRE(sroot->getComponentTypeId() == ComponentType::Panel);
        REQUIRE(jroot->getChildren().size() == sroot->getChildren().size());
    }

    SECTION("missing file returns nullptr for both parsers") {
        JsonParser jp(manager);
        SGMLParser sp(manager);
        REQUIRE(jp.loadLayout("tests/data/nope.json") == nullptr);
        REQUIRE(sp.loadLayout("tests/data/nope.xml") == nullptr);
    }
}

TEST_CASE("LayoutParser - widget types", "[layout_parser][widgets]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    JsonParser parser(manager);

    auto root = parser.loadLayout("tests/data/widgets.json");
    REQUIRE(root != nullptr);

    const auto& children = root->getChildren();

    SECTION("checkbox") {
        auto* w = dynamic_cast<Checkbox*>(children[0].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->isChecked());
    }

    SECTION("radio button") {
        auto* w = dynamic_cast<RadioButton*>(children[1].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->isSelected());
    }

    SECTION("combobox") {
        auto* w = dynamic_cast<ComboBox*>(children[2].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getItemCount() == 3);
        REQUIRE(w->getSelectedIndex() == 1);
    }

    SECTION("list view") {
        auto* w = dynamic_cast<ListView*>(children[3].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getItemCount() == 2);
        REQUIRE(w->getSelectedRow() == 0);
    }

    SECTION("slider") {
        auto* w = dynamic_cast<Slider*>(children[4].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getValue() == 42);
        REQUIRE(w->getMin() == 0);
        REQUIRE(w->getMax() == 100);
    }

    SECTION("range slider") {
        auto* w = dynamic_cast<RangeSlider*>(children[5].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getLowerValue() == 20);
        REQUIRE(w->getUpperValue() == 80);
    }

    SECTION("text input") {
        auto* w = dynamic_cast<TextInput*>(children[6].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getText() == "abc");
        REQUIRE(w->isLocked());
    }

    SECTION("arc container with angled children") {
        auto* w = dynamic_cast<ArcContainer*>(children[7].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getChildren().size() == 1);
    }

    SECTION("scroll area with content size") {
        auto* w = dynamic_cast<ScrollArea*>(children[8].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getContent() != nullptr);
        REQUIRE(w->getScrollOffsetY() == 0);
    }

    SECTION("image props") {
        auto* w = dynamic_cast<Image*>(children[9].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getScaleMode() == Image::ScaleMode::Stretch);
        REQUIRE(w->isNearestScaling());
        REQUIRE_FALSE(w->hasImage());
    }

    SECTION("label wrap props") {
        auto* w = dynamic_cast<Label*>(children[10].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getText() == "Wrapped label");
        REQUIRE(w->getWrapWidth() == 120);
        REQUIRE_FALSE(w->isAutoHeight());
    }

    SECTION("text area theme font and scrollbar props") {
        auto* w = dynamic_cast<TextArea*>(children[11].get());
        REQUIRE(w != nullptr);
        REQUIRE_FALSE(w->isScrollbarVisible());
    }

    SECTION("list view item metadata") {
        auto* w = dynamic_cast<ListView*>(children[12].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getItemCount() == 3);
        REQUIRE(w->getItem(0) == "plain");
        REQUIRE(w->getItem(1) == "disabled");
        REQUIRE(w->getItem(2) == "current");

        const RowMetadata first = w->getRowMetadata(0);
        REQUIRE(first.id.empty());
        REQUIRE(first.enabled);
        REQUIRE_FALSE(first.backgroundColor.has_value());

        const RowMetadata second = w->getRowMetadata(1);
        REQUIRE(second.id == "row2");
        REQUIRE_FALSE(second.enabled);
        REQUIRE(second.backgroundColor == SDL_Color{17, 34, 51, 255});
        REQUIRE(second.textColor == SDL_Color{68, 85, 102, 255});
        REQUIRE(second.icon == std::optional<std::string>{"star"});

        REQUIRE(w->getSelectedRow() == 2u);
        const RowMetadata third = w->getRowMetadata(2);
        REQUIRE(third.id == "row3");
        REQUIRE(third.current);
        REQUIRE(third.selected);
    }

    SECTION("canvas2d with panel-like style and children") {
        auto* w = dynamic_cast<Canvas2D*>(children[13].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getID() == "canvas2d");
        const Style style = w->getComposedStyle(ElementState::Normal);
        REQUIRE(style.backgroundColor == SDL_Color{16, 32, 48, 255});
        REQUIRE(style.borderWidth == 2);
        REQUIRE(w->getChildren().size() == 1);
        auto* child = dynamic_cast<Label*>(w->getChildren()[0].get());
        REQUIRE(child != nullptr);
        REQUIRE(child->getID() == "canvas_label");
        REQUIRE(child->getText() == "inside");
    }

    SECTION("string grid rows metadata") {
        auto* w = dynamic_cast<StringGrid*>(children[14].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getRowCount() == 2);
        REQUIRE(w->getColumnCount() == 2);
        REQUIRE(w->getCellText(0, 0) == "a");
        REQUIRE(w->getCellText(0, 1) == "b");
        REQUIRE(w->getCellText(1, 0) == "c");
        REQUIRE(w->getCellText(1, 1) == "d");

        const RowMetadata first = w->getRowMetadata(0);
        REQUIRE(first.id == "r1");
        REQUIRE(first.enabled);
        REQUIRE(w->getSelectedCell() == std::optional<CellCoord>{CellCoord{0, 0}});
        REQUIRE(w->isRowCurrent(0));

        const RowMetadata second = w->getRowMetadata(1);
        REQUIRE(second.id == "r2");
        REQUIRE_FALSE(second.enabled);
        REQUIRE(second.backgroundColor == SDL_Color{1, 2, 3, 255});
        REQUIRE(second.textColor == SDL_Color{4, 5, 6, 255});
        REQUIRE(second.icon == std::optional<std::string>{"ico"});
    }

    SECTION("list dialog title, prompt and items") {
        auto* w = dynamic_cast<ListDialog*>(children[15].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getID() == "choice_dialog");
        REQUIRE(w->getTitle() == "Choose");
        REQUIRE(w->getPrompt() == "Pick one");
        REQUIRE(w->getWidth() == 420);
        REQUIRE(w->getHeight() == 280);
        REQUIRE(w->getItems().size() == 3);
        REQUIRE(w->getItems()[0].text == "plain");
        REQUIRE(w->getItems()[0].id.empty());
        REQUIRE(w->getItems()[0].enabled);
        REQUIRE(w->getItems()[1].id == "ld2");
        REQUIRE(w->getItems()[1].text == "disabled");
        REQUIRE_FALSE(w->getItems()[1].enabled);
        REQUIRE(w->getItems()[2].id == "ld3");
        REQUIRE(w->getItems()[2].text == "current");
        REQUIRE(w->getSelectedIndex() == std::optional<size_t>{2});
        REQUIRE(w->getSelectedId() == std::optional<std::string>{"ld3"});
    }
}

TEST_CASE("LayoutParser - new props in XML", "[layout_parser][widgets][xml]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    SGMLParser parser(manager);

    auto root = parser.loadLayout("tests/data/widget_features.xml");
    REQUIRE(root != nullptr);
    const auto& children = root->getChildren();
    REQUIRE(children.size() == 5);

    SECTION("label wrap props") {
        auto* w = dynamic_cast<Label*>(children[0].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getText() == "Wrap me");
        REQUIRE(w->getWrapWidth() == 90);
        REQUIRE_FALSE(w->isAutoHeight());
    }

    SECTION("text area theme font alias and scrollbar") {
        auto* w = dynamic_cast<TextArea*>(children[1].get());
        REQUIRE(w != nullptr);
        REQUIRE_FALSE(w->isScrollbarVisible());
    }

    SECTION("list view string and object items") {
        auto* w = dynamic_cast<ListView*>(children[2].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getItemCount() == 3);
        REQUIRE(w->getItem(0) == "plain");
        REQUIRE(w->getItem(1) == "disabled");
        REQUIRE(w->getItem(2) == "current");

        const RowMetadata second = w->getRowMetadata(1);
        REQUIRE(second.id == "row2");
        REQUIRE_FALSE(second.enabled);
        REQUIRE(second.backgroundColor == SDL_Color{17, 34, 51, 255});
        REQUIRE(second.textColor == SDL_Color{68, 85, 102, 255});
        REQUIRE(second.icon == std::optional<std::string>{"star"});
        REQUIRE(w->getSelectedRow() == 2u);
        REQUIRE(w->getRowMetadata(2).current);
    }

    SECTION("canvas2d style and child") {
        auto* w = dynamic_cast<Canvas2D*>(children[3].get());
        REQUIRE(w != nullptr);
        const Style style = w->getComposedStyle(ElementState::Normal);
        REQUIRE(style.backgroundColor == SDL_Color{16, 32, 48, 255});
        REQUIRE(style.borderWidth == 2);
        REQUIRE(w->getChildren().size() == 1);
        auto* child = dynamic_cast<Label*>(w->getChildren()[0].get());
        REQUIRE(child != nullptr);
        REQUIRE(child->getWrapWidth() == 80);
        REQUIRE_FALSE(child->isAutoHeight());
    }

    SECTION("list dialog props and item metadata") {
        auto* w = dynamic_cast<ListDialog*>(children[4].get());
        REQUIRE(w != nullptr);
        REQUIRE(w->getID() == "choice_dialog");
        REQUIRE(w->getTitle() == "XML Choice");
        REQUIRE(w->getPrompt() == "XML prompt");
        REQUIRE(w->getItems().size() == 3);
        REQUIRE(w->getItems()[0].text == "first");
        REQUIRE(w->getItems()[0].enabled);
        REQUIRE(w->getItems()[1].id == "x2");
        REQUIRE_FALSE(w->getItems()[1].enabled);
        REQUIRE(w->getItems()[2].id == "x3");
        REQUIRE(w->getItems()[2].current);
        REQUIRE(w->getSelectedIndex() == std::optional<size_t>{2});
        REQUIRE(w->getSelectedId() == std::optional<std::string>{"x3"});
    }
}

TEST_CASE("LayoutParser - radio group options", "[layout_parser][widgets]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    JsonParser parser(manager);

    SECTION("radio group parses options array") {
        auto root = parser.loadLayout("tests/data/widgets.json");
        REQUIRE(root != nullptr);
    }
}

TEST_CASE("LayoutParser - bevel styles", "[layout_parser][bevel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("json: bevel shorthand fills Win95 palette") {
        JsonParser parser(manager);
        auto root = parser.loadLayout("tests/data/win95_bevel.json");
        REQUIRE(root != nullptr);

        const auto& desktopChildren = root->getChildren();
        REQUIRE(desktopChildren.size() == 3);

        auto* dialog = dynamic_cast<Panel*>(desktopChildren[2].get());
        REQUIRE(dialog != nullptr);
        REQUIRE(std::string(dialog->getID()) == "dialog");

        const Style dialogStyle = dialog->getComposedStyle(ElementState::Normal);
        REQUIRE(dialogStyle.borderColorOuterTopLeft == constants::kWin95Highlight);
        REQUIRE(dialogStyle.borderColorOuterBottomRight == constants::kWin95DarkShadow);
        REQUIRE(dialogStyle.borderColorInnerTopLeft == constants::kWin95Light);
        REQUIRE(dialogStyle.borderColorInnerBottomRight == constants::kWin95Shadow);

        const auto& dialogChildren = dialog->getChildren();
        REQUIRE(dialogChildren.size() == 11);

        auto* textInput = dynamic_cast<TextInput*>(dialogChildren[6].get());
        REQUIRE(textInput != nullptr);
        const Style inputPressed = textInput->getComposedStyle(ElementState::Pressed);
        REQUIRE(inputPressed.backgroundColor == SDL_Color{255, 255, 255, 255});
        REQUIRE(inputPressed.borderColorOuterTopLeft == constants::kWin95Shadow);
        REQUIRE(inputPressed.borderColorInnerTopLeft == constants::kWin95DarkShadow);

        auto* okButton = dynamic_cast<Button*>(dialogChildren[8].get());
        REQUIRE(okButton != nullptr);
        const Style okPressed = okButton->getComposedStyle(ElementState::Pressed);
        REQUIRE(okPressed.borderColorOuterTopLeft == constants::kWin95Shadow);
        REQUIRE(okPressed.borderColorOuterBottomRight == constants::kWin95Highlight);

        SECTION("button label re-centered after parser setSize") {
            REQUIRE(okButton->getChildren().size() == 1);
            auto* label = dynamic_cast<Label*>(okButton->getChildren()[0].get());
            REQUIRE(label != nullptr);
            int labelWidth = 0, labelHeight = 0;
            label->getSize(labelWidth, labelHeight);
            REQUIRE(label->getX() == (76 - labelWidth) / 2);
            REQUIRE(label->getY() == (28 - labelHeight) / 2);
        }

        SECTION("dialog centered by anchor applied during parse") {
            REQUIRE(dialog->getX() == (640 - 520) / 2);
            REQUIRE(dialog->getY() == (480 - 380) / 2);
        }
    }

    SECTION("xml: bevel shorthand with explicit color override") {
        SGMLParser parser(manager);
        auto root = parser.loadLayout("tests/data/win95_bevel.xml");
        REQUIRE(root != nullptr);

        const Style rootStyle = root->getComposedStyle(ElementState::Normal);
        REQUIRE(rootStyle.borderColorOuterTopLeft == constants::kWin95Highlight);
        REQUIRE(rootStyle.borderColorOuterBottomRight == constants::kWin95DarkShadow);

        const auto& children = root->getChildren();
        REQUIRE(children.size() == 1);
        const Style wellStyle = children[0]->getComposedStyle(ElementState::Normal);
        REQUIRE(wellStyle.borderColorOuterTopLeft == SDL_Color{17, 17, 17, 255});
        REQUIRE(wellStyle.borderColorOuterBottomRight == constants::kWin95Highlight);
        REQUIRE(wellStyle.borderColorInnerTopLeft == constants::kWin95DarkShadow);
        REQUIRE(wellStyle.borderColorInnerBottomRight == constants::kWin95Light);
    }
}

TEST_CASE("LayoutParser - MenuBar tree", "[layout_parser][menu]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    JsonParser parser(manager);

    auto root = parser.loadLayout("tests/data/menu.json");
    REQUIRE(root != nullptr);
    REQUIRE(root->getChildren().size() == 1);

    auto* bar = dynamic_cast<MenuBar*>(root->getChildren()[0].get());
    REQUIRE(bar != nullptr);
    manager.addElement(std::move(root));

    // Nested menu bars still become the window's global accelerator handler.
    REQUIRE(manager.getMenuBar() == bar);

    REQUIRE(bar->getMenuCount() == 2);
    MenuItem* file = bar->getMenu(0);
    REQUIRE(file != nullptr);
    REQUIRE(file->text == "&File");
    REQUIRE(file->itemCount() == 5);

    SECTION("items carry shortcut, command, separator and enabled state") {
        MenuItem* save = file->itemAt(0);
        REQUIRE(save != nullptr);
        REQUIRE(save->text == "&Save Game");
        REQUIRE(save->shortcut == "Ctrl+S");
        REQUIRE(save->shortcutKey == SDLK_S);
        REQUIRE(save->command == "file.save");

        REQUIRE(file->itemAt(1)->separator);
        REQUIRE_FALSE(file->itemAt(2)->enabled);
    }

    SECTION("nested submenus parse recursively (check and radio)") {
        MenuItem* options = file->itemAt(3);
        REQUIRE(options->hasSubmenu());
        REQUIRE(options->itemCount() == 2);
        REQUIRE(options->itemAt(0)->check == MenuCheck::Check);
        REQUIRE(options->itemAt(0)->checked);
        REQUIRE_FALSE(options->itemAt(1)->checked);

        MenuItem* units = file->itemAt(4);
        REQUIRE(units->itemCount() == 2);
        REQUIRE(units->itemAt(0)->check == MenuCheck::Radio);
        REQUIRE(units->itemAt(0)->checked);
        REQUIRE_FALSE(units->itemAt(1)->checked);

        REQUIRE(bar->getPopupFor(file) != nullptr);
        REQUIRE(bar->getPopupFor(options) != nullptr);
        REQUIRE(bar->getPopupFor(units) != nullptr);
    }

    SECTION("command ids dispatch through the bar handler") {
        std::string dispatched;
        bar->setCommandHandler([&dispatched](std::string_view command) {
            dispatched = std::string(command);
        });

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_S, SDL_KMOD_CTRL));
        REQUIRE(dispatched == "file.save");
        REQUIRE_FALSE(bar->isMenuOpen());
    }
}
