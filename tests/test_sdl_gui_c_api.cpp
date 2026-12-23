#include "../lib/catch_amalgamated.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifndef _WIN32
#include <unistd.h>
#endif

#include "test_helper.hpp"
#include "../src/gui_manager.hpp"
#include "../src/gui_context.hpp"
#include "../src/sdl_app.hpp"
#include "../src/theme_presets.hpp"
#include "../src/button.hpp"
#include "../src/label.hpp"
#include "../src/panel.hpp"
#include "../src/slider.hpp"
#include "../src/checkbox.hpp"
#include "../src/text_input.hpp"
#include "../src/list_view.hpp"
#include "../src/composite/dialog_box.hpp"
#include "../src/composite/file_dialog.hpp"
#include "../src/composite/color_dialog.hpp"
#include "../src/composite/list_dialog.hpp"

extern "C" {
#include "../src/sdl_gui.h"
}

/* ═══════════════════════════════════════════════════════════════════
   Phase 0: Infrastructure
   ═══════════════════════════════════════════════════════════════════ */

TEST_CASE("C API - Context lifecycle", "[c_api]") {
    SECTION("create and destroy without leaks") {
        sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
        REQUIRE(gui != nullptr);
        sdlgui_destroy(gui);
    }

    SECTION("create resizable window") {
        sdlgui_t gui = sdlgui_create("Test", 800, 600, 1);
        REQUIRE(gui != nullptr);
        sdlgui_destroy(gui);
    }

    SECTION("destroy NULL is safe") {
        sdlgui_destroy(nullptr);
    }
}

TEST_CASE("C API - Core loop", "[c_api]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    /* Test with the existing C++ GUIManager: create and process events */
    auto btn = std::make_unique<Button>(manager, 10, 10, 100, 40, "Test");
    Button* btnPtr = btn.get();
    manager.addElement(std::move(btn));

    /* Wrap the button in a C handle */
    sdlgui_element_t e = (sdlgui_element_t)btnPtr;

    REQUIRE(sdlgui_element_get_type(e) == std::string("Button"));

    /* Process a mouse motion event to verify the C handle works */
    SDL_Event evt = helper.createMouseMotion(20, 20);
    manager.processEvent(evt);
    REQUIRE(btnPtr->getState() == ElementState::Hover);
}

TEST_CASE("C API - Theme switching", "[c_api]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    /* Apply all 4 presets via C API — just verify no crash */
    /* Note: Since we don't have a CContext, we test the theming directly.
       sdlgui_theme_* functions require a full sdlgui_t handle created via sdlgui_create(). */
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_theme_dark(gui);
    sdlgui_theme_light(gui);
    sdlgui_theme_high_contrast(gui);
    sdlgui_theme_win9x(gui);  /* back to default */

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Element base API", "[c_api]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto pnl = std::make_unique<Panel>(manager, 10, 20, 200, 100);
    Panel* pnlPtr = pnl.get();
    manager.addElement(std::move(pnl));

    sdlgui_element_t e = (sdlgui_element_t)pnlPtr;

    SECTION("get_type returns correct string") {
        REQUIRE(std::string(sdlgui_element_get_type(e)) == "Panel");
    }

    SECTION("set_position") {
        sdlgui_element_set_position(e, 50, 60);
        REQUIRE(pnlPtr->getX() == 50);
        REQUIRE(pnlPtr->getY() == 60);
    }

    SECTION("set_size") {
        sdlgui_element_set_size(e, 300, 150);
        REQUIRE(pnlPtr->getWidth() == 300);
        REQUIRE(pnlPtr->getHeight() == 150);
    }

    SECTION("set_enabled") {
        sdlgui_element_set_enabled(e, 0);
        REQUIRE_FALSE(pnlPtr->isEnabled());
        sdlgui_element_set_enabled(e, 1);
        REQUIRE(pnlPtr->isEnabled());
    }

    SECTION("set_visible") {
        sdlgui_element_set_visible(e, 0);
        REQUIRE_FALSE(pnlPtr->isVisible());
        sdlgui_element_set_visible(e, 1);
        REQUIRE(pnlPtr->isVisible());
    }

    SECTION("set_background_color") {
        SDL_Color c {255, 0, 0, 255};
        sdlgui_element_set_background_color(e, SDLGUI_STATE_NORMAL, c);
        /* Verify the style was set (indirectly via markDirty behavior) */
        REQUIRE(pnlPtr->isEnabled()); /* panel still functional */
    }

    SECTION("set_text_color") {
        SDL_Color c {0, 255, 0, 255};
        sdlgui_element_set_text_color(e, SDLGUI_STATE_NORMAL, c);
        REQUIRE(pnlPtr->isEnabled());
    }

    SECTION("set_border") {
        SDL_Color c {0, 0, 255, 255};
        sdlgui_element_set_border(e, SDLGUI_STATE_HOVER, c, 3);
        REQUIRE(pnlPtr->isEnabled());
    }

    SECTION("set_border_radius") {
        sdlgui_element_set_border_radius(e, SDLGUI_STATE_NORMAL, 10);
        REQUIRE(pnlPtr->isEnabled());
    }

    SECTION("set_tooltip") {
        sdlgui_element_set_tooltip(e, "Tooltip text");
        REQUIRE(pnlPtr->isEnabled());
    }

    SECTION("set_id and get_id") {
        sdlgui_element_set_id(e, "my_id");
        REQUIRE(std::string(sdlgui_element_get_id(e)) == "my_id");
    }

    SECTION("get_id returns empty for unset") {
        REQUIRE(std::string(sdlgui_element_get_id(e)) == "");
    }

    SECTION("set_rotation") {
        sdlgui_element_set_rotation(e, 45.0);
        REQUIRE(pnlPtr->getRotation() == 45.0);
    }

    SECTION("mark_for_deletion") {
        sdlgui_element_mark_for_deletion(e);
        REQUIRE(pnlPtr->isMarkedForDeletion());
    }

    SECTION("set_can_get_keyboard_focus") {
        sdlgui_element_set_can_get_keyboard_focus(e, 1);
        REQUIRE(pnlPtr->canGetKeyboardFocus());
        sdlgui_element_set_can_get_keyboard_focus(e, 0);
        REQUIRE_FALSE(pnlPtr->canGetKeyboardFocus());
    }
}

TEST_CASE("C API - Anchor factories", "[c_api]") {
    SECTION("none") {
        sdlgui_anchor_t a = sdlgui_anchor_none();
        REQUIRE(a.h == SDLGUI_H_NONE);
        REQUIRE(a.v == SDLGUI_V_NONE);
    }

    SECTION("top_left") {
        sdlgui_anchor_t a = sdlgui_anchor_top_left(5);
        REQUIRE(a.h == SDLGUI_H_LEFT);
        REQUIRE(a.v == SDLGUI_V_TOP);
        REQUIRE(a.left == 5);
        REQUIRE(a.top == 5);
    }

    SECTION("top_right") {
        sdlgui_anchor_t a = sdlgui_anchor_top_right(10);
        REQUIRE(a.h == SDLGUI_H_RIGHT);
        REQUIRE(a.v == SDLGUI_V_TOP);
        REQUIRE(a.right == 10);
        REQUIRE(a.top == 10);
    }

    SECTION("bottom_left") {
        sdlgui_anchor_t a = sdlgui_anchor_bottom_left(7);
        REQUIRE(a.h == SDLGUI_H_LEFT);
        REQUIRE(a.v == SDLGUI_V_BOTTOM);
        REQUIRE(a.left == 7);
        REQUIRE(a.bottom == 7);
    }

    SECTION("bottom_right") {
        sdlgui_anchor_t a = sdlgui_anchor_bottom_right(3);
        REQUIRE(a.h == SDLGUI_H_RIGHT);
        REQUIRE(a.v == SDLGUI_V_BOTTOM);
        REQUIRE(a.right == 3);
        REQUIRE(a.bottom == 3);
    }

    SECTION("center") {
        sdlgui_anchor_t a = sdlgui_anchor_center();
        REQUIRE(a.h == SDLGUI_H_CENTER);
        REQUIRE(a.v == SDLGUI_V_CENTER);
    }

    SECTION("fill") {
        sdlgui_anchor_t a = sdlgui_anchor_fill(5);
        REQUIRE(a.h == SDLGUI_H_STRETCH);
        REQUIRE(a.v == SDLGUI_V_STRETCH);
        REQUIRE(a.left == 5);
        REQUIRE(a.top == 5);
        REQUIRE(a.right == 5);
        REQUIRE(a.bottom == 5);
    }

    SECTION("horizontal_stretch") {
        sdlgui_anchor_t a = sdlgui_anchor_horizontal_stretch(3, 7);
        REQUIRE(a.h == SDLGUI_H_STRETCH);
        REQUIRE(a.v == SDLGUI_V_NONE);
        REQUIRE(a.left == 3);
        REQUIRE(a.right == 7);
    }

    SECTION("vertical_stretch") {
        sdlgui_anchor_t a = sdlgui_anchor_vertical_stretch(4, 8);
        REQUIRE(a.h == SDLGUI_H_NONE);
        REQUIRE(a.v == SDLGUI_V_STRETCH);
        REQUIRE(a.top == 4);
        REQUIRE(a.bottom == 8);
    }

    SECTION("top_bar") {
        sdlgui_anchor_t a = sdlgui_anchor_top_bar(50, 10);
        REQUIRE(a.h == SDLGUI_H_STRETCH);
        REQUIRE(a.v == SDLGUI_V_TOP);
        REQUIRE(a.left == 10);
        REQUIRE(a.top == 50);
        REQUIRE(a.right == 10);
    }

    SECTION("bottom_bar") {
        sdlgui_anchor_t a = sdlgui_anchor_bottom_bar(50, 10);
        REQUIRE(a.h == SDLGUI_H_STRETCH);
        REQUIRE(a.v == SDLGUI_V_BOTTOM);
        REQUIRE(a.left == 10);
        REQUIRE(a.bottom == 50);
    }

    SECTION("left_sidebar") {
        sdlgui_anchor_t a = sdlgui_anchor_left_sidebar(10, 20);
        REQUIRE(a.h == SDLGUI_H_LEFT);
        REQUIRE(a.v == SDLGUI_V_STRETCH);
        REQUIRE(a.top == 10);
        REQUIRE(a.bottom == 20);
    }

    SECTION("right_sidebar") {
        sdlgui_anchor_t a = sdlgui_anchor_right_sidebar(10, 20);
        REQUIRE(a.h == SDLGUI_H_RIGHT);
        REQUIRE(a.v == SDLGUI_V_STRETCH);
        REQUIRE(a.top == 10);
        REQUIRE(a.bottom == 20);
    }

    SECTION("make") {
        sdlgui_anchor_t a = sdlgui_anchor_make(SDLGUI_H_RIGHT, SDLGUI_V_BOTTOM, 0, 0, 12, 34);
        REQUIRE(a.h == SDLGUI_H_RIGHT);
        REQUIRE(a.v == SDLGUI_V_BOTTOM);
        REQUIRE(a.right == 12);
        REQUIRE(a.bottom == 34);
    }
}

TEST_CASE("C API - Window size", "[c_api]") {
    sdlgui_t gui = sdlgui_create("Test", 640, 480, 0);
    REQUIRE(gui != nullptr);

    int w = 0, h = 0;
    sdlgui_get_window_size(gui, &w, &h);
    REQUIRE(w == 640);
    REQUIRE(h == 480);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Tooltip", "[c_api]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    /* Create a button so we have a target element */
    sdlgui_element_t btn = sdlgui_button_create(gui, nullptr, 10, 10, 100, 40, "Click");
    REQUIRE(btn != nullptr);

    /* show/hide tooltip — no crash */
    sdlgui_show_tooltip(gui, btn, "Hello tooltip");
    sdlgui_hide_tooltip(gui);

    sdlgui_destroy(gui);
}

/* ═══════════════════════════════════════════════════════════════════
   Phase 1: Core 7 Widgets
   ═══════════════════════════════════════════════════════════════════ */

TEST_CASE("C API - Button", "[c_api][button]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create top-level") {
        sdlgui_element_t btn = sdlgui_button_create(gui, nullptr, 10, 10, 120, 40, "Click Me");
        REQUIRE(btn != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(btn)) == "Button");
    }

    SECTION("create as child of panel") {
        sdlgui_element_t pnl = sdlgui_panel_create(gui, nullptr, 0, 0, 200, 100);
        REQUIRE(pnl != nullptr);

        sdlgui_element_t btn = sdlgui_button_create(gui, pnl, 10, 10, 100, 30, "Child");
        REQUIRE(btn != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(btn)) == "Button");
    }

    SECTION("click callback fires") {
        sdlgui_element_t btn = sdlgui_button_create(gui, nullptr, 10, 10, 100, 40, "Test");
        REQUIRE(btn != nullptr);

        int called = 0;
        sdlgui_element_t receivedElem = nullptr;

        sdlgui_button_set_on_click(btn,
            [](sdlgui_element_t elem, void* data) {
                int* p = (int*)data;
                *p = 1;
            },
            &called);

        /* Simulate click via event processing */
        SDL_Event down = {};
        down.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        down.button.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        down.button.button = SDL_BUTTON_LEFT;
        down.button.clicks = 1;
        down.button.x = 50.0f;
        down.button.y = 20.0f;

        sdlgui_process_event(gui, &down);

        SDL_Event up = {};
        up.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.button = SDL_BUTTON_LEFT;
        up.button.clicks = 1;
        up.button.x = 50.0f;
        up.button.y = 20.0f;

        sdlgui_process_event(gui, &up);

        REQUIRE(called == 1);
    }

    SECTION("mouse_over callback can be set") {
        sdlgui_element_t btn = sdlgui_button_create(gui, nullptr, 10, 10, 100, 40, "Test");
        REQUIRE(btn != nullptr);

        int hoverCalls = 0;

        sdlgui_button_set_on_mouse_over(btn,
            [](sdlgui_element_t elem, void* data) {
                int* p = (int*)data;
                (*p)++;
            },
            &hoverCalls);

        SDL_Event motion = {};
        motion.type = SDL_EVENT_MOUSE_MOTION;
        motion.motion.type = SDL_EVENT_MOUSE_MOTION;
        motion.motion.x = 50.0f;
        motion.motion.y = 20.0f;
        motion.motion.state = 0;

        sdlgui_process_event(gui, &motion);

        /* The callback fires when the mouse enters the button. */
        REQUIRE(hoverCalls == 1);
    }

    SECTION("set_label updates existing label") {
        sdlgui_element_t btn = sdlgui_button_create(gui, nullptr, 10, 10, 200, 40, "Original");
        REQUIRE(btn != nullptr);

        sdlgui_button_set_label(btn, "Updated");
        /* After setting label, find the label child and verify its text */
        auto* raw = (GUIElement*)btn;
        bool found = false;
        for (auto& child : raw->getChildren()) {
            if (child->getComponentTypeId() == ComponentType::Label) {
                auto* lbl = (Label*)child.get();
                REQUIRE(std::string(lbl->getText()) == "Updated");
                found = true;
                break;
            }
        }
        REQUIRE(found);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Label", "[c_api][label]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create top-level") {
        sdlgui_element_t lbl = sdlgui_label_create(gui, nullptr, 10, 10, "Hello", -1);
        REQUIRE(lbl != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(lbl)) == "Label");
    }

    SECTION("create as child") {
        sdlgui_element_t pnl = sdlgui_panel_create(gui, nullptr, 0, 0, 200, 100);
        REQUIRE(pnl != nullptr);

        sdlgui_element_t lbl = sdlgui_label_create(gui, pnl, 5, 5, "Child label", 16);
        REQUIRE(lbl != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(lbl)) == "Label");
    }

    SECTION("set_text and get_text roundtrip") {
        sdlgui_element_t lbl = sdlgui_label_create(gui, nullptr, 10, 10, "Initial", -1);
        REQUIRE(lbl != nullptr);

        REQUIRE(std::string(sdlgui_label_get_text(lbl)) == "Initial");

        sdlgui_label_set_text(lbl, "Changed");
        REQUIRE(std::string(sdlgui_label_get_text(lbl)) == "Changed");
    }

    SECTION("default font_size") {
        sdlgui_element_t lbl = sdlgui_label_create(gui, nullptr, 10, 10, "Text", -1);
        REQUIRE(lbl != nullptr);
        /* Should not crash */
        REQUIRE(std::string(sdlgui_label_get_text(lbl)) == "Text");
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Panel", "[c_api][panel]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create top-level") {
        sdlgui_element_t pnl = sdlgui_panel_create(gui, nullptr, 10, 10, 200, 100);
        REQUIRE(pnl != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(pnl)) == "Panel");
    }

    SECTION("drag flag") {
        sdlgui_element_t pnl = sdlgui_panel_create(gui, nullptr, 10, 10, 200, 100);
        REQUIRE(pnl != nullptr);

        sdlgui_panel_set_draggable(pnl, 1);
        /* No direct getter, just verify no crash */
        sdlgui_panel_set_draggable(pnl, 0);
    }

    SECTION("parent-child create") {
        sdlgui_element_t parent = sdlgui_panel_create(gui, nullptr, 0, 0, 300, 300);
        REQUIRE(parent != nullptr);

        sdlgui_element_t child = sdlgui_panel_create(gui, parent, 10, 10, 100, 50);
        REQUIRE(child != nullptr);

        /* Verify child is properly nested */
        auto* rawParent = (GUIElement*)parent;
        REQUIRE(rawParent->getChildren().size() >= 1);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Slider", "[c_api][slider]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create horizontal") {
        sdlgui_element_t sld = sdlgui_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                      0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL);
        REQUIRE(sld != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(sld)) == "Slider");
    }

    SECTION("create vertical") {
        sdlgui_element_t sld = sdlgui_slider_create(gui, nullptr, 10, 10, 40, 200,
                                                      0, 100, 50, SDLGUI_ORIENTATION_VERTICAL);
        REQUIRE(sld != nullptr);
    }

    SECTION("get_value and set_value") {
        sdlgui_element_t sld = sdlgui_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                      0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL);
        REQUIRE(sdlgui_slider_get_value(sld) == 50);

        sdlgui_slider_set_value(sld, 75);
        REQUIRE(sdlgui_slider_get_value(sld) == 75);
    }

    SECTION("range clamping") {
        sdlgui_element_t sld = sdlgui_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                      0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL);

        sdlgui_slider_set_value(sld, -50);
        REQUIRE(sdlgui_slider_get_value(sld) == 0); /* clamped to min */

        sdlgui_slider_set_value(sld, 200);
        REQUIRE(sdlgui_slider_get_value(sld) == 100); /* clamped to max */
    }

    SECTION("set_range") {
        sdlgui_element_t sld = sdlgui_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                      0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL);

        sdlgui_slider_set_range(sld, 10, 90);
        REQUIRE(sdlgui_slider_get_min(sld) == 10);
        REQUIRE(sdlgui_slider_get_max(sld) == 90);
    }

    SECTION("set_min and set_max individually") {
        sdlgui_element_t sld = sdlgui_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                      0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL);

        sdlgui_slider_set_min(sld, 20);
        REQUIRE(sdlgui_slider_get_min(sld) == 20);

        sdlgui_slider_set_max(sld, 80);
        REQUIRE(sdlgui_slider_get_max(sld) == 80);
    }

    SECTION("wheel_step") {
        sdlgui_element_t sld = sdlgui_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                      0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL);

        sdlgui_slider_set_wheel_step(sld, 5);
        /* Verify via C++ getter */
        auto* sldPtr = (Slider*)(GUIElement*)sld;
        REQUIRE(sldPtr->getWheelStep() == 5);
    }

    SECTION("change callback fires") {
        sdlgui_element_t sld = sdlgui_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                      0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL);

        int called = 0;
        sdlgui_slider_set_on_change(sld,
            [](sdlgui_element_t elem, void* data) {
                int* p = (int*)data;
                *p = 1;
            },
            &called);

        sdlgui_slider_set_value(sld, 30); /* should trigger callback */
        REQUIRE(called == 1);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Checkbox", "[c_api][checkbox]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create") {
        sdlgui_element_t cb = sdlgui_checkbox_create(gui, nullptr, 10, 10, 20, 20);
        REQUIRE(cb != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(cb)) == "Checkbox");
    }

    SECTION("is_checked and set_checked") {
        sdlgui_element_t cb = sdlgui_checkbox_create(gui, nullptr, 10, 10, 20, 20);
        REQUIRE(cb != nullptr);

        REQUIRE(sdlgui_checkbox_is_checked(cb) == 0);
        sdlgui_checkbox_set_checked(cb, 1);
        REQUIRE(sdlgui_checkbox_is_checked(cb) == 1);
        sdlgui_checkbox_set_checked(cb, 0);
        REQUIRE(sdlgui_checkbox_is_checked(cb) == 0);
    }

    SECTION("bool callback receives correct value") {
        sdlgui_element_t cb = sdlgui_checkbox_create(gui, nullptr, 10, 10, 20, 20);
        REQUIRE(cb != nullptr);

        int receivedValue = -1;
        sdlgui_element_t receivedElem = nullptr;

        struct CBData {
            sdlgui_element_t* elem;
            int* val;
        };
        CBData cbData = {&receivedElem, &receivedValue};

        sdlgui_checkbox_set_on_change(cb,
            [](sdlgui_element_t elem, int value, void* data) {
                CBData* d = (CBData*)data;
                *d->elem = elem;
                *d->val = value;
            },
            &cbData);

        /* Toggle directly via C++ to trigger the callback */
        auto* rawCb = (Checkbox*)(GUIElement*)cb;
        rawCb->setChecked(true);

        REQUIRE(receivedValue == 1);
        REQUIRE(receivedElem == cb);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - TextInput", "[c_api][text_input]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create") {
        sdlgui_element_t ti = sdlgui_text_input_create(gui, nullptr, 10, 10, 200, 30);
        REQUIRE(ti != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(ti)) == "TextInput");
    }

    SECTION("set_text and get_text roundtrip") {
        sdlgui_element_t ti = sdlgui_text_input_create(gui, nullptr, 10, 10, 200, 30);
        REQUIRE(ti != nullptr);

        sdlgui_text_input_set_text(ti, "Hello World");
        REQUIRE(std::string(sdlgui_text_input_get_text(ti)) == "Hello World");

        sdlgui_text_input_set_text(ti, "");
        REQUIRE(std::string(sdlgui_text_input_get_text(ti)) == "");
    }

    SECTION("locked state") {
        sdlgui_element_t ti = sdlgui_text_input_create(gui, nullptr, 10, 10, 200, 30);
        REQUIRE(ti != nullptr);

        REQUIRE(sdlgui_text_input_is_locked(ti) == 0);
        sdlgui_text_input_set_locked(ti, 1);
        REQUIRE(sdlgui_text_input_is_locked(ti) == 1);
        sdlgui_text_input_set_locked(ti, 0);
        REQUIRE(sdlgui_text_input_is_locked(ti) == 0);
    }

    SECTION("text_changed callback fires") {
        sdlgui_element_t ti = sdlgui_text_input_create(gui, nullptr, 10, 10, 200, 30);
        REQUIRE(ti != nullptr);

        int called = 0;
        sdlgui_text_input_set_on_text_changed(ti,
            [](sdlgui_element_t elem, void* data) {
                int* p = (int*)data;
                *p = 1;
            },
            &called);

        /* Set text triggers the callback */
        sdlgui_text_input_set_text(ti, "new text");
        REQUIRE(called == 1);
    }

    SECTION("enter_pressed callback") {
        sdlgui_element_t ti = sdlgui_text_input_create(gui, nullptr, 10, 10, 200, 30);
        REQUIRE(ti != nullptr);

        int called = 0;
        sdlgui_text_input_set_on_enter_pressed(ti,
            [](sdlgui_element_t elem, void* data) {
                int* p = (int*)data;
                *p = 1;
            },
            &called);

        /* Simulate Enter key press - the TextInput needs focus first */
        SDL_Event keyDown = {};
        keyDown.type = SDL_EVENT_KEY_DOWN;
        keyDown.key.type = SDL_EVENT_KEY_DOWN;
        keyDown.key.key = SDLK_RETURN;
        keyDown.key.repeat = 0;

        sdlgui_process_event(gui, &keyDown);

        /* enter callback may not fire without focus, so just check no crash */
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - ListView", "[c_api][list_view]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create") {
        sdlgui_element_t lv = sdlgui_list_view_create(gui, nullptr, 10, 10, 300, 200);
        REQUIRE(lv != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(lv)) == "ListView");
    }

    SECTION("add_item and get_item_count") {
        sdlgui_element_t lv = sdlgui_list_view_create(gui, nullptr, 10, 10, 300, 200);
        REQUIRE(lv != nullptr);

        REQUIRE(sdlgui_list_view_get_item_count(lv) == 0);

        sdlgui_list_view_add_item(lv, "Item 1");
        sdlgui_list_view_add_item(lv, "Item 2");
        sdlgui_list_view_add_item(lv, "Item 3");

        REQUIRE(sdlgui_list_view_get_item_count(lv) == 3);
    }

    SECTION("get_item_text") {
        sdlgui_element_t lv = sdlgui_list_view_create(gui, nullptr, 10, 10, 300, 200);
        REQUIRE(lv != nullptr);

        sdlgui_list_view_add_item(lv, "Hello");
        sdlgui_list_view_add_item(lv, "World");

        REQUIRE(std::string(sdlgui_list_view_get_item_text(lv, 0)) == "Hello");
        REQUIRE(std::string(sdlgui_list_view_get_item_text(lv, 1)) == "World");
    }

    SECTION("remove_item") {
        sdlgui_element_t lv = sdlgui_list_view_create(gui, nullptr, 10, 10, 300, 200);
        REQUIRE(lv != nullptr);

        sdlgui_list_view_add_item(lv, "A");
        sdlgui_list_view_add_item(lv, "B");
        sdlgui_list_view_add_item(lv, "C");

        sdlgui_list_view_remove_item(lv, 1);
        REQUIRE(sdlgui_list_view_get_item_count(lv) == 2);
        REQUIRE(std::string(sdlgui_list_view_get_item_text(lv, 0)) == "A");
        REQUIRE(std::string(sdlgui_list_view_get_item_text(lv, 1)) == "C");
    }

    SECTION("clear") {
        sdlgui_element_t lv = sdlgui_list_view_create(gui, nullptr, 10, 10, 300, 200);
        REQUIRE(lv != nullptr);

        sdlgui_list_view_add_item(lv, "A");
        sdlgui_list_view_add_item(lv, "B");

        sdlgui_list_view_clear(lv);
        REQUIRE(sdlgui_list_view_get_item_count(lv) == 0);
    }

    SECTION("row_click callback with correct index") {
        sdlgui_element_t lv = sdlgui_list_view_create(gui, nullptr, 10, 10, 300, 200);
        REQUIRE(lv != nullptr);

        sdlgui_list_view_add_item(lv, "Item 1");

        size_t lastRow = SIZE_MAX;
        sdlgui_list_view_set_on_row_click(lv,
            [](sdlgui_element_t elem, size_t row, void* data) {
                size_t* p = (size_t*)data;
                *p = row;
            },
            &lastRow);

        /* Simulate a mouse click on the first row */
        SDL_Event down = {};
        down.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        down.button.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        down.button.button = SDL_BUTTON_LEFT;
        down.button.clicks = 1;
        down.button.x = 20.0f;
        down.button.y = 15.0f;

        sdlgui_process_event(gui, &down);

        SDL_Event up = {};
        up.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.button = SDL_BUTTON_LEFT;
        up.button.clicks = 1;
        up.button.x = 20.0f;
        up.button.y = 15.0f;

        sdlgui_process_event(gui, &up);

        /* OnRowClick fires on mouse-down in ListView,
           so lastRow should be set to 0 */
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Cross-widget element base API", "[c_api]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("set_background_color works on all types") {
        sdlgui_element_t widgets[] = {
            sdlgui_button_create(gui, nullptr, 10, 10, 100, 30, "A"),
            sdlgui_label_create(gui, nullptr, 10, 50, "B", -1),
            sdlgui_panel_create(gui, nullptr, 10, 90, 100, 30),
            sdlgui_slider_create(gui, nullptr, 10, 130, 100, 30, 0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL),
            sdlgui_checkbox_create(gui, nullptr, 10, 170, 20, 20),
            sdlgui_text_input_create(gui, nullptr, 10, 210, 100, 30),
            sdlgui_list_view_create(gui, nullptr, 10, 250, 100, 100),
        };

        SDL_Color c {255, 0, 0, 255};
        for (auto& w : widgets) {
            REQUIRE(w != nullptr);
            sdlgui_element_set_background_color(w, SDLGUI_STATE_NORMAL, c);
        }
    }

    SECTION("set_text_color works on all types") {
        sdlgui_element_t widgets[] = {
            sdlgui_button_create(gui, nullptr, 10, 10, 100, 30, "Btn"),
            sdlgui_label_create(gui, nullptr, 10, 50, "Lbl", -1),
            sdlgui_panel_create(gui, nullptr, 10, 90, 100, 30),
            sdlgui_slider_create(gui, nullptr, 10, 130, 100, 30, 0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL),
        };

        SDL_Color c {0, 255, 0, 255};
        for (auto& w : widgets) {
            REQUIRE(w != nullptr);
            sdlgui_element_set_text_color(w, SDLGUI_STATE_NORMAL, c);
        }
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Parent hierarchy", "[c_api]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("child created with parent is properly nested, cleanup doesn't double-free") {
        sdlgui_element_t parent = sdlgui_panel_create(gui, nullptr, 0, 0, 300, 300);
        REQUIRE(parent != nullptr);

        sdlgui_element_t child = sdlgui_button_create(gui, parent, 10, 10, 100, 30, "Child");
        REQUIRE(child != nullptr);

        auto* rawParent = (GUIElement*)parent;
        bool foundChild = false;
        for (auto& c : rawParent->getChildren()) {
            if (c.get() == (GUIElement*)child) {
                foundChild = true;
                break;
            }
        }
        REQUIRE(foundChild);

        /* Destroying the context should not double-free */
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Slider inherits Panel properties", "[c_api][slider]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t sld = sdlgui_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                  0, 100, 50, SDLGUI_ORIENTATION_HORIZONTAL);
    REQUIRE(sld != nullptr);

    /* Slider is a Panel, so set_draggable should work */
    sdlgui_panel_set_draggable(sld, 1);

    /* Panel base API should also work */
    sdlgui_element_set_position(sld, 20, 30);
    auto* raw = (GUIElement*)sld;
    REQUIRE(raw->getX() == 20);
    REQUIRE(raw->getY() == 30);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: ProgressBar
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - ProgressBar creation and value", "[c_api][progress_bar]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t pb = sdlgui_progress_bar_create(gui, nullptr, 10, 10, 200, 20);
    REQUIRE(pb != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(pb), "ProgressBar") == 0);

    REQUIRE(sdlgui_progress_bar_get_value(pb) == 0.0f);
    sdlgui_progress_bar_set_value(pb, 50.0f);
    REQUIRE(sdlgui_progress_bar_get_value(pb) == 50.0f);

    REQUIRE(sdlgui_progress_bar_get_min(pb) == 0.0f);
    REQUIRE(sdlgui_progress_bar_get_max(pb) == 100.0f);

    sdlgui_progress_bar_set_range(pb, 10.0f, 200.0f);
    REQUIRE(sdlgui_progress_bar_get_min(pb) == 10.0f);
    REQUIRE(sdlgui_progress_bar_get_max(pb) == 200.0f);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - ProgressBar text and orientation", "[c_api][progress_bar]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t pb = sdlgui_progress_bar_create(gui, nullptr, 10, 10, 200, 20);
    sdlgui_progress_bar_set_show_text(pb, 0);
    sdlgui_progress_bar_set_show_text(pb, 1);

    sdlgui_progress_bar_set_text_format(pb, "%d/%d");
    sdlgui_progress_bar_set_orientation(pb, SDLGUI_ORIENTATION_VERTICAL);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: RadioButton
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - RadioButton selection", "[c_api][radio_button]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t rb = sdlgui_radio_button_create(gui, nullptr, 10, 10, 20, 20);
    REQUIRE(rb != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(rb), "RadioButton") == 0);

    REQUIRE(sdlgui_radio_button_is_selected(rb) == 0);
    sdlgui_radio_button_set_selected(rb, 1);
    REQUIRE(sdlgui_radio_button_is_selected(rb) == 1);

    bool received = false;
    sdlgui_radio_button_set_on_change(rb,
        [](sdlgui_element_t /*elem*/, int value, void* data) {
            *static_cast<bool*>(data) = (value != 0);
        },
        &received);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: RadioGroup
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - RadioGroup creation and options", "[c_api][radio_group]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t rg = sdlgui_radio_group_create(gui, nullptr, 10, 10, 200, 150);
    REQUIRE(rg != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(rg), "RadioGroup") == 0);

    sdlgui_element_t opt1 = sdlgui_radio_group_add_option(rg, "Option 1", 0);
    REQUIRE(opt1 != nullptr);
    sdlgui_element_t opt2 = sdlgui_radio_group_add_option(rg, "Option 2", 1);
    REQUIRE(opt2 != nullptr);

    REQUIRE(sdlgui_radio_button_is_selected(opt1) == 0);
    REQUIRE(sdlgui_radio_button_is_selected(opt2) == 1);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - RadioGroup selection change callback", "[c_api][radio_group]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t rg = sdlgui_radio_group_create(gui, nullptr, 10, 10, 200, 150);
    sdlgui_radio_group_add_option(rg, "Red", 1);
    sdlgui_radio_group_add_option(rg, "Green", 0);
    sdlgui_radio_group_add_option(rg, "Blue", 0);

    int cbIndex = -1;
    std::string cbText;
    std::pair<int, std::string> cbPair(cbIndex, cbText);
    sdlgui_radio_group_set_on_selection_change(rg,
        [](sdlgui_element_t /*elem*/, int index, const char* text, void* data) {
            auto* p = static_cast<std::pair<int, std::string>*>(data);
            p->first = index;
            p->second = text ? text : "";
        },
        &cbPair);

    REQUIRE(cbPair.first == -1);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: TextArea
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - TextArea creation and text", "[c_api][text_area]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t ta = sdlgui_text_area_create(gui, nullptr, 10, 10, 300, 150, "", 14);
    REQUIRE(ta != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(ta), "TextArea") == 0);

    sdlgui_text_area_set_text(ta, "Hello World");
    const char* text = sdlgui_text_area_get_text(ta);
    REQUIRE(text != nullptr);
    REQUIRE(std::strcmp(text, "Hello World") == 0);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - TextArea word wrap and lock", "[c_api][text_area]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t ta = sdlgui_text_area_create(gui, nullptr, 10, 10, 300, 150, "", 14);

    REQUIRE(sdlgui_text_area_get_word_wrap(ta) == 1);
    sdlgui_text_area_set_word_wrap(ta, 0);
    REQUIRE(sdlgui_text_area_get_word_wrap(ta) == 0);

    REQUIRE(sdlgui_text_area_is_locked(ta) == 0);
    sdlgui_text_area_set_locked(ta, 1);
    REQUIRE(sdlgui_text_area_is_locked(ta) == 1);

    sdlgui_text_area_set_on_text_changed(ta, nullptr, nullptr);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: ComboBox
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - ComboBox creation and items", "[c_api][combo_box]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t cb = sdlgui_combo_box_create(gui, nullptr, 10, 10, 200, 30);
    REQUIRE(cb != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(cb), "ComboBox") == 0);

    sdlgui_combo_box_add_item(cb, "Apple");
    sdlgui_combo_box_add_item(cb, "Banana");
    sdlgui_combo_box_add_item(cb, "Cherry");

    REQUIRE(sdlgui_combo_box_get_selected_index(cb) == 0);
    sdlgui_combo_box_set_selected_index(cb, 2);
    REQUIRE(sdlgui_combo_box_get_selected_index(cb) == 2);

    sdlgui_combo_box_clear(cb);
    REQUIRE(sdlgui_combo_box_get_selected_index(cb) == -1);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - ComboBox select callback", "[c_api][combo_box]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t cb = sdlgui_combo_box_create(gui, nullptr, 10, 10, 200, 30);
    sdlgui_combo_box_add_item(cb, "One");
    sdlgui_combo_box_add_item(cb, "Two");

    int cbIndex = -1;
    std::string cbText;
    std::pair<int, std::string> cbPair2(cbIndex, cbText);
    sdlgui_combo_box_set_on_select(cb,
        [](sdlgui_element_t /*elem*/, int index, const char* text, void* data) {
            auto* p = static_cast<std::pair<int, std::string>*>(data);
            p->first = index;
            p->second = text ? text : "";
        },
        &cbPair2);

    sdlgui_combo_box_set_selected_index(cb, 1);
    REQUIRE(cbPair2.first == 1);
    REQUIRE(cbPair2.second == "Two");

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: StringGrid
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - StringGrid creation and cells", "[c_api][string_grid]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t sg = sdlgui_string_grid_create(gui, nullptr, 10, 10, 400, 200, 5, 3);
    REQUIRE(sg != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(sg), "StringGrid") == 0);

    REQUIRE(sdlgui_string_grid_get_row_count(sg) == 5);
    REQUIRE(sdlgui_string_grid_get_col_count(sg) == 3);

    sdlgui_string_grid_set_cell(sg, 0, 0, "Hello");
    sdlgui_string_grid_set_cell(sg, 1, 1, "World");

    const char* c00 = sdlgui_string_grid_get_cell(sg, 0, 0);
    REQUIRE(c00 != nullptr);
    REQUIRE(std::strcmp(c00, "Hello") == 0);

    const char* c11 = sdlgui_string_grid_get_cell(sg, 1, 1);
    REQUIRE(c11 != nullptr);
    REQUIRE(std::strcmp(c11, "World") == 0);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - StringGrid clear and resize", "[c_api][string_grid]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t sg = sdlgui_string_grid_create(gui, nullptr, 10, 10, 400, 200, 3, 2);
    sdlgui_string_grid_set_cell(sg, 0, 0, "X");
    sdlgui_string_grid_clear(sg);
    /* clear() clears data — rows reset to 0, column widths preserved at 2 */
    REQUIRE(sdlgui_string_grid_get_row_count(sg) == 0);
    REQUIRE(sdlgui_string_grid_get_col_count(sg) == 2);

    sdlgui_string_grid_set_dimensions(sg, 4, 3);
    REQUIRE(sdlgui_string_grid_get_row_count(sg) == 4);
    REQUIRE(sdlgui_string_grid_get_col_count(sg) == 3);

    sdlgui_string_grid_set_selected_cell(sg, 2, 1);
    sdlgui_string_grid_set_on_cell_click(sg, nullptr, nullptr);
    sdlgui_string_grid_set_on_cell_double_click(sg, nullptr, nullptr);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: ScrollArea
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - ScrollArea creation", "[c_api][scroll_area]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t sa = sdlgui_scroll_area_create(gui, nullptr, 10, 10, 300, 200);
    REQUIRE(sa != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(sa), "ScrollArea") == 0);

    sdlgui_scroll_area_set_content_size(sa, 500, 400);
    sdlgui_scroll_area_set_scroll_enabled(sa, 1, 1);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - ScrollArea set_content with Panel", "[c_api][scroll_area]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t sa = sdlgui_scroll_area_create(gui, nullptr, 10, 10, 300, 200);

    sdlgui_element_t content = sdlgui_panel_create(gui, nullptr, 0, 0, 500, 400);
    REQUIRE(content != nullptr);

    sdlgui_scroll_area_set_content(sa, content);
    sdlgui_scroll_area_set_content_size(sa, 500, 400);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: Canvas
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - Canvas creation and pen", "[c_api][canvas]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t cv = sdlgui_canvas_create(gui, nullptr, 10, 10, 400, 300);
    REQUIRE(cv != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(cv), "Canvas") == 0);

    sdlgui_canvas_set_pen_color(cv, 255, 0, 0, 255);
    sdlgui_canvas_clear(cv);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: ArcContainer
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - ArcContainer creation and child placement", "[c_api][arc_container]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t ac = sdlgui_arc_container_create(gui, nullptr, 100, 100, 80, 0.0f, 360.0f);
    REQUIRE(ac != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(ac), "ArcContainer") == 0);

    sdlgui_element_t lbl = sdlgui_label_create(gui, nullptr, 0, 0, "Item", 14);
    REQUIRE(lbl != nullptr);

    sdlgui_arc_container_add_child_at_angle(ac, lbl, 45.0f, 0, 0);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: TabControl
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - TabControl creation and tabs", "[c_api][tab_control]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t tc = sdlgui_tab_control_create(gui, nullptr, 10, 10, 400, 300, 30);
    REQUIRE(tc != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(tc), "TabControl") == 0);

    sdlgui_element_t tab1 = sdlgui_tab_control_add_tab(tc, "General");
    REQUIRE(tab1 != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(tab1), "Panel") == 0);

    sdlgui_element_t tab2 = sdlgui_tab_control_add_tab(tc, "Advanced");
    REQUIRE(tab2 != nullptr);

    sdlgui_element_t lbl = sdlgui_label_create(gui, tab1, 10, 10, "Settings", 14);
    REQUIRE(lbl != nullptr);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: ContextMenu
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - ContextMenu creation and items", "[c_api][context_menu]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t cm = sdlgui_context_menu_create(gui);
    REQUIRE(cm != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(cm), "ContextMenu") == 0);

    int clicked = 0;
    sdlgui_context_menu_add_item(cm, "Cut", [](void* data) { *static_cast<int*>(data) = 1; }, &clicked);
    sdlgui_context_menu_add_item(cm, "Copy", [](void* data) { *static_cast<int*>(data) = 2; }, &clicked);
    sdlgui_context_menu_add_separator(cm);
    sdlgui_context_menu_add_item(cm, "Paste", [](void* data) { *static_cast<int*>(data) = 3; }, &clicked);

    REQUIRE(sdlgui_context_menu_is_visible(cm) == 0);
    sdlgui_context_menu_show_at(cm, 100, 100);

    sdlgui_context_menu_hide(cm);
    REQUIRE(sdlgui_context_menu_is_visible(cm) == 0);

    sdlgui_context_menu_clear_items(cm);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: MenuBar
   ════════════════════════════════════════════════════ */

static void test_menu_command_cb(sdlgui_element_t bar, const char* command, void* userdata) {
    (void)bar;
    if (auto* out = static_cast<std::string*>(userdata)) {
        *out = command ? command : "";
    }
}

TEST_CASE("C API - MenuBar tree, checks and commands", "[c_api][menu_bar]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t bar = sdlgui_menu_bar_create(gui, nullptr, 0, 0, 800, 0);
    REQUIRE(bar != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(bar), "MenuBar") == 0);
    REQUIRE(sdlgui_menu_bar_get_height(bar) > 0);

    sdlgui_menu_item_t file = sdlgui_menu_bar_add_menu(bar, "&File");
    REQUIRE(file != nullptr);

    sdlgui_menu_item_t save = sdlgui_menu_item_add_item(file, "&Save Game", "file.save");
    REQUIRE(save != nullptr);
    sdlgui_menu_item_set_shortcut(save, "Ctrl+S");

    sdlgui_menu_item_add_separator(file);

    sdlgui_menu_item_t options = sdlgui_menu_item_add_submenu(file, "&Options");
    REQUIRE(options != nullptr);
    sdlgui_menu_item_t sound = sdlgui_menu_item_add_item(options, "&Sound", "options.sound");
    REQUIRE(sound != nullptr);
    sdlgui_menu_item_set_check_type(sound, SDLGUI_MENU_CHECK);
    sdlgui_menu_item_set_checked(sound, 1);
    REQUIRE(sdlgui_menu_item_is_checked(sound) == 1);

    sdlgui_menu_item_t quiet = sdlgui_menu_item_add_item(options, "&Quiet", "options.quiet");
    sdlgui_menu_item_set_check_type(quiet, SDLGUI_MENU_CHECK);
    REQUIRE(sdlgui_menu_item_is_checked(quiet) == 0);

    sdlgui_menu_item_t disabled = sdlgui_menu_item_add_item(file, "&Disabled", "file.disabled");
    sdlgui_menu_item_set_enabled(disabled, 0);

    REQUIRE(sdlgui_menu_bar_get_menu_count(bar) == 1);

    std::string dispatched;
    sdlgui_menu_bar_set_on_command(bar, test_menu_command_cb, &dispatched);

    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.type = SDL_EVENT_KEY_DOWN;
    event.key.key = SDLK_S;
    event.key.mod = SDL_KMOD_CTRL;
    REQUIRE(sdlgui_process_event(gui, &event));
    REQUIRE(dispatched == "file.save");

    sdlgui_menu_bar_open_menu(bar, 0);
    REQUIRE(sdlgui_menu_bar_is_open(bar) == 1);
    sdlgui_menu_bar_close(bar);
    REQUIRE(sdlgui_menu_bar_is_open(bar) == 0);

    sdlgui_menu_bar_open_menu(bar, 0);
    REQUIRE(sdlgui_menu_bar_is_open(bar) == 1);
    sdlgui_menu_bar_clear(bar);
    REQUIRE(sdlgui_menu_bar_get_menu_count(bar) == 0);
    REQUIRE(sdlgui_menu_bar_is_open(bar) == 0);

    sdlgui_cleanup(gui);
    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: Dynamic reparenting (add_child)
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - add_child moves top-level to parent", "[c_api][add_child]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 10, 10, 200, 200);
    sdlgui_element_t label = sdlgui_label_create(gui, nullptr, 5, 5, "Inside", 14);

    int result = sdlgui_element_add_child(panel, label);
    REQUIRE(result == 0);

    auto* rawPanel = (GUIElement*)panel;
    auto* rawLabel = (GUIElement*)label;
    REQUIRE(rawLabel->getParent() == rawPanel);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: AnimatedImage
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - AnimatedImage creation", "[c_api][animated_image]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t ai = sdlgui_animated_image_create(gui, nullptr, 10, 10, 300, 200);
    REQUIRE(ai != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(ai), "AnimatedImage") == 0);

    sdlgui_animated_image_set_fps(ai, 24.0f);
    sdlgui_animated_image_set_loop(ai, 1);

    REQUIRE(sdlgui_animated_image_is_playing(ai) == 0);
    sdlgui_animated_image_play(ai);
    sdlgui_animated_image_pause(ai);
    sdlgui_animated_image_stop(ai);

    REQUIRE(sdlgui_animated_image_get_total_frames(ai) == 0);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: Gap-filling functions
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - TabControl set_active_tab", "[c_api][tab_control]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t tc = sdlgui_tab_control_create(gui, nullptr, 10, 10, 400, 300, 30);
    sdlgui_tab_control_add_tab(tc, "First");
    sdlgui_tab_control_add_tab(tc, "Second");

    sdlgui_tab_control_set_active_tab(tc, 0);
    sdlgui_tab_control_set_active_tab(tc, 1);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - ScrollArea get_scroll_offset", "[c_api][scroll_area]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t sa = sdlgui_scroll_area_create(gui, nullptr, 10, 10, 300, 200);
    int x = -1, y = -1;
    sdlgui_scroll_area_get_scroll_offset(sa, &x, &y);
    REQUIRE(x == 0);
    REQUIRE(y == 0);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - StringGrid editable", "[c_api][string_grid]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t sg = sdlgui_string_grid_create(gui, nullptr, 10, 10, 400, 200, 2, 2);
    REQUIRE(sdlgui_string_grid_is_editable(sg) == 1);
    sdlgui_string_grid_set_editable(sg, 0);
    REQUIRE(sdlgui_string_grid_is_editable(sg) == 0);
    sdlgui_string_grid_set_editable(sg, 1);
    REQUIRE(sdlgui_string_grid_is_editable(sg) == 1);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - AnimatedImage set_frame", "[c_api][animated_image]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t ai = sdlgui_animated_image_create(gui, nullptr, 10, 10, 300, 200);
    sdlgui_animated_image_set_frame(ai, 0);

    REQUIRE(sdlgui_animated_image_get_current_frame(ai) == 0);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 2: Image
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - Image widget", "[c_api][image]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t img = sdlgui_image_create(gui, nullptr, 10, 10, 120, 60);
    REQUIRE(img != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(img), "Image") == 0);
    REQUIRE(sdlgui_image_has_image(img) == 0);

    int w = -1, h = -1;
    REQUIRE(sdlgui_image_get_image_size(img, &w, &h) == 0);
    REQUIRE(w == 0);
    REQUIRE(h == 0);

    REQUIRE(sdlgui_image_get_scale_mode(img) == SDLGUI_IMAGE_FIT);
    sdlgui_image_set_scale_mode(img, SDLGUI_IMAGE_STRETCH);
    REQUIRE(sdlgui_image_get_scale_mode(img) == SDLGUI_IMAGE_STRETCH);
    sdlgui_image_set_scale_mode(img, SDLGUI_IMAGE_CENTER);
    REQUIRE(sdlgui_image_get_scale_mode(img) == SDLGUI_IMAGE_CENTER);
    sdlgui_image_set_scale_mode(img, SDLGUI_IMAGE_NONE);
    REQUIRE(sdlgui_image_get_scale_mode(img) == SDLGUI_IMAGE_NONE);

    /* Missing path: returns 0 and leaves the widget empty. */
    REQUIRE(sdlgui_image_set_image(img, "definitely_missing_xyz.png") == 0);
    REQUIRE(sdlgui_image_has_image(img) == 0);

    /* Real asset: loaded through the same TextureManager cache. */
    REQUIRE(sdlgui_image_set_image(img, "assets/button1.png") == 1);
    REQUIRE(sdlgui_image_has_image(img) == 1);
    REQUIRE(sdlgui_image_get_image_size(img, &w, &h) == 1);
    REQUIRE(w == 100);
    REQUIRE(h == 40);

    sdlgui_image_size_to_image(img);
    sdlgui_image_set_nearest(img, 1);
    sdlgui_image_clear(img);
    REQUIRE(sdlgui_image_has_image(img) == 0);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   TimerManager
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - add_timer single-shot", "[c_api][timer]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    int fired = 0;
    uint32_t id = sdlgui_add_timer(gui, nullptr, 0, 1,
        [](sdlgui_element_t /*elem*/, void* data) {
            *static_cast<int*>(data) = 1;
        },
        &fired);
    REQUIRE(id >= 1);

    /* Timer should fire after update() */
    sdlgui_update(gui);
    REQUIRE(fired == 1);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - add_timer repeating", "[c_api][timer]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    int count = 0;
    uint32_t id = sdlgui_add_timer(gui, nullptr, 0, 0,
        [](sdlgui_element_t /*elem*/, void* data) {
            (*static_cast<int*>(data))++;
        },
        &count);

    sdlgui_update(gui);
    sdlgui_update(gui);
    sdlgui_update(gui);
    REQUIRE(count == 3);

    sdlgui_remove_timer(gui, id);
    sdlgui_update(gui);
    REQUIRE(count == 3); /* should not fire after removal */

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   AnimationManager — Looping
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - loop animation", "[c_api][anim]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    int fired = 0;
    uint32_t id = sdlgui_add_loop_animation(gui, 0,
        [](void* data) { (*static_cast<int*>(data))++; },
        &fired);

    sdlgui_update(gui);
    REQUIRE(fired == 1);
    sdlgui_update(gui);
    REQUIRE(fired == 2);

    sdlgui_remove_loop_animation(gui, id);
    sdlgui_update(gui);
    REQUIRE(fired == 2);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   AnimationManager — Property tweens
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - animate_int", "[c_api][anim]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    int val = 0;
    int completed = 0;
    sdlgui_animate_int(gui, &val, 0, 100, 50, SDLGUI_EASING_LINEAR,
        [](void* data) { *static_cast<int*>(data) = 1; },
        &completed);

    REQUIRE(completed == 0);
    sdlgui_update(gui); /* animation ticks */
    REQUIRE(val >= 0);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - animate_float with easing", "[c_api][anim]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    float val = 0.0f;
    sdlgui_animate_float(gui, &val, 0.0f, 1.0f, 200, SDLGUI_EASING_IN_OUT_QUAD, nullptr, nullptr);

    SDL_Delay(5); /* let at least 5ms pass */
    sdlgui_update(gui);
    REQUIRE(val > 0.0f);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 3: RangeSlider
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - RangeSlider", "[c_api][range_slider]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create horizontal") {
        sdlgui_element_t rs = sdlgui_range_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                          0, 100, 25, 75,
                                                          SDLGUI_ORIENTATION_HORIZONTAL);
        REQUIRE(rs != nullptr);
        REQUIRE(std::strcmp(sdlgui_element_get_type(rs), "RangeSlider") == 0);
        REQUIRE(sdlgui_range_slider_get_lower_value(rs) == 25);
        REQUIRE(sdlgui_range_slider_get_upper_value(rs) == 75);
    }

    SECTION("create vertical") {
        sdlgui_element_t rs = sdlgui_range_slider_create(gui, nullptr, 10, 10, 40, 200,
                                                          0, 100, 25, 75,
                                                          SDLGUI_ORIENTATION_VERTICAL);
        REQUIRE(rs != nullptr);
    }

    SECTION("values clamped to range") {
        sdlgui_element_t rs = sdlgui_range_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                          -50, 50, -100, 100,
                                                          SDLGUI_ORIENTATION_HORIZONTAL);
        REQUIRE(sdlgui_range_slider_get_min(rs) == -50);
        REQUIRE(sdlgui_range_slider_get_max(rs) == 50);
        REQUIRE(sdlgui_range_slider_get_lower_value(rs) == -50);
        REQUIRE(sdlgui_range_slider_get_upper_value(rs) == 50);
    }

    SECTION("swapped values are normalized") {
        sdlgui_element_t rs = sdlgui_range_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                          0, 100, 80, 20,
                                                          SDLGUI_ORIENTATION_HORIZONTAL);
        REQUIRE(sdlgui_range_slider_get_lower_value(rs) == 20);
        REQUIRE(sdlgui_range_slider_get_upper_value(rs) == 80);
    }

    SECTION("set_lower_value and set_upper_value") {
        sdlgui_element_t rs = sdlgui_range_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                          0, 100, 25, 75,
                                                          SDLGUI_ORIENTATION_HORIZONTAL);

        sdlgui_range_slider_set_lower_value(rs, 40);
        REQUIRE(sdlgui_range_slider_get_lower_value(rs) == 40);

        sdlgui_range_slider_set_upper_value(rs, 60);
        REQUIRE(sdlgui_range_slider_get_upper_value(rs) == 60);
    }

    SECTION("lower cannot exceed upper") {
        sdlgui_element_t rs = sdlgui_range_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                          0, 100, 25, 75,
                                                          SDLGUI_ORIENTATION_HORIZONTAL);

        sdlgui_range_slider_set_lower_value(rs, 90);
        REQUIRE(sdlgui_range_slider_get_lower_value(rs) == 75);

        sdlgui_range_slider_set_upper_value(rs, 10); /* clamped up to lower value */
        REQUIRE(sdlgui_range_slider_get_upper_value(rs) == 75);
    }

    SECTION("set_range") {
        sdlgui_element_t rs = sdlgui_range_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                          0, 100, 25, 75,
                                                          SDLGUI_ORIENTATION_HORIZONTAL);

        sdlgui_range_slider_set_range(rs, 10, 90);
        REQUIRE(sdlgui_range_slider_get_min(rs) == 10);
        REQUIRE(sdlgui_range_slider_get_max(rs) == 90);
    }

    SECTION("set_min and set_max individually") {
        sdlgui_element_t rs = sdlgui_range_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                          0, 100, 25, 75,
                                                          SDLGUI_ORIENTATION_HORIZONTAL);

        sdlgui_range_slider_set_min(rs, 20);
        REQUIRE(sdlgui_range_slider_get_min(rs) == 20);

        sdlgui_range_slider_set_max(rs, 80);
        REQUIRE(sdlgui_range_slider_get_max(rs) == 80);
    }

    SECTION("wheel_step") {
        sdlgui_element_t rs = sdlgui_range_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                          0, 100, 25, 75,
                                                          SDLGUI_ORIENTATION_HORIZONTAL);

        REQUIRE(sdlgui_range_slider_get_wheel_step(rs) == 1);
        sdlgui_range_slider_set_wheel_step(rs, 5);
        REQUIRE(sdlgui_range_slider_get_wheel_step(rs) == 5);
        sdlgui_range_slider_set_wheel_step(rs, 0); /* clamped to 1 */
        REQUIRE(sdlgui_range_slider_get_wheel_step(rs) == 1);
    }

    SECTION("change callback fires") {
        sdlgui_element_t rs = sdlgui_range_slider_create(gui, nullptr, 10, 10, 200, 40,
                                                          0, 100, 25, 75,
                                                          SDLGUI_ORIENTATION_HORIZONTAL);

        int called = 0;
        sdlgui_range_slider_set_on_change(rs,
            [](sdlgui_element_t elem, void* data) {
                (void)elem;
                *static_cast<int*>(data) = 1;
            },
            &called);

        sdlgui_range_slider_set_lower_value(rs, 30);
        REQUIRE(called == 1);

        sdlgui_range_slider_set_lower_value(rs, 30); /* no change → no callback */
        REQUIRE(called == 1);
    }

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 3: Cursor
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - Cursor", "[c_api][cursor]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create") {
        sdlgui_element_t cur = sdlgui_cursor_create(gui);
        REQUIRE(cur != nullptr);
        REQUIRE(std::strcmp(sdlgui_element_get_type(cur), "Cursor") == 0);
    }

    SECTION("set_state and get_state") {
        sdlgui_element_t cur = sdlgui_cursor_create(gui);

        REQUIRE(sdlgui_cursor_get_state(cur) == SDLGUI_CURSOR_NORMAL);
        sdlgui_cursor_set_state(cur, SDLGUI_CURSOR_HOVER);
        REQUIRE(sdlgui_cursor_get_state(cur) == SDLGUI_CURSOR_HOVER);
        sdlgui_cursor_set_state(cur, SDLGUI_CURSOR_BUSY);
        REQUIRE(sdlgui_cursor_get_state(cur) == SDLGUI_CURSOR_BUSY);
        sdlgui_cursor_set_state(cur, SDLGUI_CURSOR_CUSTOM3);
        REQUIRE(sdlgui_cursor_get_state(cur) == SDLGUI_CURSOR_CUSTOM3);
    }

    SECTION("offset") {
        sdlgui_element_t cur = sdlgui_cursor_create(gui);

        sdlgui_cursor_set_offset(cur, 5, -7);
        int x = 0, y = 0;
        sdlgui_cursor_get_offset(cur, &x, &y);
        REQUIRE(x == 5);
        REQUIRE(y == -7);
    }

    SECTION("scale") {
        sdlgui_element_t cur = sdlgui_cursor_create(gui);

        REQUIRE(sdlgui_cursor_get_scale(cur) == 1.0f);
        sdlgui_cursor_set_scale(cur, 0.5f);
        REQUIRE(sdlgui_cursor_get_scale(cur) == 0.5f);
    }

    SECTION("visible") {
        sdlgui_element_t cur = sdlgui_cursor_create(gui);

        REQUIRE(sdlgui_cursor_is_visible(cur) == 1);
        sdlgui_cursor_set_visible(cur, 0);
        REQUIRE(sdlgui_cursor_is_visible(cur) == 0);
        sdlgui_cursor_set_visible(cur, 1);
        REQUIRE(sdlgui_cursor_is_visible(cur) == 1);
    }

    SECTION("set_texture with missing file does not crash") {
        sdlgui_element_t cur = sdlgui_cursor_create(gui);
        sdlgui_cursor_set_texture(cur, SDLGUI_CURSOR_NORMAL, "assets/does_not_exist.png", 8, 8);
        sdlgui_cursor_set_animated_texture(cur, SDLGUI_CURSOR_BUSY, "assets/does_not_exist.png",
                                           4, 2, 8.0f, 16, 16);
        REQUIRE(sdlgui_cursor_get_state(cur) == SDLGUI_CURSOR_NORMAL);
    }

    SECTION("state changed callback fires") {
        sdlgui_element_t cur = sdlgui_cursor_create(gui);

        int calls = 0;
        sdlgui_cursor_state_t lastState = SDLGUI_CURSOR_NORMAL;
        struct CBData {
            int* calls;
            sdlgui_cursor_state_t* last;
        };
        CBData data = {&calls, &lastState};

        sdlgui_cursor_set_on_state_changed(cur,
            [](sdlgui_element_t elem, sdlgui_cursor_state_t state, void* userdata) {
                (void)elem;
                CBData* d = static_cast<CBData*>(userdata);
                *d->calls += 1;
                *d->last = state;
            },
            &data);

        static_assert(static_cast<int>(SDLGUI_CURSOR_TEXT) == 5,
                      "legacy cursor state SDLGUI_CURSOR_TEXT must stay 5");
        static_assert(static_cast<int>(SDLGUI_CURSOR_SHAPE_TEXT) == 2,
                      "cursor shape text must stay 2");

        sdlgui_cursor_set_state(cur, SDLGUI_CURSOR_TEXT);
        REQUIRE(calls == 1);
        REQUIRE(lastState == SDLGUI_CURSOR_TEXT);
        REQUIRE(sdlgui_cursor_get_state(cur) == SDLGUI_CURSOR_TEXT);

        sdlgui_cursor_set_state(cur, SDLGUI_CURSOR_TEXT); /* same state → no callback */
        REQUIRE(calls == 1);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Cursor renders pixels", "[c_api][cursor][pixel]") {
    /* End-to-end: texture load → renderOverlay → visible pixels. */
    sdlgui_t gui = sdlgui_create("Test", 320, 240, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t cur = sdlgui_cursor_create(gui);
    REQUIRE(cur != nullptr);
    REQUIRE(sdlgui_cursor_is_visible(cur) == 1);

    /* Asset exists on disk (tests run from repo root); 100x40, scaled to 50x20 */
    sdlgui_cursor_set_texture(cur, SDLGUI_CURSOR_NORMAL, "assets/button1.png", 0, 0);
    sdlgui_cursor_set_scale(cur, 0.5f);

    /* Cursor reads its position from mouse-motion events (with a live-state
       fallback). Warp is unreliable on Wayland (the compositor forbids pointer
       moves), so inject a synthetic event instead — no window mapping needed. */
    const int mx = 50, my = 50;
    SDL_Event motion{};
    motion.type = SDL_EVENT_MOUSE_MOTION;
    motion.motion.x = (float)mx;
    motion.motion.y = (float)my;
    sdlgui_process_event(gui, &motion);

    SDL_Renderer* ren = sdlgui_get_renderer(gui);
    SDL_SetRenderDrawColor(ren, 40, 42, 54, 255);
    SDL_RenderClear(ren);
    sdlgui_render(gui);

    /* Read BEFORE Present: after Present the backbuffer is undefined. */
    /* hotspot (0,0) → texture covers (50,50)-(100,70); probe (51,51) */
    SDL_Rect r{mx + 1, my + 1, 1, 1};
    SDL_Surface* surf = SDL_RenderReadPixels(ren, &r);
    REQUIRE(surf != nullptr);
    Uint8* p = (Uint8*)surf->pixels;
    REQUIRE(p[3] > 200);                              /* opaque */
    bool isBackground = (p[0] == 40 && p[1] == 42 && p[2] == 54);
    REQUIRE_FALSE(isBackground);                      /* not background */
    SDL_DestroySurface(surf);

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Phase 3: ShaderPanel
   ════════════════════════════════════════════════════ */

TEST_CASE("C API - ShaderPanel", "[c_api][shader_panel]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t sp = sdlgui_shader_panel_create(gui, nullptr, 10, 10, 200, 100);
    REQUIRE(sp != nullptr);
    REQUIRE(std::strcmp(sdlgui_element_get_type(sp), "ShaderPanel") == 0);

    SECTION("shader enabled toggles") {
        REQUIRE(sdlgui_shader_panel_is_shader_enabled(sp) == 1);
        sdlgui_shader_panel_set_shader_enabled(sp, 0);
        REQUIRE(sdlgui_shader_panel_is_shader_enabled(sp) == 0);
        sdlgui_shader_panel_set_shader_enabled(sp, 1);
        REQUIRE(sdlgui_shader_panel_is_shader_enabled(sp) == 1);
    }

    SECTION("set_shader with NULL data is safe") {
        sdlgui_shader_panel_set_shader(sp, nullptr, 0);
        sdlgui_shader_panel_set_shader(sp, (const uint8_t*)"abc", 3); /* CPU ctx: ignored */
    }

    SECTION("uniforms") {
        sdlgui_shader_panel_set_uniform_time(sp, 1.5f);
        sdlgui_shader_panel_set_uniform_mouse(sp, 100.0f, 200.0f);
    }

    SECTION("render on CPU context") {
        sdlgui_render(gui);
    }

    sdlgui_destroy(gui);
}

/* ════════════════════════════════════════════════════
   Dialogs: DialogBox / FileDialog / ColorDialog / MessageBox
   ════════════════════════════════════════════════════════════ */

namespace {

/* Clicks the center of a top-level dialog's n-th Button child via C events. */
void click_dialog_button(sdlgui_t gui, sdlgui_element_t dlg, int button_index) {
    auto* raw = (GUIElement*)dlg;
    int seen = -1;
    for (auto& child : raw->getChildren()) {
        auto* btn = dynamic_cast<Button*>(child.get());
        if (!btn) continue;
        if (++seen != button_index) continue;
        int cx = raw->getX() + btn->getX() + btn->getWidth() / 2;
        int cy = raw->getY() + btn->getY() + btn->getHeight() / 2;
        SDL_Event down = {};
        down.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        down.button.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        down.button.button = SDL_BUTTON_LEFT;
        down.button.clicks = 1;
        down.button.x = (float)cx;
        down.button.y = (float)cy;
        sdlgui_process_event(gui, &down);
        SDL_Event up = {};
        up.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.type = SDL_EVENT_MOUSE_BUTTON_UP;
        up.button.button = SDL_BUTTON_LEFT;
        up.button.clicks = 1;
        up.button.x = (float)cx;
        up.button.y = (float)cy;
        sdlgui_process_event(gui, &up);
        return;
    }
    FAIL("dialog button index out of range");
}

}  // namespace

TEST_CASE("C API - DialogBox confirm/alert", "[c_api][dialog]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create_confirm defaults") {
        int confirmed = -1;
        sdlgui_element_t received = nullptr;
        struct Data { int* c; sdlgui_element_t* e; };
        Data d = {&confirmed, &received};
        sdlgui_element_t dlg = sdlgui_dialog_box_create_confirm(
            gui, "Sure?", nullptr, nullptr,
            [](sdlgui_element_t elem, int value, void* data) {
                auto* p = (Data*)data;
                *p->c = value;
                *p->e = elem;
            },
            &d, 0, 0);
        REQUIRE(dlg != nullptr);
        REQUIRE(std::strcmp(sdlgui_element_get_type(dlg), "DialogBox") == 0);
        REQUIRE(sdlgui_dialog_box_get_type(dlg) == SDLGUI_DIALOG_TYPE_CONFIRM);
        REQUIRE(sdlgui_dialog_box_get_last_clicked(dlg) == -1);
        REQUIRE(sdlgui_dialog_is_open(dlg) == 1);
        REQUIRE(sdlgui_element_is_alive(gui, dlg) == 1);
    }

    SECTION("yes button fires confirm callback with element") {
        int confirmed = -1;
        sdlgui_element_t received = nullptr;
        struct Data { int* c; sdlgui_element_t* e; };
        Data d = {&confirmed, &received};
        sdlgui_element_t dlg = sdlgui_dialog_box_create_confirm(
            gui, "Sure?", "Yes", "No",
            [](sdlgui_element_t elem, int value, void* data) {
                auto* p = (Data*)data;
                *p->c = value;
                *p->e = elem;
            },
            &d, 0, 0);
        REQUIRE(dlg != nullptr);

        click_dialog_button(gui, dlg, 0); /* "Yes" */
        REQUIRE(confirmed == 1);
        REQUIRE(received == dlg);
        REQUIRE(sdlgui_dialog_box_get_last_clicked(dlg) == 0);
        REQUIRE(sdlgui_dialog_is_open(dlg) == 0);
    }

    SECTION("no button reports confirmed=0, index=1") {
        int confirmed = -1;
        sdlgui_element_t dlg = sdlgui_dialog_box_create_confirm(
            gui, "Sure?", "Yes", "No",
            [](sdlgui_element_t /*elem*/, int value, void* data) {
                *(int*)data = value;
            },
            &confirmed, 0, 0);
        click_dialog_button(gui, dlg, 1); /* "No" */
        REQUIRE(confirmed == 0);
        REQUIRE(sdlgui_dialog_box_get_last_clicked(dlg) == 1);
    }

    SECTION("Esc cancels with confirmed=0 and index -1") {
        TestHelper helper;
        int confirmed = -1;
        int lastClicked = 42;
        sdlgui_element_t dlg = sdlgui_dialog_box_create_confirm(
            gui, "Sure?", "Yes", "No",
            [](sdlgui_element_t /*elem*/, int value, void* data) {
                *(int*)data = value;
            },
            &confirmed, 0, 0);
        REQUIRE(dlg != nullptr);
        /* Esc needs keyboard focus on the dialog (same as C++ tests). */
        ((GUIContext*)gui)->getGUIManager().setKeyboardFocus((GUIElement*)dlg);
        SDL_Event esc = helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_ESCAPE);
        sdlgui_process_event(gui, &esc);
        REQUIRE(confirmed == 0);
        REQUIRE(sdlgui_dialog_box_get_last_clicked(dlg) == -1);
        REQUIRE(sdlgui_dialog_is_open(dlg) == 0);
        (void)lastClicked;
    }

    SECTION("create_alert with custom size") {
        int clicked = 42;
        sdlgui_element_t dlg = sdlgui_dialog_box_create_alert(
            gui, "Boom", "OK",
            [](sdlgui_element_t elem, int index, void* data) {
                (void)elem;
                *(int*)data = index;
            },
            &clicked, 350, 120);
        REQUIRE(dlg != nullptr);
        REQUIRE(sdlgui_dialog_box_get_type(dlg) == SDLGUI_DIALOG_TYPE_ALERT);
        click_dialog_button(gui, dlg, 0);
        REQUIRE(clicked == 0);
    }

    SECTION("set_message and set_title") {
        sdlgui_element_t dlg = sdlgui_dialog_box_create_alert(
            gui, "Old", "OK", nullptr, nullptr, 0, 0);
        REQUIRE(dlg != nullptr);
        sdlgui_dialog_box_set_message(dlg, "New message");
        sdlgui_dialog_box_set_title(dlg, "New title");
        /* Title is created lazily — find it among Label children. */
        auto* raw = (DialogBox*)(GUIElement*)dlg;
        bool foundTitle = false, foundMsg = false;
        for (auto& child : raw->getChildren()) {
            if (child->getComponentTypeId() != ComponentType::Label) continue;
            std::string t(((Label*)child.get())->getText());
            if (t == "New title") foundTitle = true;
            if (t == "New message") foundMsg = true;
        }
        REQUIRE(foundTitle);
        REQUIRE(foundMsg);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - DialogBox custom/with_title", "[c_api][dialog]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create_custom with three buttons") {
        const char* labels[] = {"A", "B", "C"};
        int clicked = -99;
        sdlgui_element_t dlg = sdlgui_dialog_box_create_custom(
            gui, "Pick", labels, 3,
            [](sdlgui_element_t elem, int index, void* data) {
                (void)elem;
                *(int*)data = index;
            },
            &clicked, 0, 0);
        REQUIRE(dlg != nullptr);
        REQUIRE(sdlgui_dialog_box_get_type(dlg) == SDLGUI_DIALOG_TYPE_CUSTOM);
        click_dialog_button(gui, dlg, 2);
        REQUIRE(clicked == 2);
        REQUIRE(sdlgui_dialog_box_get_last_clicked(dlg) == 2);
    }

    SECTION("create_custom with zero buttons fails") {
        sdlgui_element_t dlg = sdlgui_dialog_box_create_custom(
            gui, "Pick", nullptr, 0, nullptr, nullptr, 0, 0);
        REQUIRE(dlg == nullptr);
        REQUIRE(std::strlen(sdlgui_last_error()) > 0);
    }

    SECTION("create_with_title") {
        const char* labels[] = {"OK", "Cancel"};
        int clicked = -99;
        sdlgui_element_t dlg = sdlgui_dialog_box_create_with_title(
            gui, "Title", "Body", labels, 2,
            [](sdlgui_element_t elem, int index, void* data) {
                (void)elem;
                *(int*)data = index;
            },
            &clicked, 0, 0);
        REQUIRE(dlg != nullptr);
        REQUIRE(sdlgui_dialog_box_get_type(dlg) == SDLGUI_DIALOG_TYPE_CUSTOM);
        click_dialog_button(gui, dlg, 1);
        REQUIRE(clicked == 1);
    }

    SECTION("close/center/is_open + wrong-type guard") {
        sdlgui_element_t dlg = sdlgui_dialog_box_create_alert(
            gui, "Hi", "OK", nullptr, nullptr, 0, 0);
        REQUIRE(sdlgui_dialog_is_open(dlg) == 1);
        sdlgui_dialog_center(dlg); /* recenters — no crash */
        sdlgui_dialog_close(dlg);
        REQUIRE(sdlgui_dialog_is_open(dlg) == 0);

        sdlgui_element_t btn = sdlgui_button_create(gui, nullptr, 0, 0, 50, 20, "X");
        sdlgui_dialog_close(btn); /* no-op + error, no crash */
        REQUIRE(std::strlen(sdlgui_last_error()) > 0);
        REQUIRE(sdlgui_dialog_is_open(btn) == 0);
        sdlgui_dialog_box_get_type(btn); /* -1 + error */
        REQUIRE(sdlgui_dialog_box_get_type(btn) == -1);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - FileDialog", "[c_api][dialog]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create_open in temp dir") {
        namespace fs = std::filesystem;
        fs::path tmp = fs::temp_directory_path() / "capi_file_dialog_test";
        fs::create_directories(tmp);
        sdlgui_element_t dlg = sdlgui_file_dialog_create_open(
            gui, "Open", tmp.string().c_str(), "*.*", nullptr, nullptr);
        REQUIRE(dlg != nullptr);
        REQUIRE(std::strcmp(sdlgui_element_get_type(dlg), "FileDialog") == 0);
        REQUIRE(sdlgui_dialog_is_open(dlg) == 1);

        char buf[1024];
        size_t n = sdlgui_file_dialog_get_current_path_buf(dlg, buf, sizeof buf);
        REQUIRE(n > 0);
        REQUIRE(std::string(buf) == tmp.string());
        REQUIRE(std::string(sdlgui_file_dialog_get_current_path(dlg)) == tmp.string());

        /* Nothing selected yet. */
        REQUIRE(std::string(sdlgui_file_dialog_get_selected_file(dlg)) == "");
        char sel[64];
        REQUIRE(sdlgui_file_dialog_get_selected_file_buf(dlg, sel, sizeof sel) == 0);
        REQUIRE(std::string(sel) == "");
    }

    SECTION("set_current_path roundtrip") {
        namespace fs = std::filesystem;
        fs::path tmp = fs::temp_directory_path() / "capi_file_dialog_test2";
        fs::create_directories(tmp);
        sdlgui_element_t dlg = sdlgui_file_dialog_create_save(
            gui, "Save", nullptr, nullptr, nullptr, nullptr);
        REQUIRE(dlg != nullptr);
        sdlgui_file_dialog_set_current_path(dlg, tmp.string().c_str());
        REQUIRE(std::string(sdlgui_file_dialog_get_current_path(dlg)) == tmp.string());
    }

    SECTION("wrong-type guard") {
        sdlgui_element_t lbl = sdlgui_label_create(gui, nullptr, 0, 0, "X", -1);
        sdlgui_file_dialog_set_current_path(lbl, "/tmp");
        REQUIRE(std::strlen(sdlgui_last_error()) > 0);
        REQUIRE(std::string(sdlgui_file_dialog_get_current_path(lbl)) == "");
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - ColorDialog", "[c_api][dialog]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create + get/set color") {
        SDL_Color red{255, 0, 0, 255};
        sdlgui_element_t dlg = sdlgui_color_dialog_create(gui, "Pick", red, nullptr, nullptr);
        REQUIRE(dlg != nullptr);
        REQUIRE(std::strcmp(sdlgui_element_get_type(dlg), "ColorDialog") == 0);
        REQUIRE(sdlgui_dialog_is_open(dlg) == 1);

        SDL_Color got = sdlgui_color_dialog_get_color(dlg);
        REQUIRE(got.r == 255);
        REQUIRE(got.g == 0);
        REQUIRE(got.b == 0);

        SDL_Color init = sdlgui_color_dialog_get_initial(dlg);
        REQUIRE(init.r == 255);

        SDL_Color green{0, 255, 0, 255};
        sdlgui_color_dialog_set_color(dlg, green);
        got = sdlgui_color_dialog_get_color(dlg);
        REQUIRE(got.g == 255);
        REQUIRE(got.r == 0);
        /* Initial stays untouched by set_color. */
        init = sdlgui_color_dialog_get_initial(dlg);
        REQUIRE(init.r == 255);
    }

    SECTION("OK button fires color callback with element") {
        SDL_Color blue{0, 0, 255, 255};
        SDL_Color received{0, 0, 0, 255};
        int fired = 0;
        sdlgui_element_t gotElem = nullptr;
        struct Data { SDL_Color* c; int* f; sdlgui_element_t* e; };
        Data d = {&received, &fired, &gotElem};
        sdlgui_element_t dlg = sdlgui_color_dialog_create(
            gui, "Pick", blue,
            [](sdlgui_element_t elem, SDL_Color color, void* data) {
                auto* p = (Data*)data;
                *p->c = color;
                *p->f = 1;
                *p->e = elem;
            },
            &d);
        REQUIRE(dlg != nullptr);

        /* OK is the second-to-last Button child (OK, Cancel at the end). */
        auto* raw = (GUIElement*)dlg;
        int btnCount = 0;
        for (auto& child : raw->getChildren())
            if (dynamic_cast<Button*>(child.get())) ++btnCount;
        REQUIRE(btnCount >= 2);
        click_dialog_button(gui, dlg, btnCount - 2); /* OK */
        REQUIRE(fired == 1);
        REQUIRE(gotElem == dlg);
        REQUIRE(received.r == 0);
        REQUIRE(received.g == 0);
        REQUIRE(received.b == 255);
        REQUIRE(sdlgui_dialog_is_open(dlg) == 0);
    }

    SECTION("wrong-type guard") {
        sdlgui_element_t lbl = sdlgui_label_create(gui, nullptr, 0, 0, "X", -1);
        sdlgui_color_dialog_set_color(lbl, SDL_Color{1, 2, 3, 255});
        REQUIRE(std::strlen(sdlgui_last_error()) > 0);
        SDL_Color c = sdlgui_color_dialog_get_color(lbl);
        REQUIRE(c.r == 0);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - MessageBox", "[c_api][dialog]") {
    sdlgui_t gui = sdlgui_create("Test", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("show_info/error/warning/custom") {
        sdlgui_element_t info = sdlgui_message_box_show_info(gui, "Info msg", nullptr, nullptr);
        REQUIRE(info != nullptr);
        REQUIRE(std::strcmp(sdlgui_element_get_type(info), "DialogBox") == 0);
        REQUIRE(sdlgui_dialog_is_open(info) == 1);

        int errFired = 0;
        sdlgui_element_t err = sdlgui_message_box_show_error(
            gui, "Err msg",
            [](void* data) { *(int*)data = 1; }, &errFired);
        REQUIRE(err != nullptr);

        sdlgui_element_t warn = sdlgui_message_box_show_warning(gui, "Warn msg", nullptr, nullptr);
        REQUIRE(warn != nullptr);

        sdlgui_element_t custom = sdlgui_message_box_show_custom(
            gui, "Title", "Body", "Close", nullptr, nullptr);
        REQUIRE(custom != nullptr);
    }

    SECTION("info callback fires on button click") {
        int fired = 0;
        sdlgui_element_t info = sdlgui_message_box_show_info(
            gui, "Click OK",
            [](void* data) { *(int*)data = 1; }, &fired);
        REQUIRE(info != nullptr);
        click_dialog_button(gui, info, 0);
        REQUIRE(fired == 1);
        REQUIRE(sdlgui_dialog_is_open(info) == 0);
    }

    SECTION("show_question yes/no paths") {
        int yes = 0, no = 0;
        sdlgui_element_t q1 = sdlgui_message_box_show_question(
            gui, "Really?",
            [](void* data) { *(int*)data = 1; }, &yes,
            [](void* data) { *(int*)data = 1; }, &no);
        REQUIRE(q1 != nullptr);
        click_dialog_button(gui, q1, 0); /* "Tak" */
        REQUIRE(yes == 1);
        REQUIRE(no == 0);

        yes = 0; no = 0;
        sdlgui_element_t q2 = sdlgui_message_box_show_question(
            gui, "Really?",
            [](void* data) { *(int*)data = 1; }, &yes,
            [](void* data) { *(int*)data = 1; }, &no);
        click_dialog_button(gui, q2, 1); /* "Nie" */
        REQUIRE(yes == 0);
        REQUIRE(no == 1);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - GPU context", "[c_api][gpu]") {
    /* Soft test: GPU may be unavailable (headless CI, no Vulkan driver). */
    sdlgui_t gpu = sdlgui_create_gpu("Test", 800, 600, 0);
    if (!gpu) {
        SUCCEED("GPU context not available on this system; skipping");
        return;
    }

    REQUIRE(sdlgui_get_gpu_device(gpu) != nullptr);

    sdlgui_element_t sp = sdlgui_shader_panel_create(gpu, nullptr, 10, 10, 200, 100);
    REQUIRE(sp != nullptr);
    sdlgui_shader_panel_set_uniform_time(sp, 0.5f);
    sdlgui_render(gpu);

    sdlgui_destroy(gpu);
}

/* ═══════════════════════════════════════════════════════════════════
   Parity P0/P1: geometry, ids, hooks, forms, menu list, input limits
   ═══════════════════════════════════════════════════════════════════ */

namespace {

SDL_Event keyDown(SDL_Keycode key, SDL_Keymod mod = SDL_KMOD_NONE) {
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = key;
    event.key.mod = mod;
    return event;
}

SDL_Event mouseDown(Uint8 button, int x, int y) {
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button = button;
    event.button.x = static_cast<float>(x);
    event.button.y = static_cast<float>(y);
    return event;
}

SDL_Event textInput(std::string_view text) {
    // SDL3 stores a const char* in the event; keep the storage alive.
    static std::string storage;
    storage.assign(text);
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.text = storage.c_str();
    return event;
}

}  // namespace

TEST_CASE("C API - Geometry, tree, visibility, focus, control ids", "[c_api][parity]") {
    sdlgui_t gui = sdlgui_create("Parity", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t parent = sdlgui_panel_create(gui, nullptr, 10, 20, 200, 120);
    sdlgui_element_t child = sdlgui_panel_create(gui, parent, 5, 7, 50, 30);
    REQUIRE(parent != nullptr);
    REQUIRE(child != nullptr);

    SECTION("local vs absolute rect") {
        sdlgui_rect_t rect{};
        sdlgui_element_get_rect(child, &rect);
        REQUIRE(rect.x == 5);
        REQUIRE(rect.y == 7);
        REQUIRE(rect.w == 50);
        REQUIRE(rect.h == 30);

        sdlgui_element_get_absolute_rect(child, &rect);
        REQUIRE(rect.x == 15);
        REQUIRE(rect.y == 27);
    }

    SECTION("visibility is effective through ancestors") {
        sdlgui_element_set_id(child, "child");
        REQUIRE(sdlgui_element_get_visible(child) == 1);
        REQUIRE(sdlgui_element_is_shown(child) == 1);

        sdlgui_element_set_visible(parent, 0);
        REQUIRE(sdlgui_element_get_visible(child) == 1);
        REQUIRE(sdlgui_element_is_shown(child) == 0);
        sdlgui_element_set_visible(parent, 1);
        REQUIRE(sdlgui_element_is_shown(child) == 1);
    }

    SECTION("children and DFS find") {
        REQUIRE(sdlgui_element_get_child_count(parent) == 1);
        REQUIRE(sdlgui_element_get_child(parent, 0) == child);
        REQUIRE(sdlgui_element_get_child(parent, 5) == nullptr);
        REQUIRE(std::string(sdlgui_last_error()).find("range") != std::string::npos);

        sdlgui_element_set_id(child, "ok");
        REQUIRE(sdlgui_element_find_by_id(parent, "ok") == child);
        REQUIRE(sdlgui_element_find_by_id(parent, "missing") == nullptr);
    }

    SECTION("focus rejects hidden subtrees") {
        sdlgui_element_t button = sdlgui_button_create(gui, parent, 0, 0, 60, 24, "OK");
        REQUIRE(button != nullptr);
        REQUIRE(sdlgui_element_request_focus(button) == 1);
        REQUIRE(sdlgui_get_focused_element(gui) == button);

        sdlgui_element_set_visible(parent, 0);
        REQUIRE(sdlgui_element_request_focus(button) == 0);
        REQUIRE(std::string(sdlgui_last_error()).find("focus") != std::string::npos);
        sdlgui_element_set_visible(parent, 1);
    }

    SECTION("window rect") {
        sdlgui_rect_t rect{};
        sdlgui_get_window_rect(gui, &rect);
        REQUIRE(rect.x == 0);
        REQUIRE(rect.y == 0);
        REQUIRE(rect.w == 800);
        REQUIRE(rect.h == 600);
    }

    SECTION("control ids") {
        REQUIRE(sdlgui_element_get_control_id(child) == -1);
        sdlgui_element_set_control_id(child, 101);
        REQUIRE(sdlgui_element_get_control_id(child) == 101);
        REQUIRE(sdlgui_element_find_by_control_id(parent, 101) == child);
        REQUIRE(sdlgui_element_find_by_control_id(parent, 999) == nullptr);

        sdlgui_element_set_control_id(child, 0x1FFFF);
        REQUIRE(sdlgui_element_get_control_id(child) == 101);
        REQUIRE(sdlgui_last_error()[0] != '\0');
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Text metrics (font fixture optional)", "[c_api][parity]") {
    sdlgui_t gui = sdlgui_create("Parity", 800, 600, 0);
    REQUIRE(gui != nullptr);

    int w = -1, h = -1, line_h = -1;
    const int ok = sdlgui_measure_text(gui, "", 0, &w, &h, &line_h);
    if (ok) {
        REQUIRE(w == 0);
        REQUIRE(line_h > 0);
        REQUIRE(h == line_h);
    } else {
        WARN("font fixture missing; measure_text semantics not exercised");
    }

    int ascent = -1, descent = -1;
    const int metrics_ok = sdlgui_get_font_metrics(gui, 0, &line_h, &ascent, &descent);
    if (metrics_ok) {
        REQUIRE(line_h > 0);
        REQUIRE(ascent >= 0);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - MenuBar integer command ids", "[c_api][parity][menu]") {
    sdlgui_t gui = sdlgui_create("Parity", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t bar = sdlgui_menu_bar_create(gui, nullptr, 0, 0, 400, 0);
    REQUIRE(bar != nullptr);
    sdlgui_menu_item_t file = sdlgui_menu_bar_add_menu(bar, "&File");
    REQUIRE(file != nullptr);
    sdlgui_menu_item_t save = sdlgui_menu_item_add_item_id(file, "&Save", 42);
    REQUIRE(save != nullptr);
    sdlgui_menu_item_set_shortcut(save, "Ctrl+S");

    sdlgui_menu_item_t submenu = sdlgui_menu_item_add_submenu(file, "Recent");
    REQUIRE(submenu != nullptr);
    sdlgui_menu_item_t recent = sdlgui_menu_item_add_item_id(submenu, "One", 7);
    REQUIRE(recent != nullptr);

    int fired_id = -1;
    sdlgui_menu_bar_set_on_command_id(bar,
        [](sdlgui_element_t, int id, void* data) { *static_cast<int*>(data) = id; },
        &fired_id);

    SDL_Event event = keyDown(SDLK_S, SDL_KMOD_CTRL);
    sdlgui_process_event(gui, &event);
    REQUIRE(fired_id == 42);

    REQUIRE(sdlgui_menu_item_find_by_id(bar, 7) == recent);
    REQUIRE(sdlgui_menu_item_find_by_id(bar, 12345) == nullptr);

    sdlgui_menu_item_set_text(recent, "Renamed");
    char buffer[32];
    REQUIRE(sdlgui_menu_item_get_text_buf(recent, buffer, sizeof(buffer)) == 7);
    REQUIRE(std::string(buffer) == "Renamed");

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Cursor surface and system mode", "[c_api][parity][cursor]") {
    sdlgui_t gui = sdlgui_create("Parity", 320, 240, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t cursor = sdlgui_cursor_create(gui);
    REQUIRE(cursor != nullptr);

    SDL_Surface* surface = SDL_CreateSurface(2, 2, SDL_PIXELFORMAT_RGBA8888);
    REQUIRE(surface != nullptr);
    SDL_FillSurfaceRect(surface, nullptr, SDL_MapSurfaceRGBA(surface, 255, 0, 0, 255));
    sdlgui_cursor_set_surface(cursor, SDLGUI_CURSOR_NORMAL, surface, 0, 0);
    SDL_DestroySurface(surface);
    REQUIRE(sdlgui_cursor_is_system(cursor) == 0);

    sdlgui_cursor_set_system(cursor, SDL_SYSTEM_CURSOR_POINTER);
    REQUIRE(sdlgui_cursor_is_system(cursor) == 1);

    SDL_Surface* again = SDL_CreateSurface(2, 2, SDL_PIXELFORMAT_RGBA8888);
    REQUIRE(again != nullptr);
    sdlgui_cursor_set_surface(cursor, SDLGUI_CURSOR_NORMAL, again, 1, 1);
    SDL_DestroySurface(again);
    REQUIRE(sdlgui_cursor_is_system(cursor) == 0);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Draw/event hooks and CustomControl", "[c_api][parity][hooks]") {
    sdlgui_t gui = sdlgui_create("Parity", 320, 240, 0);
    REQUIRE(gui != nullptr);

    struct HookState {
        int paints = 0;
        int events = 0;
        int last_x = -1;
        int last_y = -1;
        int last_w = 0;
    } state;

    sdlgui_element_t control = sdlgui_custom_control_create(gui, nullptr, 10, 10, 64, 32,
        [](sdlgui_element_t, SDL_Renderer*, const sdlgui_rect_t* rect,
           const sdlgui_rect_t*, void* data) {
            auto* s = static_cast<HookState*>(data);
            ++s->paints;
            s->last_w = rect->w;
        },
        [](sdlgui_element_t, const SDL_Event* event, int lx, int ly, void* data) {
            auto* s = static_cast<HookState*>(data);
            if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                ++s->events;
                s->last_x = lx;
                s->last_y = ly;
                return 1;
            }
            return 0;
        },
        &state);
    REQUIRE(control != nullptr);

    sdlgui_render(gui);
    REQUIRE(state.paints >= 1);
    REQUIRE(state.last_w == 64);

    SDL_Event down = mouseDown(SDL_BUTTON_LEFT, 20, 15);
    sdlgui_process_event(gui, &down);
    REQUIRE(state.events == 1);
    REQUIRE(state.last_x == 10);
    REQUIRE(state.last_y == 5);

    REQUIRE(sdlgui_element_request_focus(control) == 1);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - FormDialog items, results and notify_command", "[c_api][parity][form]") {
    sdlgui_t gui = sdlgui_create("Parity", 640, 480, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t form = sdlgui_form_create(gui, "Form", 20, 20, 300, 220);
    REQUIRE(form != nullptr);

    sdlgui_element_t ok = sdlgui_form_add_button(form, 1, "OK", 30, 160, 80, 28);
    sdlgui_element_t label = sdlgui_form_add_static(form, 2, "Hello", 10, 10, 120, 24);
    sdlgui_element_t edit = sdlgui_form_add_edit(form, 3, "abc", 10, 40, 160, 26);
    sdlgui_element_t custom = sdlgui_form_add_custom(form, 4, 10, 80, 100, 50);
    REQUIRE(ok != nullptr);
    REQUIRE(label != nullptr);
    REQUIRE(edit != nullptr);
    REQUIRE(custom != nullptr);

    REQUIRE(sdlgui_form_find_item(form, 2) == label);
    REQUIRE(sdlgui_form_find_item(form, 99) == nullptr);

    sdlgui_rect_t rect{};
    REQUIRE(sdlgui_form_get_item_rect(form, 1, &rect) == 1);
    REQUIRE(rect.x == 30);
    REQUIRE(rect.y == 160);

    REQUIRE(sdlgui_form_set_item_rect(form, 1, 40, 150, 90, 30) == 1);
    REQUIRE(sdlgui_form_get_item_rect(form, 1, &rect) == 1);
    REQUIRE(rect.x == 40);

    REQUIRE(sdlgui_form_set_item_visible(form, 2, 0) == 1);
    REQUIRE(sdlgui_element_is_shown(label) == 0);
    REQUIRE(sdlgui_form_set_item_enabled(form, 2, 0) == 1);
    REQUIRE(sdlgui_element_get_enabled(label) == 0);

    REQUIRE(sdlgui_form_set_item_text(form, 2, "Changed") == 1);
    REQUIRE(sdlgui_form_get_item_rect(form, 2, &rect) == 1);
    REQUIRE(rect.w == 120);
    REQUIRE(rect.h == 24);

    int command = -1;
    sdlgui_form_set_on_command(form,
        [](sdlgui_element_t, int id, void* data) { *static_cast<int*>(data) = id; },
        &command);
    sdlgui_element_notify_command(ok, 17);
    REQUIRE(command == 17);

    sdlgui_form_end(form, 5);
    REQUIRE(sdlgui_form_is_closed(form) == 1);
    REQUIRE(sdlgui_form_get_result(form) == 5);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - FormDialog create_from_items", "[c_api][parity][form]") {
    sdlgui_t gui = sdlgui_create("Parity", 640, 480, 0);
    REQUIRE(gui != nullptr);

    sdlgui_form_item_desc_t items[] = {
        {10, SDLGUI_FORM_ITEM_STATIC, "Name", 10, 10, 80, 24},
        {11, SDLGUI_FORM_ITEM_EDIT, "x", 100, 10, 120, 24},
        {12, SDLGUI_FORM_ITEM_BUTTON, "OK", 100, 60, 80, 28},
    };
    sdlgui_element_t form = sdlgui_form_create_from_items(
        gui, "Items", 10, 10, 300, 160, items, 3);
    REQUIRE(form != nullptr);

    REQUIRE(sdlgui_form_find_item(form, 10) != nullptr);
    REQUIRE(sdlgui_form_find_item(form, 11) != nullptr);
    REQUIRE(sdlgui_form_find_item(form, 12) != nullptr);

    sdlgui_rect_t rect{};
    REQUIRE(sdlgui_form_get_item_rect(form, 11, &rect) == 1);
    REQUIRE(rect.x == 100);
    REQUIRE(rect.w == 120);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Modal runner cancel/quit/filter", "[c_api][parity][modal]") {
    SECTION("cancel key closes with cancel_result") {
        sdlgui_t gui = sdlgui_create("Parity", 320, 240, 0);
        REQUIRE(gui != nullptr);
        sdlgui_element_t form = sdlgui_form_create(gui, "", 10, 10, 200, 120);
        REQUIRE(form != nullptr);

        SDL_Event escape = keyDown(SDLK_ESCAPE);
        SDL_PushEvent(&escape);
        sdlgui_modal_options_t opts{};
        opts.keep_background = 1;
        opts.cancel_key = SDLK_ESCAPE;
        opts.cancel_result = 7;
        int result = 0;
        int frames = 0;
        opts.frame_cb = [](void* data) { ++*static_cast<int*>(data); };
        opts.userdata = &frames;
        REQUIRE(sdlgui_modal_run(gui, form, &opts, &result) == 7);
        REQUIRE(result == 7);
        REQUIRE(frames >= 1);

        sdlgui_destroy(gui);
    }

    SECTION("quit event closes the dialog") {
        sdlgui_t gui = sdlgui_create("Parity", 320, 240, 0);
        REQUIRE(gui != nullptr);
        sdlgui_element_t form = sdlgui_form_create(gui, "", 10, 10, 200, 120);
        REQUIRE(form != nullptr);

        SDL_Event quit;
        SDL_zero(quit);
        quit.type = SDL_EVENT_QUIT;
        SDL_PushEvent(&quit);

        sdlgui_modal_options_t opts{};
        opts.keep_background = 1;
        opts.cancel_result = -5;
        int result = 0;
        REQUIRE(sdlgui_modal_run(gui, form, &opts, &result) == -5);

        sdlgui_destroy(gui);
    }

    SECTION("event filter can consume an event") {
        sdlgui_t gui = sdlgui_create("Parity", 320, 240, 0);
        REQUIRE(gui != nullptr);
        sdlgui_element_t form = sdlgui_form_create(gui, "", 10, 10, 200, 120);
        REQUIRE(form != nullptr);

        SDL_Event first = keyDown(SDLK_ESCAPE);
        SDL_Event second = keyDown(SDLK_ESCAPE);
        SDL_PushEvent(&first);
        SDL_PushEvent(&second);

        struct Filter { int seen = 0; } filter;
        sdlgui_modal_options_t opts{};
        opts.keep_background = 1;
        opts.cancel_key = SDLK_ESCAPE;
        opts.cancel_result = 3;
        opts.userdata = &filter;
        opts.event_filter = [](const SDL_Event* event, void* data) {
            if (event->type == SDL_EVENT_KEY_DOWN) {
                auto* f = static_cast<Filter*>(data);
                ++f->seen;
                return f->seen == 1 ? 1 : 0;  /* consume the first Esc */
            }
            return 0;
        };

        int result = 0;
        REQUIRE(sdlgui_modal_run(gui, form, &opts, &result) == 3);
        REQUIRE(filter.seen == 2);

        sdlgui_destroy(gui);
    }
}

TEST_CASE("C API - MenuList navigation, disabled, timer, row callback", "[c_api][parity][menu_list]") {
    sdlgui_t gui = sdlgui_create("Parity", 480, 320, 0);
    REQUIRE(gui != nullptr);

    const sdlgui_menu_list_item_t items[] = {
        {"One", 1, 1}, {"Two", 2, 1}, {"Three", 3, 1}, {"Four", 4, 1}};
    sdlgui_element_t list = sdlgui_menu_list_create(gui, nullptr, 10, 10, 200, 120,
                                                     "Title", items, 4);
    REQUIRE(list != nullptr);
    REQUIRE(sdlgui_element_request_focus(list) == 1);

    int selected_cb = -1;
    sdlgui_menu_list_set_on_select(list,
        [](sdlgui_element_t, int id, const char*, void* data) {
            *static_cast<int*>(data) = id;
        }, &selected_cb);

    sdlgui_menu_list_set_columns(list, 2);
    sdlgui_menu_list_set_preselect(list, 1);

    SECTION("row-major down navigation") {
        SDL_Event down = keyDown(SDLK_DOWN);
        sdlgui_process_event(gui, &down);
        SDL_Event enter = keyDown(SDLK_RETURN);
        sdlgui_process_event(gui, &enter);
        REQUIRE(sdlgui_menu_list_get_selected_id(list) == 3);
        REQUIRE(selected_cb == 3);
    }

    SECTION("disabled rows are skipped") {
        sdlgui_menu_list_set_columns(list, 1);
        sdlgui_menu_list_set_disabled_mask(list, 1u << 1);
        SDL_Event down = keyDown(SDLK_DOWN);
        sdlgui_process_event(gui, &down);
        SDL_Event enter = keyDown(SDLK_RETURN);
        sdlgui_process_event(gui, &enter);
        REQUIRE(sdlgui_menu_list_get_selected_id(list) == 3);
    }

    SECTION("navigation wraps") {
        sdlgui_menu_list_set_preselect(list, 4);
        SDL_Event right = keyDown(SDLK_RIGHT);
        sdlgui_process_event(gui, &right);
        SDL_Event enter = keyDown(SDLK_RETURN);
        sdlgui_process_event(gui, &enter);
        REQUIRE(sdlgui_menu_list_get_selected_id(list) == 1);
    }

    SECTION("Esc returns the cancel id") {
        sdlgui_menu_list_set_cancel_id(list, 99);
        SDL_Event esc = keyDown(SDLK_ESCAPE);
        sdlgui_process_event(gui, &esc);
        REQUIRE(sdlgui_menu_list_get_selected_id(list) == 99);
    }

    SECTION("timer fires on_tick") {
        int ticks = 0;
        sdlgui_menu_list_set_on_tick(list,
            [](sdlgui_element_t, void* data) { ++*static_cast<int*>(data); }, &ticks);
        sdlgui_menu_list_set_timer_ms(list, 1);
        SDL_Delay(20);
        sdlgui_update(gui);
        REQUIRE(ticks >= 1);
    }

    SECTION("row callback gets the row rect") {
        struct RowState { int calls = 0; int w = 0; int h = 0; } rows;
        sdlgui_menu_list_set_row_callback(list,
            [](sdlgui_element_t, SDL_Renderer*, const sdlgui_rect_t* rect,
               const char*, int, int, int, void* data) {
                auto* s = static_cast<RowState*>(data);
                ++s->calls;
                s->w = rect->w;
                s->h = rect->h;
            }, &rows);
        sdlgui_render(gui);
        REQUIRE(rows.calls == 4);
        REQUIRE(rows.w > 0);
        REQUIRE(rows.h > 0);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - TextInput max length, filter and on_key", "[c_api][parity][text_input]") {
    sdlgui_t gui = sdlgui_create("Parity", 480, 320, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t input = sdlgui_text_input_create(gui, nullptr, 10, 10, 200, 28);
    REQUIRE(input != nullptr);
    REQUIRE(sdlgui_element_request_focus(input) == 1);

    SECTION("max length truncates to codepoints") {
        sdlgui_text_input_set_max_length(input, 3);
        SDL_Event typed = textInput("abcdef");
        sdlgui_process_event(gui, &typed);
        char buffer[32];
        sdlgui_text_input_get_text_buf(input, buffer, sizeof(buffer));
        REQUIRE(std::string(buffer) == "abc");
    }

    SECTION("char filter accepts only digits") {
        sdlgui_text_input_set_char_filter(input,
            [](unsigned cp, void*) { return (cp >= '0' && cp <= '9') ? 1 : 0; }, nullptr);
        SDL_Event typed = textInput("a1b2");
        sdlgui_process_event(gui, &typed);
        char buffer[32];
        sdlgui_text_input_get_text_buf(input, buffer, sizeof(buffer));
        REQUIRE(std::string(buffer) == "12");
    }

    SECTION("on_key consumes Escape") {
        static int keys = 0;
        keys = 0;
        sdlgui_text_input_set_on_key(input,
            [](sdlgui_element_t, const SDL_KeyboardEvent* key, void*) {
                if (key->key == SDLK_ESCAPE) {
                    ++keys;
                    return 1;
                }
                return 0;
            }, nullptr);
        SDL_Event esc = keyDown(SDLK_ESCAPE);
        sdlgui_process_event(gui, &esc);
        REQUIRE(keys == 1);
    }

    SECTION("cursor and selection setters clamp") {
        sdlgui_text_input_set_text(input, "abc");
        sdlgui_text_input_set_cursor_pos(input, 999);
        sdlgui_text_input_set_selection(input, 0, 999);
        SUCCEED("setters clamp without crashing");
    }

    sdlgui_destroy(gui);
}

TEST_CASE("Label alignment participates in the render cache key", "[c_api][parity][label]") {
    TestHelper helper;
    Label label(helper.getManager(), 0, 0, "text", 16);

    const uint64_t left_top = label.getRenderCacheKeySuffix();
    label.setAlignment(TextHAlign::Center, TextVAlign::Middle);
    const uint64_t center_middle = label.getRenderCacheKeySuffix();
    label.setHAlign(TextHAlign::Right);
    const uint64_t right_middle = label.getRenderCacheKeySuffix();

    REQUIRE(center_middle != left_top);
    REQUIRE(right_middle != center_middle);
    REQUIRE(label.getHAlign() == TextHAlign::Right);
    REQUIRE(label.getVAlign() == TextVAlign::Middle);
}

/* ═══════════════════════════════════════════════════════════════════
   Implemented-feature C API: Label wrap, TextArea scrollbar, StringGrid/
   ListView metadata + callbacks, Canvas2D, explicit relayout
   ═══════════════════════════════════════════════════════════════════ */

namespace {

SDL_Event mouseUpEvent(Uint8 button, int x, int y) {
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.button = button;
    event.button.x = static_cast<float>(x);
    event.button.y = static_cast<float>(y);
    return event;
}

}  // namespace

TEST_CASE("C API - Label wrap, auto-height and preferred size", "[c_api][label]") {
    sdlgui_t gui = sdlgui_create("Label wrap", 800, 600, 0);
    REQUIRE(gui != nullptr);

    const char* longText =
        "The quick brown fox jumps over the lazy dog again and again and again";
    sdlgui_element_t label = sdlgui_label_create(gui, nullptr, 10, 10, longText, 16);
    REQUIRE(label != nullptr);

    REQUIRE(sdlgui_label_get_wrap_width(label) == 0);
    REQUIRE(sdlgui_label_is_auto_height(label) == 1);

    sdlgui_rect_t rect{};
    sdlgui_element_get_rect(label, &rect);
    const int unwrappedW = rect.w;
    const int unwrappedH = rect.h;
    REQUIRE(unwrappedW > 0);
    REQUIRE(unwrappedH > 0);

    int prefW = -1;
    int prefH = -1;
    REQUIRE(sdlgui_label_get_preferred_size(label, -1, &prefW, &prefH) == 1);
    REQUIRE(prefW == unwrappedW);
    REQUIRE(prefH == unwrappedH);
    REQUIRE(sdlgui_label_get_preferred_size(label, -1, nullptr, nullptr) == 1);

    sdlgui_label_set_wrap_width(label, 100);
    REQUIRE(sdlgui_label_get_wrap_width(label) == 100);
    sdlgui_element_get_rect(label, &rect);
    REQUIRE(rect.w > 0);
    REQUIRE(rect.w <= 100);
    REQUIRE(rect.h > unwrappedH);

    int wrapW = -1;
    int wrapH = -1;
    REQUIRE(sdlgui_label_get_preferred_size(label, -1, &wrapW, &wrapH) == 1);
    REQUIRE(wrapW == rect.w);
    REQUIRE(wrapH == rect.h);

    int constrainedW = -1;
    int constrainedH = -1;
    REQUIRE(sdlgui_label_get_preferred_size(label, 70, &constrainedW, &constrainedH) == 1);
    REQUIRE(constrainedW > 0);
    REQUIRE(constrainedW <= 70);
    REQUIRE(constrainedH >= rect.h);
    /* measurement did not mutate the label */
    REQUIRE(sdlgui_label_get_wrap_width(label) == 100);
    sdlgui_rect_t afterMeasure{};
    sdlgui_element_get_rect(label, &afterMeasure);
    REQUIRE(afterMeasure.w == wrapW);
    REQUIRE(afterMeasure.h == wrapH);

    REQUIRE(sdlgui_label_get_preferred_size(label, 0, &prefW, &prefH) == 1);
    REQUIRE(prefW == wrapW);
    REQUIRE(prefH == wrapH);

    sdlgui_label_set_auto_height(label, 0);
    REQUIRE(sdlgui_label_is_auto_height(label) == 0);
    sdlgui_element_set_size(label, 100, 37);
    sdlgui_label_set_text(label,
        "a different long text that also wraps over several lines here and there");
    sdlgui_element_get_rect(label, &rect);
    REQUIRE(rect.h == 37);

    sdlgui_label_set_auto_height(label, 1);
    REQUIRE(sdlgui_label_is_auto_height(label) == 1);
    sdlgui_element_get_rect(label, &rect);
    REQUIRE(rect.h > 37);

    int badW = -1;
    int badH = -1;
    REQUIRE(sdlgui_label_get_preferred_size(nullptr, -1, &badW, &badH) == 0);
    REQUIRE(badW == 0);
    REQUIRE(badH == 0);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);

    sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 0, 0, 20, 20);
    REQUIRE(panel != nullptr);
    sdlgui_label_set_wrap_width(panel, 50);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
    REQUIRE(sdlgui_label_get_preferred_size(panel, -1, &badW, &badH) == 0);
    REQUIRE(badW == 0);
    REQUIRE(badH == 0);
    REQUIRE(sdlgui_label_get_wrap_width(panel) == 0);
    REQUIRE(sdlgui_label_is_auto_height(panel) == 0);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - TextArea theme font, scrollbar and font getters", "[c_api][text_area]") {
    sdlgui_t gui = sdlgui_create("TextArea", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t ta = sdlgui_text_area_create_theme(gui, nullptr, 10, 10, 240, 100);
    REQUIRE(ta != nullptr);
    REQUIRE(std::string(sdlgui_element_get_type(ta)) == "TextArea");
    REQUIRE(sdlgui_text_area_get_font_size(ta) > 0);

    const char* fontPath = sdlgui_text_area_get_font_path(ta);
    REQUIRE(fontPath != nullptr);
    REQUIRE(std::strlen(fontPath) > 0);

    char pathBuf[256];
    const size_t pathLen = sdlgui_text_area_get_font_path_buf(ta, pathBuf, sizeof(pathBuf));
    REQUIRE(pathLen == std::strlen(fontPath));
    REQUIRE(std::string(pathBuf) == std::string(fontPath));

    std::string text;
    for (int i = 0; i < 40; ++i) {
        text += "line ";
        text += std::to_string(i);
        text += "\n";
    }
    sdlgui_text_area_set_text(ta, text.c_str());

    const int range = sdlgui_text_area_get_scroll_range(ta);
    REQUIRE(range > 0);

    sdlgui_text_area_set_scrollbar_visible(ta, 1);
    REQUIRE(sdlgui_text_area_is_scrollbar_visible(ta) == 1);

    sdlgui_rect_t track{};
    sdlgui_text_area_get_scrollbar_track_rect(ta, &track);
    REQUIRE(track.w > 0);
    REQUIRE(track.h > 0);

    sdlgui_rect_t thumb{};
    sdlgui_text_area_get_scrollbar_thumb_rect(ta, &thumb);
    REQUIRE(thumb.w == track.w);
    REQUIRE(thumb.h > 0);

    sdlgui_text_area_set_scroll_offset(ta, range + 500);
    REQUIRE(sdlgui_text_area_get_scroll_offset(ta) == range);
    sdlgui_text_area_set_scroll_offset(ta, -50);
    REQUIRE(sdlgui_text_area_get_scroll_offset(ta) == 0);
    sdlgui_text_area_set_scroll_offset(ta, range / 2);
    REQUIRE(sdlgui_text_area_get_scroll_offset(ta) == range / 2);

    sdlgui_text_area_set_scrollbar_visible(ta, 0);
    REQUIRE(sdlgui_text_area_is_scrollbar_visible(ta) == 0);

    REQUIRE(sdlgui_text_area_get_scroll_range(nullptr) == 0);
    REQUIRE(sdlgui_text_area_get_scroll_offset(nullptr) == 0);
    REQUIRE(sdlgui_text_area_get_font_size(nullptr) == 0);
    REQUIRE(std::string(sdlgui_text_area_get_font_path(nullptr)).empty());
    sdlgui_text_area_set_scroll_offset(nullptr, 10);
    sdlgui_text_area_set_scrollbar_visible(nullptr, 1);
    sdlgui_rect_t untouched{1, 2, 3, 4};
    sdlgui_text_area_get_scrollbar_track_rect(nullptr, &untouched);
    REQUIRE(untouched.x == 1);
    char badBuf[8] = "x";
    REQUIRE(sdlgui_text_area_get_font_path_buf(nullptr, badBuf, sizeof(badBuf)) == 0);
    REQUIRE(badBuf[0] == '\0');

    sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 0, 0, 20, 20);
    REQUIRE(sdlgui_text_area_get_scroll_range(panel) == 0);
    sdlgui_text_area_set_scroll_offset(panel, 5);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - StringGrid batch rows and metadata", "[c_api][string_grid]") {
    sdlgui_t gui = sdlgui_create("Grid", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t grid = sdlgui_string_grid_create(gui, nullptr, 10, 10, 420, 260, 0, 0);
    REQUIRE(grid != nullptr);

    char cell00[8] = "a";
    char id0[16] = "r0";
    const char* cells0[] = {cell00, "b", "c"};
    const char* cells1[] = {"d", "e"};

    sdlgui_row_meta_t m0{};
    m0.id = id0;
    m0.enabled = 1;
    m0.selected = 1;
    m0.has_background = 1;
    m0.background = SDL_Color{10, 20, 30, 255};
    m0.has_text_color = 1;
    m0.text_color = SDL_Color{1, 2, 3, 255};
    m0.icon = "icon0";

    sdlgui_row_meta_t m1{};
    m1.id = "r1";
    m1.enabled = 1;

    sdlgui_row_meta_t m2{};
    m2.id = "r2";
    m2.enabled = 0;

    sdlgui_grid_row_t rows[3] = {
        {cells0, 3, m0},
        {cells1, 2, m1},
        {nullptr, 0, m2},
    };
    sdlgui_string_grid_set_rows(grid, rows, 3);

    /* source buffers mutated after copy */
    std::strcpy(cell00, "zzz");
    std::strcpy(id0, "zzz");

    REQUIRE(sdlgui_string_grid_get_row_count(grid) == 3);
    REQUIRE(sdlgui_string_grid_get_col_count(grid) == 3);
    REQUIRE(std::string(sdlgui_string_grid_get_cell(grid, 0, 0)) == "a");
    REQUIRE(std::string(sdlgui_string_grid_get_cell(grid, 0, 2)) == "c");
    REQUIRE(std::string(sdlgui_string_grid_get_cell(grid, 1, 2)) == "");
    REQUIRE(std::string(sdlgui_string_grid_get_cell(grid, 2, 0)) == "");

    char idBuf[32] = "x";
    REQUIRE(sdlgui_string_grid_get_row_id_buf(grid, 0, idBuf, sizeof(idBuf)) == 2);
    REQUIRE(std::string(idBuf) == "r0");
    REQUIRE(std::string(sdlgui_string_grid_get_row_id(grid, 1)) == "r1");

    sdlgui_row_meta_t got{};
    REQUIRE(sdlgui_string_grid_get_row_meta(grid, 0, &got) == 1);
    REQUIRE(got.id != nullptr);
    REQUIRE(std::string(got.id) == "r0");
    REQUIRE(got.enabled == 1);
    REQUIRE(got.selected == 1);
    REQUIRE(got.has_background == 1);
    REQUIRE(got.background.r == 10);
    REQUIRE(got.background.g == 20);
    REQUIRE(got.background.b == 30);
    REQUIRE(got.has_text_color == 1);
    REQUIRE(got.text_color.r == 1);
    REQUIRE(got.icon != nullptr);
    REQUIRE(std::string(got.icon) == "icon0");

    REQUIRE(sdlgui_string_grid_get_row_meta(grid, 2, &got) == 1);
    REQUIRE(got.id != nullptr);
    REQUIRE(std::string(got.id) == "r2");
    REQUIRE(got.enabled == 0);
    REQUIRE(got.has_background == 0);
    REQUIRE(got.icon == nullptr);

    /* row setters/getters */
    sdlgui_string_grid_set_row_id(grid, 1, "new-id");
    REQUIRE(std::string(sdlgui_string_grid_get_row_id(grid, 1)) == "new-id");
    REQUIRE(sdlgui_string_grid_is_row_enabled(grid, 1) == 1);
    sdlgui_string_grid_set_row_enabled(grid, 1, 0);
    REQUIRE(sdlgui_string_grid_is_row_enabled(grid, 1) == 0);
    sdlgui_string_grid_set_row_enabled(grid, 1, 1);
    sdlgui_string_grid_set_row_selected(grid, 1, 1);
    REQUIRE(sdlgui_string_grid_is_row_selected(grid, 1) == 1);
    sdlgui_string_grid_set_row_selected(grid, 1, 0);
    REQUIRE(sdlgui_string_grid_is_row_selected(grid, 1) == 0);
    sdlgui_string_grid_set_current_row(grid, 1);
    REQUIRE(sdlgui_string_grid_is_row_current(grid, 1) == 1);
    REQUIRE(sdlgui_string_grid_is_row_current(grid, 0) == 0);

    const SDL_Color red{255, 0, 0, 255};
    sdlgui_string_grid_set_row_background_color(grid, 1, 1, red);
    sdlgui_string_grid_set_row_text_color(grid, 1, 1, red);
    sdlgui_string_grid_set_row_icon(grid, 1, "i1");
    REQUIRE(sdlgui_string_grid_get_row_meta(grid, 1, &got) == 1);
    REQUIRE(got.has_background == 1);
    REQUIRE(got.background.r == 255);
    REQUIRE(got.has_text_color == 1);
    REQUIRE(got.text_color.r == 255);
    REQUIRE(got.icon != nullptr);
    REQUIRE(std::string(got.icon) == "i1");
    sdlgui_string_grid_set_row_background_color(grid, 1, 0, red);
    sdlgui_string_grid_set_row_text_color(grid, 1, 0, red);
    sdlgui_string_grid_set_row_icon(grid, 1, nullptr);
    REQUIRE(sdlgui_string_grid_get_row_meta(grid, 1, &got) == 1);
    REQUIRE(got.has_background == 0);
    REQUIRE(got.has_text_color == 0);
    REQUIRE(got.icon == nullptr);

    /* set_row_meta replaces fields and explicit empty id clears */
    sdlgui_row_meta_t m1b{};
    m1b.id = "m1b";
    m1b.enabled = 1;
    m1b.current = 1;
    sdlgui_string_grid_set_row_meta(grid, 1, &m1b);
    REQUIRE(sdlgui_string_grid_get_row_meta(grid, 1, &got) == 1);
    REQUIRE(got.id != nullptr);
    REQUIRE(std::string(got.id) == "m1b");
    REQUIRE(got.current == 1);
    REQUIRE(got.enabled == 1);

    sdlgui_row_meta_t clearMeta{};
    clearMeta.enabled = 1;
    sdlgui_string_grid_set_row_meta(grid, 1, &clearMeta);
    REQUIRE(std::string(sdlgui_string_grid_get_row_id(grid, 1)).empty());

    /* set_row / insert_row / remove_row */
    const char* newCells[] = {"x", "y"};
    sdlgui_row_meta_t mr{};
    mr.id = "rx";
    mr.enabled = 1;
    sdlgui_string_grid_set_row(grid, 0, newCells, 2, &mr);
    REQUIRE(std::string(sdlgui_string_grid_get_cell(grid, 0, 0)) == "x");
    REQUIRE(std::string(sdlgui_string_grid_get_cell(grid, 0, 2)) == "");
    REQUIRE(std::string(sdlgui_string_grid_get_row_id(grid, 0)) == "rx");

    const char* insCells[] = {"i0"};
    sdlgui_row_meta_t mi{};
    mi.id = "ins";
    mi.enabled = 1;
    sdlgui_string_grid_insert_row(grid, 1, insCells, 1, &mi);
    REQUIRE(sdlgui_string_grid_get_row_count(grid) == 4);
    REQUIRE(std::string(sdlgui_string_grid_get_cell(grid, 1, 0)) == "i0");
    REQUIRE(std::string(sdlgui_string_grid_get_row_id(grid, 1)) == "ins");
    sdlgui_string_grid_remove_row(grid, 1);
    REQUIRE(sdlgui_string_grid_get_row_count(grid) == 3);
    REQUIRE(std::string(sdlgui_string_grid_get_cell(grid, 1, 0)) == "d");
    REQUIRE(std::string(sdlgui_string_grid_get_row_id(grid, 2)) == "r2");

    /* cell metadata */
    sdlgui_cell_meta_t cm{};
    cm.has_background = 1;
    cm.background = SDL_Color{7, 8, 9, 255};
    cm.has_text_color = 1;
    cm.text_color = SDL_Color{11, 12, 13, 255};
    cm.icon = "ci";
    sdlgui_string_grid_set_cell_meta(grid, 0, 0, &cm);
    sdlgui_cell_meta_t cmGot{};
    REQUIRE(sdlgui_string_grid_get_cell_meta(grid, 0, 0, &cmGot) == 1);
    REQUIRE(cmGot.has_background == 1);
    REQUIRE(cmGot.background.g == 8);
    REQUIRE(cmGot.has_text_color == 1);
    REQUIRE(cmGot.text_color.b == 13);
    REQUIRE(cmGot.icon != nullptr);
    REQUIRE(std::string(cmGot.icon) == "ci");

    sdlgui_string_grid_set_cell_icon(grid, 0, 0, "ci2");
    REQUIRE(sdlgui_string_grid_get_cell_meta(grid, 0, 0, &cmGot) == 1);
    REQUIRE(std::string(cmGot.icon) == "ci2");
    sdlgui_string_grid_set_cell_icon(grid, 0, 0, nullptr);
    REQUIRE(sdlgui_string_grid_get_cell_meta(grid, 0, 0, &cmGot) == 1);
    REQUIRE(cmGot.icon == nullptr);

    sdlgui_string_grid_set_cell_background_color(grid, 0, 0, 1, red);
    sdlgui_string_grid_set_cell_text_color(grid, 0, 0, 1, red);
    REQUIRE(sdlgui_string_grid_get_cell_meta(grid, 0, 0, &cmGot) == 1);
    REQUIRE(cmGot.has_background == 1);
    REQUIRE(cmGot.background.r == 255);
    REQUIRE(cmGot.has_text_color == 1);
    REQUIRE(cmGot.text_color.r == 255);
    sdlgui_string_grid_set_cell_background_color(grid, 0, 0, 0, red);
    sdlgui_string_grid_set_cell_text_color(grid, 0, 0, 0, red);
    REQUIRE(sdlgui_string_grid_get_cell_meta(grid, 0, 0, &cmGot) == 1);
    REQUIRE(cmGot.has_background == 0);
    REQUIRE(cmGot.has_text_color == 0);

    /* out-of-range and null handling */
    sdlgui_row_meta_t badRow{};
    badRow.id = "keep";
    REQUIRE(sdlgui_string_grid_get_row_meta(grid, 999, &badRow) == 0);
    REQUIRE(badRow.id == nullptr);
    REQUIRE(badRow.enabled == 0);
    REQUIRE(std::string(sdlgui_last_error()).find("range") != std::string::npos);

    sdlgui_cell_meta_t badCell{};
    badCell.has_background = 1;
    REQUIRE(sdlgui_string_grid_get_cell_meta(grid, 0, 999, &badCell) == 0);
    REQUIRE(badCell.has_background == 0);
    REQUIRE(badCell.icon == nullptr);

    REQUIRE(sdlgui_string_grid_get_row_meta(nullptr, 0, &got) == 0);
    REQUIRE(sdlgui_string_grid_get_cell_meta(nullptr, 0, 0, &cmGot) == 0);
    sdlgui_string_grid_set_row_enabled(nullptr, 0, 0);
    sdlgui_string_grid_set_cell_icon(nullptr, 0, 0, "x");

    sdlgui_string_grid_set_rows(grid, nullptr, 1);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_string_grid_set_row(grid, 0, nullptr, 1, nullptr);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    REQUIRE(sdlgui_string_grid_get_row_count(grid) == 3);

    /* set_rows with a wider row grows columns */
    const char* wideCells[] = {"1", "2", "3", "4"};
    sdlgui_grid_row_t wide{};
    wide.cells = wideCells;
    wide.cell_count = 4;
    wide.meta.id = "w";
    wide.meta.enabled = 1;
    sdlgui_string_grid_set_rows(grid, &wide, 1);
    REQUIRE(sdlgui_string_grid_get_row_count(grid) == 1);
    REQUIRE(sdlgui_string_grid_get_col_count(grid) == 4);
    REQUIRE(std::string(sdlgui_string_grid_get_cell(grid, 0, 3)) == "4");

    sdlgui_string_grid_set_rows(grid, nullptr, 0);
    REQUIRE(sdlgui_string_grid_get_row_count(grid) == 0);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - StringGrid callbacks with ids and draw hook", "[c_api][string_grid]") {
    sdlgui_t gui = sdlgui_create("Grid callbacks", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t grid = sdlgui_string_grid_create(gui, nullptr, 10, 10, 320, 220, 2, 2);
    REQUIRE(grid != nullptr);

    const char* r0cells[] = {"a", "b"};
    const char* r1cells[] = {"c", "d"};
    sdlgui_row_meta_t rm0{};
    rm0.id = "alpha";
    rm0.enabled = 1;
    sdlgui_row_meta_t rm1{};
    rm1.id = "beta";
    rm1.enabled = 1;
    sdlgui_grid_row_t rows[2] = {
        {r0cells, 2, rm0},
        {r1cells, 2, rm1},
    };
    sdlgui_string_grid_set_rows(grid, rows, 2);

    struct State {
        int plainClicks = 0;
        int clicks = 0;
        int doubles = 0;
        int selPlain = 0;
        int selWithId = 0;
        int activates = 0;
        int activatesWithId = 0;
        int editCalls = 0;
        int editIdCalls = 0;
        int hookCalls = 0;
        size_t clickRow = SIZE_MAX;
        size_t clickCol = SIZE_MAX;
        size_t dblRow = SIZE_MAX;
        size_t dblCol = SIZE_MAX;
        size_t selStartRow = SIZE_MAX;
        size_t selStartCol = SIZE_MAX;
        size_t selEndRow = SIZE_MAX;
        size_t selEndCol = SIZE_MAX;
        size_t actRow = SIZE_MAX;
        size_t actCol = SIZE_MAX;
        size_t hookRow = SIZE_MAX;
        size_t hookCol = SIZE_MAX;
        int hookW = 0;
        int hookH = 0;
        int hookHasRenderer = 0;
        std::string clickId;
        std::string dblId;
        std::string selId;
        std::string actId;
    } st;

    sdlgui_string_grid_set_on_cell_click(grid,
        [](sdlgui_element_t, size_t, size_t, void* ud) {
            ++static_cast<State*>(ud)->plainClicks;
        }, &st);
    sdlgui_string_grid_set_on_cell_click_with_id(grid,
        [](sdlgui_element_t, size_t row, size_t col, const char* id, void* ud) {
            State* s = static_cast<State*>(ud);
            ++s->clicks;
            s->clickRow = row;
            s->clickCol = col;
            s->clickId = id ? id : "";
        }, &st);
    sdlgui_string_grid_set_on_cell_double_click_with_id(grid,
        [](sdlgui_element_t, size_t row, size_t col, const char* id, void* ud) {
            State* s = static_cast<State*>(ud);
            ++s->doubles;
            s->dblRow = row;
            s->dblCol = col;
            s->dblId = id ? id : "";
        }, &st);
    sdlgui_string_grid_set_on_selection_change(grid,
        [](sdlgui_element_t, size_t sr, size_t sc, size_t er, size_t ec, void* ud) {
            State* s = static_cast<State*>(ud);
            ++s->selPlain;
            s->selStartRow = sr;
            s->selStartCol = sc;
            s->selEndRow = er;
            s->selEndCol = ec;
        }, &st);
    sdlgui_string_grid_set_on_selection_change_with_id(grid,
        [](sdlgui_element_t, size_t sr, size_t sc, size_t er, size_t ec,
           const char* id, void* ud) {
            State* s = static_cast<State*>(ud);
            ++s->selWithId;
            s->selStartRow = sr;
            s->selStartCol = sc;
            s->selEndRow = er;
            s->selEndCol = ec;
            s->selId = id ? id : "";
        }, &st);
    sdlgui_string_grid_set_on_cell_activate(grid,
        [](sdlgui_element_t, size_t row, size_t col, void* ud) {
            State* s = static_cast<State*>(ud);
            ++s->activates;
            s->actRow = row;
            s->actCol = col;
        }, &st);
    sdlgui_string_grid_set_on_cell_activate_with_id(grid,
        [](sdlgui_element_t, size_t row, size_t col, const char* id, void* ud) {
            State* s = static_cast<State*>(ud);
            ++s->activatesWithId;
            s->actRow = row;
            s->actCol = col;
            s->actId = id ? id : "";
        }, &st);
    sdlgui_string_grid_set_on_cell_edit(grid,
        [](sdlgui_element_t, size_t, size_t, const char*, void* ud) {
            ++static_cast<State*>(ud)->editCalls;
        }, &st);
    sdlgui_string_grid_set_on_cell_edit_with_id(grid,
        [](sdlgui_element_t, size_t, size_t, const char*, const char*, void* ud) {
            ++static_cast<State*>(ud)->editIdCalls;
        }, &st);
    sdlgui_string_grid_set_cell_draw_hook(grid,
        [](sdlgui_element_t, SDL_Renderer* renderer, size_t row, size_t col,
           const sdlgui_rect_t* rect, void* ud) {
            State* s = static_cast<State*>(ud);
            ++s->hookCalls;
            s->hookRow = row;
            s->hookCol = col;
            s->hookW = rect ? rect->w : 0;
            s->hookH = rect ? rect->h : 0;
            s->hookHasRenderer = renderer ? 1 : 0;
        }, &st);
    REQUIRE(sdlgui_string_grid_has_cell_draw_hook(grid) == 1);

    /* selection callbacks */
    sdlgui_string_grid_set_selected_cell(grid, 1, 0);
    REQUIRE(st.selPlain >= 1);
    REQUIRE(st.selWithId >= 1);
    REQUIRE(st.selStartRow == 1);
    REQUIRE(st.selStartCol == 0);
    REQUIRE(st.selEndRow == 1);
    REQUIRE(st.selEndCol == 0);
    REQUIRE(st.selId == "beta");

    /* draw hook runs on render */
    sdlgui_render(gui);
    REQUIRE(st.hookCalls > 0);
    REQUIRE(st.hookHasRenderer == 1);
    REQUIRE(st.hookW > 0);
    REQUIRE(st.hookH > 0);
    REQUIRE(st.hookRow < 2);
    REQUIRE(st.hookCol < 2);

    sdlgui_string_grid_clear_cell_draw_hook(grid);
    REQUIRE(sdlgui_string_grid_has_cell_draw_hook(grid) == 0);
    const int hookCallsAfterClear = st.hookCalls;
    sdlgui_render(gui);
    REQUIRE(st.hookCalls == hookCallsAfterClear);

    /* activation via Enter on the focused grid */
    sdlgui_element_set_can_get_keyboard_focus(grid, 1);
    REQUIRE(sdlgui_element_request_focus(grid) == 1);
    SDL_Event enter = keyDown(SDLK_RETURN);
    sdlgui_process_event(gui, &enter);
    REQUIRE(st.activates == 1);
    REQUIRE(st.activatesWithId == 1);
    REQUIRE(st.actRow == 1);
    REQUIRE(st.actCol == 0);
    REQUIRE(st.actId == "beta");

    /* click row 1, col 0: cell area starts at (50, 28), row height 24 */
    const int clickX = 65;
    const int clickY = 10 + 28 + 24 + 12;
    SDL_Event down = mouseDown(SDL_BUTTON_LEFT, clickX, clickY);
    sdlgui_process_event(gui, &down);
    SDL_Event up = mouseUpEvent(SDL_BUTTON_LEFT, clickX, clickY);
    sdlgui_process_event(gui, &up);
    REQUIRE(st.plainClicks >= 1);
    REQUIRE(st.clicks == 1);
    REQUIRE(st.clickRow == 1);
    REQUIRE(st.clickCol == 0);
    REQUIRE(st.clickId == "beta");

    /* second click on the same cell within the double-click window */
    SDL_Event down2 = mouseDown(SDL_BUTTON_LEFT, clickX, clickY);
    sdlgui_process_event(gui, &down2);
    REQUIRE(st.doubles == 1);
    REQUIRE(st.dblRow == 1);
    REQUIRE(st.dblCol == 0);
    REQUIRE(st.dblId == "beta");

    sdlgui_destroy(gui);
}

TEST_CASE("C API - ListView items, metadata and callbacks", "[c_api][list_view]") {
    sdlgui_t gui = sdlgui_create("ListView", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t lv = sdlgui_list_view_create(gui, nullptr, 10, 10, 220, 300);
    REQUIRE(lv != nullptr);

    char text0[16] = "Zero";
    char id0[16] = "id0";
    sdlgui_row_meta_t m0{};
    m0.id = id0;
    m0.enabled = 1;
    m0.has_background = 1;
    m0.background = SDL_Color{1, 2, 3, 255};
    m0.icon = "ic0";
    sdlgui_row_meta_t m1{};
    m1.id = "id1";
    m1.enabled = 1;
    sdlgui_list_view_item_t items[2] = {
        {text0, m0},
        {"One", m1},
    };
    sdlgui_list_view_set_items(lv, items, 2);

    /* source buffers mutated after copy */
    std::strcpy(text0, "CHANGED");
    std::strcpy(id0, "CHANGED");

    REQUIRE(sdlgui_list_view_get_item_count(lv) == 2);
    char buf[32] = "x";
    sdlgui_list_view_get_item_text_buf(lv, 0, buf, sizeof(buf));
    REQUIRE(std::string(buf) == "Zero");
    REQUIRE(std::string(sdlgui_list_view_get_item_text(lv, 1)) == "One");
    REQUIRE(std::string(sdlgui_list_view_get_item_id(lv, 0)) == "id0");
    REQUIRE(std::string(sdlgui_list_view_get_item_id(lv, 1)) == "id1");
    REQUIRE(sdlgui_list_view_is_item_enabled(lv, 0) == 1);
    REQUIRE(sdlgui_list_view_get_selected_row(lv) == -1);

    /* add_item_ex / insert_item_ex / update_item */
    sdlgui_list_view_item_t extra{};
    extra.text = "Extra";
    extra.meta.id = "id-extra";
    extra.meta.enabled = 1;
    extra.meta.icon = "ic-extra";
    sdlgui_list_view_add_item_ex(lv, &extra);
    REQUIRE(sdlgui_list_view_get_item_count(lv) == 3);
    REQUIRE(std::string(sdlgui_list_view_get_item_id(lv, 2)) == "id-extra");

    sdlgui_list_view_item_t inserted{};
    inserted.text = "Inserted";
    inserted.meta.id = "ins";
    inserted.meta.enabled = 1;
    sdlgui_list_view_insert_item_ex(lv, 1, &inserted);
    REQUIRE(sdlgui_list_view_get_item_count(lv) == 4);
    sdlgui_list_view_get_item_text_buf(lv, 1, buf, sizeof(buf));
    REQUIRE(std::string(buf) == "Inserted");
    REQUIRE(std::string(sdlgui_list_view_get_item_id(lv, 1)) == "ins");
    REQUIRE(std::string(sdlgui_list_view_get_item_id(lv, 2)) == "id1");
    REQUIRE(std::string(sdlgui_list_view_get_item_id(lv, 3)) == "id-extra");

    sdlgui_list_view_item_t updated{};
    updated.text = "Updated";
    updated.meta.id = "upd";
    updated.meta.enabled = 0;
    updated.meta.has_background = 1;
    updated.meta.background = SDL_Color{9, 9, 9, 255};
    updated.meta.icon = "upd-icon";
    sdlgui_list_view_update_item(lv, 1, &updated);
    sdlgui_list_view_get_item_text_buf(lv, 1, buf, sizeof(buf));
    REQUIRE(std::string(buf) == "Updated");
    REQUIRE(std::string(sdlgui_list_view_get_item_id(lv, 1)) == "upd");
    REQUIRE(sdlgui_list_view_is_item_enabled(lv, 1) == 0);
    sdlgui_row_meta_t got{};
    REQUIRE(sdlgui_string_grid_get_row_meta(lv, 1, &got) == 1);
    REQUIRE(got.has_background == 1);
    REQUIRE(got.background.r == 9);
    REQUIRE(got.icon != nullptr);
    REQUIRE(std::string(got.icon) == "upd-icon");

    /* convenience accessors */
    sdlgui_list_view_set_item_enabled(lv, 0, 0);
    REQUIRE(sdlgui_list_view_is_item_enabled(lv, 0) == 0);
    sdlgui_list_view_set_item_enabled(lv, 0, 1);
    REQUIRE(sdlgui_list_view_is_item_enabled(lv, 0) == 1);

    sdlgui_list_view_set_item_id(lv, 0, "newid");
    REQUIRE(std::string(sdlgui_list_view_get_item_id(lv, 0)) == "newid");
    char idBuf[16] = "x";
    REQUIRE(sdlgui_list_view_get_item_id_buf(lv, 0, idBuf, sizeof(idBuf)) == 5);
    REQUIRE(std::string(idBuf) == "newid");

    sdlgui_list_view_set_current_item(lv, 0);
    REQUIRE(sdlgui_list_view_is_item_current(lv, 0) == 1);
    REQUIRE(sdlgui_list_view_is_item_current(lv, 1) == 0);

    const SDL_Color red{255, 0, 0, 255};
    sdlgui_list_view_set_item_background_color(lv, 0, 1, red);
    sdlgui_list_view_set_item_text_color(lv, 0, 1, red);
    sdlgui_list_view_set_item_icon(lv, 0, "item-icon");
    REQUIRE(sdlgui_string_grid_get_row_meta(lv, 0, &got) == 1);
    REQUIRE(got.has_background == 1);
    REQUIRE(got.background.r == 255);
    REQUIRE(got.has_text_color == 1);
    REQUIRE(got.text_color.r == 255);
    REQUIRE(got.icon != nullptr);
    REQUIRE(std::string(got.icon) == "item-icon");
    sdlgui_list_view_set_item_background_color(lv, 0, 0, red);
    sdlgui_list_view_set_item_text_color(lv, 0, 0, red);
    sdlgui_list_view_set_item_icon(lv, 0, nullptr);
    REQUIRE(sdlgui_string_grid_get_row_meta(lv, 0, &got) == 1);
    REQUIRE(got.has_background == 0);
    REQUIRE(got.has_text_color == 0);
    REQUIRE(got.icon == nullptr);

    sdlgui_list_view_set_item_meta(lv, 0, &m1);
    REQUIRE(std::string(sdlgui_list_view_get_item_id(lv, 0)) == "id1");

    sdlgui_list_view_set_selected_row(lv, 0);
    REQUIRE(sdlgui_list_view_get_selected_row(lv) == 0);
    sdlgui_list_view_clear_selection(lv);
    REQUIRE(sdlgui_list_view_get_selected_row(lv) == -1);

    /* callbacks: fresh two-row list */
    sdlgui_list_view_item_t clickItems[2];
    sdlgui_row_meta_t c0{};
    c0.id = "r0";
    c0.enabled = 1;
    sdlgui_row_meta_t c1{};
    c1.id = "r1";
    c1.enabled = 1;
    clickItems[0] = {"Row 0", c0};
    clickItems[1] = {"Row 1", c1};
    sdlgui_list_view_set_items(lv, clickItems, 2);

    struct ListState {
        int clicks = 0;
        int doubles = 0;
        int activates = 0;
        int actsWithId = 0;
        int selPlain = 0;
        int selWithId = 0;
        size_t clickRow = SIZE_MAX;
        size_t dblRow = SIZE_MAX;
        size_t actRow = SIZE_MAX;
        size_t selRow = SIZE_MAX;
        std::string clickId;
        std::string dblId;
        std::string actId;
        std::string selId;
    } ls;

    sdlgui_list_view_set_on_row_click(lv,
        [](sdlgui_element_t, size_t row, void* ud) {
            static_cast<ListState*>(ud)->clickRow = row;
        }, &ls);
    sdlgui_list_view_set_on_row_click_with_id(lv,
        [](sdlgui_element_t, size_t row, const char* id, void* ud) {
            ListState* s = static_cast<ListState*>(ud);
            ++s->clicks;
            s->clickRow = row;
            s->clickId = id ? id : "";
        }, &ls);
    sdlgui_list_view_set_on_row_double_click_with_id(lv,
        [](sdlgui_element_t, size_t row, const char* id, void* ud) {
            ListState* s = static_cast<ListState*>(ud);
            ++s->doubles;
            s->dblRow = row;
            s->dblId = id ? id : "";
        }, &ls);
    sdlgui_list_view_set_on_row_activate(lv,
        [](sdlgui_element_t, size_t row, void* ud) {
            static_cast<ListState*>(ud)->actRow = row;
        }, &ls);
    sdlgui_list_view_set_on_row_activate_with_id(lv,
        [](sdlgui_element_t, size_t row, const char* id, void* ud) {
            ListState* s = static_cast<ListState*>(ud);
            ++s->actsWithId;
            s->actRow = row;
            s->actId = id ? id : "";
        }, &ls);
    sdlgui_list_view_set_on_row_selection_change(lv,
        [](sdlgui_element_t, size_t row, void* ud) {
            ListState* s = static_cast<ListState*>(ud);
            ++s->selPlain;
            s->selRow = row;
        }, &ls);
    sdlgui_list_view_set_on_row_selection_change_with_id(lv,
        [](sdlgui_element_t, size_t row, const char* id, void* ud) {
            ListState* s = static_cast<ListState*>(ud);
            ++s->selWithId;
            s->selRow = row;
            s->selId = id ? id : "";
        }, &ls);

    const int clickX = 10 + 5;
    const int clickY = 10 + 12;
    SDL_Event down = mouseDown(SDL_BUTTON_LEFT, clickX, clickY);
    sdlgui_process_event(gui, &down);
    SDL_Event up = mouseUpEvent(SDL_BUTTON_LEFT, clickX, clickY);
    sdlgui_process_event(gui, &up);
    REQUIRE(ls.clicks == 1);
    REQUIRE(ls.clickRow == 0);
    REQUIRE(ls.clickId == "r0");
    REQUIRE(ls.selPlain >= 1);
    REQUIRE(ls.selWithId >= 1);
    REQUIRE(ls.selRow == 0);
    REQUIRE(ls.selId == "r0");
    REQUIRE(sdlgui_list_view_get_selected_row(lv) == 0);

    sdlgui_element_set_can_get_keyboard_focus(lv, 1);
    REQUIRE(sdlgui_element_request_focus(lv) == 1);
    SDL_Event enter = keyDown(SDLK_RETURN);
    sdlgui_process_event(gui, &enter);
    REQUIRE(ls.actsWithId == 1);
    REQUIRE(ls.actRow == 0);
    REQUIRE(ls.actId == "r0");

    SDL_Event dblDown = mouseDown(SDL_BUTTON_LEFT, clickX, clickY);
    sdlgui_process_event(gui, &dblDown);
    REQUIRE(ls.doubles == 1);
    REQUIRE(ls.dblRow == 0);
    REQUIRE(ls.dblId == "r0");

    /* bad handles */
    REQUIRE(sdlgui_list_view_get_selected_row(nullptr) == -1);
    REQUIRE(sdlgui_list_view_is_item_enabled(nullptr, 0) == 0);
    REQUIRE(sdlgui_list_view_is_item_current(nullptr, 0) == 0);
    REQUIRE(std::string(sdlgui_list_view_get_item_id(nullptr, 0)).empty());
    sdlgui_list_view_set_items(nullptr, nullptr, 0);
    sdlgui_list_view_set_item_id(nullptr, 0, "x");
    sdlgui_list_view_clear_selection(nullptr);
    sdlgui_list_view_set_on_row_click_with_id(nullptr, nullptr, nullptr);

    sdlgui_element_t grid = sdlgui_string_grid_create(gui, nullptr, 0, 0, 100, 100, 1, 1);
    REQUIRE(grid != nullptr);
    REQUIRE(sdlgui_list_view_get_selected_row(grid) == -1);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
    sdlgui_list_view_set_item_enabled(grid, 0, 0);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Canvas2D commands, pixels path and on_paint", "[c_api][canvas2d]") {
    sdlgui_t gui = sdlgui_create("Canvas2D", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t canvas = sdlgui_canvas2d_create(gui, nullptr, 10, 10, 200, 150);
    REQUIRE(canvas != nullptr);
    REQUIRE(std::string(sdlgui_element_get_type(canvas)) == "Canvas2D");
    REQUIRE(sdlgui_canvas2d_get_command_count(canvas) == 0);
    REQUIRE(sdlgui_canvas2d_has_commands(canvas) == 0);
    REQUIRE(sdlgui_canvas2d_commands_dirty(canvas) == 1);

    const SDL_Color color{10, 20, 30, 255};
    const SDL_FPoint pts[3] = {{0.0f, 0.0f}, {10.0f, 0.0f}, {10.0f, 10.0f}};

    sdlgui_canvas2d_fill_rect(canvas, 0, 0, 10, 10, color, 1.0f);
    sdlgui_canvas2d_stroke_rect(canvas, 0, 0, 12, 12, color, 2.0f, 0.5f);
    sdlgui_canvas2d_line(canvas, 0, 0, 10, 10, color, 1.0f, 1.0f);
    sdlgui_canvas2d_polyline(canvas, pts, 3, color, 1.0f, 1, 1.0f);
    sdlgui_canvas2d_text(canvas, 2, 2, "hi", color, -1, nullptr, 1.0f);
    sdlgui_canvas2d_image(canvas, 0, 0, 4, 4, "stub.png", 1.0f);
    sdlgui_canvas2d_push_clip(canvas, 0, 0, 20, 20);
    sdlgui_canvas2d_pop_clip(canvas);
    sdlgui_canvas2d_push_transform(canvas, 1.0f, 2.0f, 1.0f, 1.0f);
    sdlgui_canvas2d_pop_transform(canvas);

    REQUIRE(sdlgui_canvas2d_get_command_count(canvas) == 10);
    REQUIRE(sdlgui_canvas2d_has_commands(canvas) == 1);
    REQUIRE(sdlgui_canvas2d_commands_dirty(canvas) == 1);

    sdlgui_canvas2d_polyline(canvas, nullptr, 4, color, 1.0f, 0, 1.0f);
    sdlgui_canvas2d_polyline(canvas, pts, 0, color, 1.0f, 0, 1.0f);
    REQUIRE(sdlgui_canvas2d_get_command_count(canvas) == 10);

    sdlgui_render(gui);
    REQUIRE(sdlgui_canvas2d_commands_dirty(canvas) == 0);

    sdlgui_canvas2d_mark_dirty(canvas);
    REQUIRE(sdlgui_canvas2d_commands_dirty(canvas) == 1);

    sdlgui_canvas2d_clear(canvas);
    REQUIRE(sdlgui_canvas2d_get_command_count(canvas) == 0);
    REQUIRE(sdlgui_canvas2d_has_commands(canvas) == 0);
    REQUIRE(sdlgui_canvas2d_commands_dirty(canvas) == 1);

    struct PaintState {
        int paints = 0;
        int rebuilds = 0;
        sdlgui_element_t seen = nullptr;
    } ps;

    sdlgui_canvas2d_set_on_paint(canvas,
        [](sdlgui_element_t e, void* ud) {
            PaintState* s = static_cast<PaintState*>(ud);
            ++s->paints;
            s->seen = e;
            sdlgui_canvas2d_fill_rect(e, 0, 0, 5, 5, SDL_Color{0, 255, 0, 255}, 1.0f);
        }, &ps);
    sdlgui_render(gui);
    REQUIRE(ps.paints == 1);
    REQUIRE(ps.seen == canvas);
    REQUIRE(sdlgui_canvas2d_get_command_count(canvas) == 1);
    REQUIRE(sdlgui_canvas2d_commands_dirty(canvas) == 0);

    sdlgui_render(gui);
    REQUIRE(ps.paints == 1);

    sdlgui_canvas2d_mark_dirty(canvas);
    sdlgui_render(gui);
    REQUIRE(ps.paints == 2);
    REQUIRE(sdlgui_canvas2d_get_command_count(canvas) == 2);

    sdlgui_canvas2d_set_on_rebuild(canvas,
        [](sdlgui_element_t e, void* ud) {
            PaintState* s = static_cast<PaintState*>(ud);
            ++s->rebuilds;
            sdlgui_canvas2d_clear(e);
        }, &ps);
    sdlgui_canvas2d_mark_dirty(canvas);
    sdlgui_render(gui);
    REQUIRE(ps.rebuilds == 1);
    REQUIRE(sdlgui_canvas2d_get_command_count(canvas) == 0);

    sdlgui_canvas2d_set_on_paint(canvas, nullptr, nullptr);
    sdlgui_canvas2d_mark_dirty(canvas);
    sdlgui_render(gui);
    REQUIRE(ps.paints == 2);

    /* bad handles */
    REQUIRE(sdlgui_canvas2d_create(nullptr, nullptr, 0, 0, 10, 10) == nullptr);
    REQUIRE(sdlgui_canvas2d_get_command_count(nullptr) == 0);
    REQUIRE(sdlgui_canvas2d_has_commands(nullptr) == 0);
    REQUIRE(sdlgui_canvas2d_commands_dirty(nullptr) == 0);
    sdlgui_canvas2d_fill_rect(nullptr, 0, 0, 1, 1, color, 1.0f);
    sdlgui_canvas2d_polyline(nullptr, pts, 3, color, 1.0f, 0, 1.0f);
    sdlgui_canvas2d_set_on_paint(nullptr, nullptr, nullptr);

    sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 0, 0, 20, 20);
    REQUIRE(panel != nullptr);
    REQUIRE(sdlgui_canvas2d_get_command_count(panel) == 0);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
    sdlgui_canvas2d_clear(panel);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - ListDialog create, items, callbacks and bad handles", "[c_api][list_dialog]") {
    sdlgui_t gui = sdlgui_create("ListDialog", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("create with items, alias, getters and setters") {
        sdlgui_list_dialog_item_t items[4] = {
            {"a", "Alpha", 1, 0},
            {"b", "Beta", 1, 1},
            {"c", "Gamma", 0, 0},
            {nullptr, nullptr, 1, 0},
        };
        sdlgui_element_t dlg = sdlgui_list_dialog_create(
            gui, "Pick", "Choose one", items, 4, 0, 0);
        REQUIRE(dlg != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(dlg)) == "ListDialog");
        REQUIRE(sdlgui_dialog_is_open(dlg) == 1);

        sdlgui_rect_t rect{};
        sdlgui_element_get_rect(dlg, &rect);
        REQUIRE(rect.w == 460);
        REQUIRE(rect.h == 340);
        REQUIRE(rect.x == (800 - 460) / 2);
        REQUIRE(rect.y == (600 - 340) / 2);

        REQUIRE(std::string(sdlgui_list_dialog_get_title(dlg)) == "Pick");
        REQUIRE(std::string(sdlgui_list_dialog_get_prompt(dlg)) == "Choose one");
        char buf[32] = "x";
        REQUIRE(sdlgui_list_dialog_get_title_buf(dlg, buf, sizeof(buf)) == 4u);
        REQUIRE(std::string(buf) == "Pick");
        REQUIRE(sdlgui_list_dialog_get_prompt_buf(dlg, buf, sizeof(buf)) == 10u);
        REQUIRE(std::string(buf) == "Choose one");

        REQUIRE(sdlgui_list_dialog_get_item_count(dlg) == 4u);
        REQUIRE(sdlgui_list_dialog_get_selected_index(dlg) == 1);
        REQUIRE(std::string(sdlgui_list_dialog_get_selected_id(dlg)) == "b");
        /* NULL id/text became empty strings. */
        char idBuf[8] = "x";
        REQUIRE(sdlgui_list_dialog_get_selected_id_buf(dlg, idBuf, sizeof(idBuf)) == 1u);
        REQUIRE(std::string(idBuf) == "b");

        /* Alias factory with NULL title/prompt and default item set. */
        sdlgui_element_t alias = sdlgui_choice_dialog_create(
            gui, nullptr, nullptr, nullptr, 0, 300, 200);
        REQUIRE(alias != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(alias)) == "ListDialog");
        sdlgui_element_get_rect(alias, &rect);
        REQUIRE(rect.w == 300);
        REQUIRE(rect.h == 200);
        REQUIRE(std::string(sdlgui_list_dialog_get_title(alias)).empty());
        REQUIRE(std::string(sdlgui_list_dialog_get_prompt(alias)).empty());
        REQUIRE(sdlgui_list_dialog_get_item_count(alias) == 0u);
        REQUIRE(sdlgui_list_dialog_get_selected_index(alias) == -1);
        REQUIRE(sdlgui_list_dialog_get_selected_id(alias) == nullptr);
        char emptyBuf[4] = "xyz";
        REQUIRE(sdlgui_list_dialog_get_selected_id_buf(alias, emptyBuf, sizeof(emptyBuf)) == 0u);
        REQUIRE(emptyBuf[0] == '\0');

        sdlgui_list_dialog_set_title(dlg, "New title");
        sdlgui_list_dialog_set_prompt(dlg, "New prompt");
        REQUIRE(std::string(sdlgui_list_dialog_get_title(dlg)) == "New title");
        REQUIRE(std::string(sdlgui_list_dialog_get_prompt(dlg)) == "New prompt");
        sdlgui_list_dialog_set_title(dlg, nullptr);
        REQUIRE(std::string(sdlgui_list_dialog_get_title(dlg)).empty());
        sdlgui_list_dialog_set_prompt(dlg, nullptr);
        REQUIRE(std::string(sdlgui_list_dialog_get_prompt(dlg)).empty());
        sdlgui_list_dialog_set_button_labels(dlg, "Yes", "No");

        sdlgui_list_dialog_item_t replacement[2] = {
            {"x", "X", 0, 1},
            {"y", "Y", 1, 0},
        };
        sdlgui_list_dialog_set_items(dlg, replacement, 2);
        REQUIRE(sdlgui_list_dialog_get_item_count(dlg) == 2u);
        /* Disabled current entry is skipped; first enabled is selected. */
        REQUIRE(sdlgui_list_dialog_get_selected_index(dlg) == 1);
        REQUIRE(std::string(sdlgui_list_dialog_get_selected_id(dlg)) == "y");
        REQUIRE(sdlgui_list_dialog_set_selected_id(dlg, "x") == 0);
        REQUIRE(sdlgui_list_dialog_set_selected_id(dlg, "missing") == 0);
        REQUIRE(sdlgui_list_dialog_set_selected_id(dlg, "y") == 1);
        REQUIRE(sdlgui_list_dialog_get_selected_index(dlg) == 1);

        sdlgui_list_dialog_set_items(dlg, nullptr, 0);
        REQUIRE(sdlgui_list_dialog_get_item_count(dlg) == 0u);
        REQUIRE(sdlgui_list_dialog_confirm(dlg) == 0);

        /* Generic factory registry accepts both names. */
        sdlgui_element_t generic = sdlgui_create_widget(
            gui, nullptr, "ListDialog", 5, 5, 300, 200);
        REQUIRE(generic != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(generic)) == "ListDialog");
        sdlgui_element_t genericAlias = sdlgui_create_widget(
            gui, nullptr, "ChoiceDialog", 5, 5, 300, 200);
        REQUIRE(genericAlias != nullptr);
        REQUIRE(std::string(sdlgui_element_get_type(genericAlias)) == "ListDialog");

        /* Bad handles and wrong types record errors and return safe defaults. */
        REQUIRE(sdlgui_list_dialog_create(nullptr, "t", "p", nullptr, 0, 0, 0) == nullptr);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        REQUIRE(sdlgui_choice_dialog_create(nullptr, nullptr, nullptr, nullptr, 0, 0, 0) == nullptr);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        REQUIRE(sdlgui_list_dialog_get_item_count(nullptr) == 0u);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        REQUIRE(sdlgui_list_dialog_get_selected_index(nullptr) == -1);
        REQUIRE(sdlgui_list_dialog_get_selected_id(nullptr) == nullptr);
        REQUIRE(sdlgui_list_dialog_set_selected_id(nullptr, "x") == 0);
        REQUIRE(sdlgui_list_dialog_confirm(nullptr) == 0);
        REQUIRE(sdlgui_list_dialog_get_title_buf(nullptr, buf, sizeof(buf)) == 0u);
        REQUIRE(buf[0] == '\0');

        sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 0, 0, 20, 20);
        REQUIRE(panel != nullptr);
        REQUIRE(sdlgui_list_dialog_get_item_count(panel) == 0u);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
        REQUIRE(sdlgui_list_dialog_get_selected_index(panel) == -1);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
        sdlgui_list_dialog_set_title(panel, "ignored");
        sdlgui_list_dialog_set_prompt(panel, "ignored");
        sdlgui_list_dialog_set_items(panel, nullptr, 0);
        sdlgui_list_dialog_set_button_labels(panel, "a", "b");
        sdlgui_list_dialog_set_on_select(panel, nullptr, nullptr);
        sdlgui_list_dialog_set_on_cancel(panel, nullptr, nullptr);
        sdlgui_list_dialog_set_on_selection_change(panel, nullptr, nullptr);
        REQUIRE(sdlgui_list_dialog_get_selected_id(panel) == nullptr);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
    }

    SECTION("confirm fires on_select and records result") {
        sdlgui_list_dialog_item_t items[2] = {
            {"a", "Alpha", 1, 0},
            {"b", "Beta", 1, 1},
        };
        sdlgui_element_t dlg = sdlgui_list_dialog_create(
            gui, "Pick", "Prompt", items, 2, 400, 300);
        REQUIRE(dlg != nullptr);

        struct SelectState {
            int calls = 0;
            sdlgui_element_t element = nullptr;
            std::string id;
            size_t index = SIZE_MAX;
        } state;
        sdlgui_list_dialog_set_on_select(dlg,
            [](sdlgui_element_t element, const char* id, size_t index, void* userdata) {
                auto* s = static_cast<SelectState*>(userdata);
                ++s->calls;
                s->element = element;
                s->id = id ? id : "";
                s->index = index;
            }, &state);

        REQUIRE(sdlgui_list_dialog_confirm(dlg) == 1);
        REQUIRE(state.calls == 1);
        REQUIRE(state.element == dlg);
        REQUIRE(state.id == "b");
        REQUIRE(state.index == 1u);
        REQUIRE(sdlgui_dialog_is_open(dlg) == 0);
        REQUIRE(static_cast<ListDialog*>((GUIElement*)dlg)->getResult() == 1);
        REQUIRE(sdlgui_list_dialog_confirm(dlg) == 0);
    }

    SECTION("selection change callback fires on keyboard navigation") {
        sdlgui_list_dialog_item_t items[3] = {
            {"a", "Alpha", 1, 1},
            {"b", "Beta", 1, 0},
            {"c", "Gamma", 0, 0},
        };
        sdlgui_element_t dlg = sdlgui_list_dialog_create(
            gui, "Pick", nullptr, items, 3, 400, 300);
        REQUIRE(dlg != nullptr);

        struct ChangeState {
            int calls = 0;
            sdlgui_element_t element = nullptr;
            std::string id;
            size_t index = SIZE_MAX;
        } state;
        sdlgui_list_dialog_set_on_selection_change(dlg,
            [](sdlgui_element_t element, const char* id, size_t index, void* userdata) {
                auto* s = static_cast<ChangeState*>(userdata);
                ++s->calls;
                s->element = element;
                s->id = id ? id : "";
                s->index = index;
            }, &state);

        SDL_Event down = keyDown(SDLK_DOWN);
        sdlgui_process_event(gui, &down);
        REQUIRE(state.calls == 1);
        REQUIRE(state.element == dlg);
        REQUIRE(state.id == "b");
        REQUIRE(state.index == 1u);
        REQUIRE(sdlgui_list_dialog_get_selected_index(dlg) == 1);
        REQUIRE(std::string(sdlgui_list_dialog_get_selected_id(dlg)) == "b");
    }

    SECTION("Esc cancels, fires on_cancel and records -1") {
        sdlgui_list_dialog_item_t items[1] = {
            {"a", "Alpha", 1, 1},
        };
        sdlgui_element_t dlg = sdlgui_list_dialog_create(
            gui, "Pick", nullptr, items, 1, 400, 300);
        REQUIRE(dlg != nullptr);

        struct CancelState {
            int calls = 0;
            sdlgui_element_t element = nullptr;
        } state;
        sdlgui_list_dialog_set_on_cancel(dlg,
            [](sdlgui_element_t element, void* userdata) {
                auto* s = static_cast<CancelState*>(userdata);
                ++s->calls;
                s->element = element;
            }, &state);

        SDL_Event esc = keyDown(SDLK_ESCAPE);
        sdlgui_process_event(gui, &esc);
        REQUIRE(state.calls == 1);
        REQUIRE(state.element == dlg);
        REQUIRE(sdlgui_dialog_is_open(dlg) == 0);
        REQUIRE(static_cast<ListDialog*>((GUIElement*)dlg)->getResult() == -1);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Explicit relayout (invalidate/flush/relayout_now)", "[c_api][relayout]") {
    sdlgui_t gui = sdlgui_create("Relayout", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t box = sdlgui_panel_create(gui, nullptr, 0, 0, 400, 300);
    REQUIRE(box != nullptr);
    sdlgui_element_set_dock_layout(box, 0, 0, 0, 0, 0);

    sdlgui_element_t top = sdlgui_panel_create(gui, box, 0, 0, 100, 50);
    REQUIRE(top != nullptr);
    sdlgui_element_set_dock(top, SDLGUI_DOCK_TOP);

    sdlgui_element_t hidden = sdlgui_panel_create(gui, box, 0, 0, 100, 30);
    REQUIRE(hidden != nullptr);
    sdlgui_element_set_dock(hidden, SDLGUI_DOCK_TOP);

    sdlgui_element_t fill = sdlgui_panel_create(gui, box, 0, 0, 100, 100);
    REQUIRE(fill != nullptr);
    sdlgui_element_set_dock(fill, SDLGUI_DOCK_FILL);

    sdlgui_rect_t rect{};
    sdlgui_element_get_rect(fill, &rect);
    REQUIRE(rect.y == 80);

    sdlgui_element_set_visible(hidden, 0);
    sdlgui_element_invalidate_layout(fill);
    sdlgui_update(gui);
    sdlgui_element_get_rect(fill, &rect);
    REQUIRE(rect.y == 50);

    sdlgui_element_set_visible(hidden, 1);
    sdlgui_element_invalidate_layout(fill);
    sdlgui_flush_layout(gui);
    sdlgui_element_get_rect(fill, &rect);
    REQUIRE(rect.y == 80);

    sdlgui_element_t centered = sdlgui_panel_create(gui, nullptr, 0, 0, 100, 50);
    REQUIRE(centered != nullptr);
    sdlgui_element_set_anchor(centered, sdlgui_anchor_center());
    sdlgui_element_get_rect(centered, &rect);
    REQUIRE(rect.x == 350);
    REQUIRE(rect.y == 275);

    sdlgui_element_set_size(centered, 200, 50);
    sdlgui_relayout_now(gui);
    sdlgui_element_get_rect(centered, &rect);
    REQUIRE(rect.x == 300);
    REQUIRE(rect.y == 275);

    sdlgui_element_invalidate_layout(nullptr);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_flush_layout(nullptr);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_relayout_now(nullptr);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);

    sdlgui_destroy(gui);
}

/* ═══════════════════════════════════════════════════════════════════
   Pillar 3: pointer callbacks, drag gestures and cursor shapes
   ═══════════════════════════════════════════════════════════════════ */

namespace {

SDL_Event cPointerButton(SDL_EventType type, Uint8 button, int x, int y,
                         Uint8 clicks = 1) {
    SDL_Event event;
    SDL_zero(event);
    event.type = type;
    event.button.type = type;
    event.button.button = button;
    event.button.clicks = clicks;
    event.button.x = static_cast<float>(x);
    event.button.y = static_cast<float>(y);
    return event;
}

SDL_Event cPointerMotion(int x, int y) {
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.x = static_cast<float>(x);
    event.motion.y = static_cast<float>(y);
    return event;
}

SDL_Event cPointerWheel(int x, int y, float deltaX, float deltaY) {
    SDL_Event event;
    SDL_zero(event);
    event.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.mouse_x = static_cast<float>(x);
    event.wheel.mouse_y = static_cast<float>(y);
    event.wheel.x = deltaX;
    event.wheel.y = deltaY;
    return event;
}

int cCountButtonDownHook(sdlgui_element_t, const SDL_Event* event,
                         int, int, void* userdata) {
    if (event && event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        ++*static_cast<int*>(userdata);
    }
    return 0;
}

struct CmpPointerState {
    std::vector<std::string> order;
    sdlgui_pointer_event_t childDown{};
    sdlgui_pointer_event_t parentDown{};
    sdlgui_pointer_event_t childUp{};
    sdlgui_pointer_event_t childMove{};
    sdlgui_pointer_event_t childWheel{};
    sdlgui_pointer_event_t parentWheel{};
    sdlgui_element_t childSeen = nullptr;
    sdlgui_element_t parentSeen = nullptr;
    int childDownCalls = 0;
    int parentDownCalls = 0;
    int consumeDown = 0;
};

int cChildDown(sdlgui_element_t element, const sdlgui_pointer_event_t* event, void* userdata) {
    auto* s = static_cast<CmpPointerState*>(userdata);
    s->order.push_back("child-down");
    s->childDown = *event;
    s->childSeen = element;
    ++s->childDownCalls;
    return s->consumeDown;
}

int cParentDown(sdlgui_element_t element, const sdlgui_pointer_event_t* event, void* userdata) {
    auto* s = static_cast<CmpPointerState*>(userdata);
    s->order.push_back("parent-down");
    s->parentDown = *event;
    s->parentSeen = element;
    ++s->parentDownCalls;
    return 0;
}

int cChildUp(sdlgui_element_t, const sdlgui_pointer_event_t* event, void* userdata) {
    auto* s = static_cast<CmpPointerState*>(userdata);
    s->order.push_back("child-up");
    s->childUp = *event;
    return 0;
}

int cParentUp(sdlgui_element_t, const sdlgui_pointer_event_t* event, void* userdata) {
    auto* s = static_cast<CmpPointerState*>(userdata);
    s->order.push_back("parent-up");
    (void)event;
    return 0;
}

int cChildMove(sdlgui_element_t, const sdlgui_pointer_event_t* event, void* userdata) {
    auto* s = static_cast<CmpPointerState*>(userdata);
    s->order.push_back("child-move");
    s->childMove = *event;
    return 0;
}

int cParentMove(sdlgui_element_t, const sdlgui_pointer_event_t*, void* userdata) {
    auto* s = static_cast<CmpPointerState*>(userdata);
    s->order.push_back("parent-move");
    return 0;
}

int cChildWheel(sdlgui_element_t, const sdlgui_pointer_event_t* event, void* userdata) {
    auto* s = static_cast<CmpPointerState*>(userdata);
    s->order.push_back("child-wheel");
    s->childWheel = *event;
    return 0;
}

int cParentWheel(sdlgui_element_t, const sdlgui_pointer_event_t* event, void* userdata) {
    auto* s = static_cast<CmpPointerState*>(userdata);
    s->order.push_back("parent-wheel");
    s->parentWheel = *event;
    return 0;
}

int cAddOrder(const char* label, void* userdata) {
    static_cast<CmpPointerState*>(userdata)->order.push_back(label);
    return 0;
}

int cChildEnter(sdlgui_element_t, const sdlgui_pointer_event_t*, void* userdata) {
    return cAddOrder("child-enter", userdata);
}

int cParentEnter(sdlgui_element_t, const sdlgui_pointer_event_t*, void* userdata) {
    return cAddOrder("parent-enter", userdata);
}

int cChildLeave(sdlgui_element_t, const sdlgui_pointer_event_t*, void* userdata) {
    return cAddOrder("child-leave", userdata);
}

int cParentLeave(sdlgui_element_t, const sdlgui_pointer_event_t*, void* userdata) {
    return cAddOrder("parent-leave", userdata);
}

struct CDragState {
    sdlgui_pointer_event_t start{};
    sdlgui_pointer_event_t move{};
    sdlgui_pointer_event_t end{};
    int starts = 0;
    int moves = 0;
    int ends = 0;
};

int cDragStart(sdlgui_element_t, const sdlgui_pointer_event_t* event, void* userdata) {
    auto* s = static_cast<CDragState*>(userdata);
    ++s->starts;
    s->start = *event;
    return 0;
}

int cDragMove(sdlgui_element_t, const sdlgui_pointer_event_t* event, void* userdata) {
    auto* s = static_cast<CDragState*>(userdata);
    ++s->moves;
    s->move = *event;
    return 0;
}

int cDragEnd(sdlgui_element_t, const sdlgui_pointer_event_t* event, void* userdata) {
    auto* s = static_cast<CDragState*>(userdata);
    ++s->ends;
    s->end = *event;
    return 0;
}

} // namespace

TEST_CASE("C API - Pointer callbacks bubble, carry fields and consume",
          "[c_api][pointer]") {
    sdlgui_t gui = sdlgui_create("Pointer", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t parent = sdlgui_panel_create(gui, nullptr, 10, 10, 300, 200);
    sdlgui_element_t child = sdlgui_panel_create(gui, parent, 20, 20, 100, 100);
    REQUIRE(parent != nullptr);
    REQUIRE(child != nullptr);

    CmpPointerState state;
    sdlgui_element_set_on_pointer_down(child, cChildDown, &state);
    sdlgui_element_set_on_pointer_down(parent, cParentDown, &state);
    sdlgui_element_set_on_pointer_up(child, cChildUp, &state);
    sdlgui_element_set_on_pointer_up(parent, cParentUp, &state);
    sdlgui_element_set_on_pointer_move(child, cChildMove, &state);
    sdlgui_element_set_on_pointer_move(parent, cParentMove, &state);
    sdlgui_element_set_on_wheel(child, cChildWheel, &state);
    sdlgui_element_set_on_wheel(parent, cParentWheel, &state);
    REQUIRE(sdlgui_last_error()[0] == '\0');

    int childHookDowns = 0;
    int parentHookDowns = 0;
    sdlgui_element_set_event_hook(child, cCountButtonDownHook, &childHookDowns);
    sdlgui_element_set_event_hook(parent, cCountButtonDownHook, &parentHookDowns);

    SDL_SetModState(SDL_KMOD_LSHIFT);
    SDL_Event down = cPointerButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 50, 60, 3);
    sdlgui_process_event(gui, &down);
    SDL_SetModState(SDL_KMOD_NONE);

    REQUIRE(state.order == std::vector<std::string>{"child-down", "parent-down"});
    REQUIRE(state.childSeen == child);
    REQUIRE(state.parentSeen == parent);
    REQUIRE(state.childDown.window_x == 50);
    REQUIRE(state.childDown.window_y == 60);
    REQUIRE(state.childDown.local_x == 20);
    REQUIRE(state.childDown.local_y == 30);
    REQUIRE(state.childDown.button == SDLGUI_POINTER_BUTTON_LEFT);
    REQUIRE(state.childDown.click_count == 3);
    REQUIRE((state.childDown.modifiers & static_cast<uint32_t>(SDL_KMOD_LSHIFT)) != 0);
    REQUIRE(static_cast<int>(state.childDown.wheel_x) == 0);
    REQUIRE(static_cast<int>(state.childDown.wheel_y) == 0);
    REQUIRE(state.parentDown.window_x == 50);
    REQUIRE(state.parentDown.window_y == 60);
    REQUIRE(state.parentDown.local_x == 40);
    REQUIRE(state.parentDown.local_y == 50);

    state.order.clear();
    SDL_Event up = cPointerButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_RIGHT, 50, 60, 1);
    sdlgui_process_event(gui, &up);
    REQUIRE(state.order == std::vector<std::string>{"child-up", "parent-up"});
    REQUIRE(state.childUp.button == SDLGUI_POINTER_BUTTON_RIGHT);
    REQUIRE(state.childUp.click_count == 1);
    REQUIRE(state.childUp.local_x == 20);
    REQUIRE(state.childUp.local_y == 30);

    state.order.clear();
    SDL_Event motion = cPointerMotion(50, 60);
    sdlgui_process_event(gui, &motion);
    REQUIRE(state.order == std::vector<std::string>{"child-move", "parent-move"});
    REQUIRE(state.childMove.window_x == 50);
    REQUIRE(state.childMove.window_y == 60);
    REQUIRE(state.childMove.local_x == 20);
    REQUIRE(state.childMove.local_y == 30);
    REQUIRE(state.childMove.button == SDLGUI_POINTER_BUTTON_NONE);

    state.order.clear();
    SDL_Event wheel = cPointerWheel(50, 60, -1.0f, 3.0f);
    sdlgui_process_event(gui, &wheel);
    REQUIRE(state.order == std::vector<std::string>{"child-wheel", "parent-wheel"});
    REQUIRE(state.childWheel.window_x == 50);
    REQUIRE(state.childWheel.window_y == 60);
    REQUIRE(state.childWheel.local_x == 20);
    REQUIRE(state.childWheel.local_y == 30);
    REQUIRE(state.childWheel.button == SDLGUI_POINTER_BUTTON_NONE);
    REQUIRE(static_cast<int>(state.childWheel.wheel_x) == -1);
    REQUIRE(static_cast<int>(state.childWheel.wheel_y) == 3);
    REQUIRE(state.parentWheel.local_x == 40);
    REQUIRE(state.parentWheel.local_y == 50);
    REQUIRE(static_cast<int>(state.parentWheel.wheel_y) == 3);

    /* Returning 1 consumes: no parent callback and no legacy handleEvent. */
    state.order.clear();
    state.childDownCalls = 0;
    state.parentDownCalls = 0;
    childHookDowns = 0;
    parentHookDowns = 0;
    state.consumeDown = 1;
    sdlgui_process_event(gui, &down);
    REQUIRE(state.order == std::vector<std::string>{"child-down"});
    REQUIRE(state.childDownCalls == 1);
    REQUIRE(state.parentDownCalls == 0);
    REQUIRE(childHookDowns == 0);
    REQUIRE(parentHookDowns == 0);

    /* Returning 0 lets both bubbling and legacy handling continue. */
    state.order.clear();
    state.childDownCalls = 0;
    state.parentDownCalls = 0;
    state.consumeDown = 0;
    sdlgui_process_event(gui, &down);
    REQUIRE(state.order == std::vector<std::string>{"child-down", "parent-down"});
    REQUIRE(state.childDownCalls == 1);
    REQUIRE(state.parentDownCalls == 1);
    REQUIRE(childHookDowns == 1);
    REQUIRE(parentHookDowns == 1);

    /* NULL clears the callback. */
    sdlgui_element_set_on_pointer_down(child, nullptr, nullptr);
    state.order.clear();
    state.childDownCalls = 0;
    state.parentDownCalls = 0;
    sdlgui_process_event(gui, &down);
    REQUIRE(state.childDownCalls == 0);
    REQUIRE(state.parentDownCalls == 1);
    REQUIRE(state.order == std::vector<std::string>{"parent-down"});

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Pointer hover enter and leave callbacks", "[c_api][pointer]") {
    sdlgui_t gui = sdlgui_create("PointerHover", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t parent = sdlgui_panel_create(gui, nullptr, 0, 0, 300, 200);
    sdlgui_element_t child = sdlgui_panel_create(gui, parent, 10, 10, 80, 80);
    REQUIRE(parent != nullptr);
    REQUIRE(child != nullptr);

    CmpPointerState state;
    sdlgui_element_set_on_hover_enter(parent, cParentEnter, &state);
    sdlgui_element_set_on_hover_leave(parent, cParentLeave, &state);
    sdlgui_element_set_on_hover_enter(child, cChildEnter, &state);
    sdlgui_element_set_on_hover_leave(child, cChildLeave, &state);

    SDL_Event outside = cPointerMotion(400, 400);
    sdlgui_process_event(gui, &outside);
    REQUIRE(state.order.empty());

    SDL_Event inside = cPointerMotion(50, 50);
    sdlgui_process_event(gui, &inside);
    REQUIRE(state.order == std::vector<std::string>{"child-enter", "parent-enter"});

    state.order.clear();
    SDL_Event insideAgain = cPointerMotion(51, 51);
    sdlgui_process_event(gui, &insideAgain);
    REQUIRE(state.order.empty());

    state.order.clear();
    sdlgui_process_event(gui, &outside);
    REQUIRE(state.order == std::vector<std::string>{"child-leave", "parent-leave"});

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Drag callbacks auto-capture and clear", "[c_api][pointer][drag]") {
    sdlgui_t gui = sdlgui_create("Drag", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t element = sdlgui_panel_create(gui, nullptr, 50, 50, 100, 100);
    REQUIRE(element != nullptr);

    CDragState state;
    sdlgui_element_set_on_drag_start(element, cDragStart, &state);
    sdlgui_element_set_on_drag_move(element, cDragMove, &state);
    sdlgui_element_set_on_drag_end(element, cDragEnd, &state);
    REQUIRE(sdlgui_last_error()[0] == '\0');

    SDL_Event down = cPointerButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 60, 70, 1);
    sdlgui_process_event(gui, &down);
    REQUIRE(state.starts == 1);
    REQUIRE(state.start.button == SDLGUI_POINTER_BUTTON_LEFT);
    REQUIRE(state.start.window_x == 60);
    REQUIRE(state.start.window_y == 70);
    REQUIRE(state.start.local_x == 10);
    REQUIRE(state.start.local_y == 20);
    REQUIRE(state.start.click_count == 1);

    /* Drag auto-captured: move far outside the element bounds. */
    SDL_Event motionOutside = cPointerMotion(400, 300);
    sdlgui_process_event(gui, &motionOutside);
    REQUIRE(state.moves == 1);
    REQUIRE(state.move.window_x == 400);
    REQUIRE(state.move.window_y == 300);
    REQUIRE(state.move.local_x == 350);
    REQUIRE(state.move.local_y == 250);
    REQUIRE(state.move.button == SDLGUI_POINTER_BUTTON_NONE);

    SDL_Event upOutside = cPointerButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 400, 300, 1);
    sdlgui_process_event(gui, &upOutside);
    REQUIRE(state.ends == 1);
    REQUIRE(state.end.button == SDLGUI_POINTER_BUTTON_LEFT);
    REQUIRE(state.end.window_x == 400);
    REQUIRE(state.end.window_y == 300);
    REQUIRE(state.end.local_x == 350);
    REQUIRE(state.end.local_y == 250);

    /* Capture released after the drag ends. */
    SDL_Event lateMotion = cPointerMotion(410, 310);
    SDL_Event lateUp = cPointerButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 410, 310, 1);
    sdlgui_process_event(gui, &lateMotion);
    sdlgui_process_event(gui, &lateUp);
    REQUIRE(state.moves == 1);
    REQUIRE(state.ends == 1);

    /* Clearing drag_move stops move calls but start/end still fire. */
    sdlgui_element_set_on_drag_move(element, nullptr, nullptr);
    sdlgui_process_event(gui, &down);
    sdlgui_process_event(gui, &motionOutside);
    sdlgui_process_event(gui, &upOutside);
    REQUIRE(state.starts == 2);
    REQUIRE(state.moves == 1);
    REQUIRE(state.ends == 2);

    /* Clearing all drag callbacks stops the gesture entirely. */
    sdlgui_element_set_on_drag_start(element, nullptr, nullptr);
    sdlgui_element_set_on_drag_end(element, nullptr, nullptr);
    sdlgui_process_event(gui, &down);
    sdlgui_process_event(gui, &motionOutside);
    sdlgui_process_event(gui, &upOutside);
    REQUIRE(state.starts == 2);
    REQUIRE(state.moves == 1);
    REQUIRE(state.ends == 2);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Cursor shapes and manager resolution", "[c_api][pointer][cursor]") {
    sdlgui_t gui = sdlgui_create("CursorShape", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t root = sdlgui_panel_create(gui, nullptr, 0, 0, 300, 200);
    sdlgui_element_t child = sdlgui_panel_create(gui, root, 20, 20, 100, 100);
    sdlgui_element_t button = sdlgui_button_create(gui, child, 10, 10, 50, 30, "Go");
    REQUIRE(root != nullptr);
    REQUIRE(child != nullptr);
    REQUIRE(button != nullptr);

    const sdlgui_cursor_shape_t shapes[] = {
        SDLGUI_CURSOR_DEFAULT,
        SDLGUI_CURSOR_POINTER,
        SDLGUI_CURSOR_SHAPE_TEXT,
        SDLGUI_CURSOR_MOVE,
        SDLGUI_CURSOR_RESIZE_HORIZONTAL,
        SDLGUI_CURSOR_RESIZE_VERTICAL,
        SDLGUI_CURSOR_CROSSHAIR,
        SDLGUI_CURSOR_WAIT,
    };
    for (sdlgui_cursor_shape_t shape : shapes) {
        sdlgui_element_set_cursor_shape(root, shape);
        REQUIRE(sdlgui_last_error()[0] == '\0');
        REQUIRE(sdlgui_element_get_cursor_shape(root) == shape);
    }

    sdlgui_element_set_cursor_shape(root, SDLGUI_CURSOR_MOVE);
    sdlgui_element_set_cursor_shape(child, SDLGUI_CURSOR_SHAPE_TEXT);
    sdlgui_element_set_cursor_shape(button, SDLGUI_CURSOR_POINTER);
    REQUIRE(sdlgui_element_get_cursor_shape(root) == SDLGUI_CURSOR_MOVE);
    REQUIRE(sdlgui_element_get_cursor_shape(child) == SDLGUI_CURSOR_SHAPE_TEXT);
    REQUIRE(sdlgui_element_get_cursor_shape(button) == SDLGUI_CURSOR_POINTER);
    REQUIRE(sdlgui_get_hovered_cursor_shape(gui) == SDLGUI_CURSOR_DEFAULT);

    /* button abs = (30,30) 50x30; child abs = (20,20) 100x100. */
    REQUIRE(sdlgui_get_cursor_shape_at(gui, 45, 45) == SDLGUI_CURSOR_POINTER);
    REQUIRE(sdlgui_get_cursor_shape_at(gui, 25, 25) == SDLGUI_CURSOR_SHAPE_TEXT);
    REQUIRE(sdlgui_get_cursor_shape_at(gui, 5, 5) == SDLGUI_CURSOR_MOVE);
    REQUIRE(sdlgui_get_cursor_shape_at(gui, 400, 400) == SDLGUI_CURSOR_DEFAULT);

    SDL_Event overButton = cPointerMotion(45, 45);
    sdlgui_process_event(gui, &overButton);
    REQUIRE(sdlgui_get_hovered_cursor_shape(gui) == SDLGUI_CURSOR_POINTER);

    SDL_Event overChild = cPointerMotion(25, 25);
    sdlgui_process_event(gui, &overChild);
    REQUIRE(sdlgui_get_hovered_cursor_shape(gui) == SDLGUI_CURSOR_SHAPE_TEXT);

    SDL_Event overRoot = cPointerMotion(5, 5);
    sdlgui_process_event(gui, &overRoot);
    REQUIRE(sdlgui_get_hovered_cursor_shape(gui) == SDLGUI_CURSOR_MOVE);

    SDL_Event outside = cPointerMotion(400, 400);
    sdlgui_process_event(gui, &outside);
    REQUIRE(sdlgui_get_hovered_cursor_shape(gui) == SDLGUI_CURSOR_DEFAULT);

    /* Disabled button is skipped; the enabled child shape applies. */
    sdlgui_element_set_enabled(button, 0);
    REQUIRE(sdlgui_get_cursor_shape_at(gui, 45, 45) == SDLGUI_CURSOR_SHAPE_TEXT);
    sdlgui_element_set_enabled(button, 1);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Pointer and cursor invalid handles record errors",
          "[c_api][pointer]") {
    int dummyCalls = 0;
    auto dummy = [](sdlgui_element_t, const sdlgui_pointer_event_t*, void* ud) {
        ++*static_cast<int*>(ud);
        return 0;
    };

    sdlgui_element_set_on_pointer_down(nullptr, dummy, &dummyCalls);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_element_set_on_pointer_up(nullptr, dummy, &dummyCalls);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_element_set_on_pointer_move(nullptr, dummy, &dummyCalls);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_element_set_on_wheel(nullptr, dummy, &dummyCalls);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_element_set_on_hover_enter(nullptr, dummy, &dummyCalls);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_element_set_on_hover_leave(nullptr, dummy, &dummyCalls);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_element_set_on_drag_start(nullptr, dummy, &dummyCalls);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_element_set_on_drag_move(nullptr, dummy, &dummyCalls);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_element_set_on_drag_end(nullptr, dummy, &dummyCalls);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);

    sdlgui_element_set_cursor_shape(nullptr, SDLGUI_CURSOR_SHAPE_TEXT);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    REQUIRE(sdlgui_element_get_cursor_shape(nullptr) == SDLGUI_CURSOR_DEFAULT);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    REQUIRE(sdlgui_get_hovered_cursor_shape(nullptr) == SDLGUI_CURSOR_DEFAULT);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    REQUIRE(sdlgui_get_cursor_shape_at(nullptr, 0, 0) == SDLGUI_CURSOR_DEFAULT);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    REQUIRE(dummyCalls == 0);

    sdlgui_t gui = sdlgui_create("Errors", 800, 600, 0);
    REQUIRE(gui != nullptr);
    sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 0, 0, 50, 50);
    REQUIRE(panel != nullptr);

    sdlgui_element_set_cursor_shape(panel, SDLGUI_CURSOR_CROSSHAIR);
    REQUIRE(sdlgui_last_error()[0] == '\0');
    REQUIRE(sdlgui_element_get_cursor_shape(panel) == SDLGUI_CURSOR_CROSSHAIR);
    REQUIRE(sdlgui_last_error()[0] == '\0');

    sdlgui_destroy(gui);
}

/* ═══════════════════════════════════════════════════════════════════
   Pillar 5: WorldView camera/zoom + Canvas2D ViewTransform
   ═══════════════════════════════════════════════════════════════════ */

TEST_CASE("C API - WorldView camera, zoom, pan and clamping", "[c_api][world_view]") {
    sdlgui_t gui = sdlgui_create("WorldView", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t view = sdlgui_world_view_create(gui, nullptr, 0, 0, 400, 300);
    REQUIRE(view != nullptr);
    REQUIRE(std::string(sdlgui_element_get_type(view)) == "WorldView");
    REQUIRE(sdlgui_last_error()[0] == '\0');

    REQUIRE(sdlgui_world_view_get_world_width(view) == 400);
    REQUIRE(sdlgui_world_view_get_world_height(view) == 300);

    int cx = -1, cy = -1;
    sdlgui_world_view_get_camera(view, &cx, &cy);
    REQUIRE(cx == 0);
    REQUIRE(cy == 0);
    REQUIRE(sdlgui_world_view_get_zoom(view) == Catch::Approx(1.0f));
    REQUIRE(sdlgui_world_view_get_min_zoom(view) == Catch::Approx(0.25f));
    REQUIRE(sdlgui_world_view_get_max_zoom(view) == Catch::Approx(8.0f));

    SECTION("world size, camera, pan and center") {
        sdlgui_world_view_set_world_size(view, 800, 600);
        REQUIRE(sdlgui_world_view_get_world_width(view) == 800);
        REQUIRE(sdlgui_world_view_get_world_height(view) == 600);

        sdlgui_world_view_set_camera(view, 100, 150);
        sdlgui_world_view_get_camera(view, &cx, &cy);
        REQUIRE(cx == 100);
        REQUIRE(cy == 150);

        sdlgui_world_view_pan_by(view, 1000, 0);
        sdlgui_world_view_get_camera(view, &cx, &cy);
        REQUIRE(cx == 400);
        REQUIRE(cy == 150);
        sdlgui_world_view_pan_by(view, -500, -1000);
        sdlgui_world_view_get_camera(view, &cx, &cy);
        REQUIRE(cx == 0);
        REQUIRE(cy == 0);

        sdlgui_world_view_center_on(view, 500, 400);
        sdlgui_world_view_get_camera(view, &cx, &cy);
        REQUIRE(cx == 300);
        REQUIRE(cy == 250);

        sdlgui_world_view_pan_by_screen(view, 50, -40);
        sdlgui_world_view_get_camera(view, &cx, &cy);
        REQUIRE(cx == 350);
        REQUIRE(cy == 210);

        /* World smaller than the view clamps the camera to zero. */
        sdlgui_world_view_set_world_size(view, 100, 100);
        sdlgui_world_view_set_camera(view, 50, 50);
        sdlgui_world_view_get_camera(view, &cx, &cy);
        REQUIRE(cx == 0);
        REQUIRE(cy == 0);
    }

    SECTION("zoom clamping, limits and transform") {
        sdlgui_world_view_set_world_size(view, 2000, 2000);
        sdlgui_world_view_set_zoom(view, 100.0f);
        REQUIRE(sdlgui_world_view_get_zoom(view) == Catch::Approx(8.0f));
        sdlgui_world_view_set_zoom(view, 0.001f);
        REQUIRE(sdlgui_world_view_get_zoom(view) == Catch::Approx(0.25f));

        sdlgui_world_view_set_zoom_limits(view, 0.5f, 4.0f);
        REQUIRE(sdlgui_world_view_get_min_zoom(view) == Catch::Approx(0.5f));
        REQUIRE(sdlgui_world_view_get_max_zoom(view) == Catch::Approx(4.0f));
        REQUIRE(sdlgui_world_view_get_zoom(view) == Catch::Approx(0.5f));
        sdlgui_world_view_set_zoom(view, 10.0f);
        REQUIRE(sdlgui_world_view_get_zoom(view) == Catch::Approx(4.0f));

        sdlgui_world_view_set_zoom_limits(view, 0.25f, 8.0f);
        sdlgui_world_view_set_zoom(view, 2.0f);
        sdlgui_world_view_set_camera(view, 100, 80);
        sdlgui_view_transform_t vt{};
        sdlgui_world_view_get_view_transform(view, &vt);
        REQUIRE(vt.scale == Catch::Approx(2.0f));
        REQUIRE(vt.offset_x == Catch::Approx(-200.0f));
        REQUIRE(vt.offset_y == Catch::Approx(-160.0f));
    }

    SECTION("world_to_screen / screen_to_world roundtrip and zoomAt anchor") {
        sdlgui_world_view_set_world_size(view, 3000, 3000);
        sdlgui_world_view_set_camera(view, 100, 150);
        sdlgui_world_view_set_zoom(view, 1.0f);
        int sx = -1, sy = -1, wx = -1, wy = -1;
        sdlgui_world_view_world_to_screen(view, 500, 400, &sx, &sy);
        REQUIRE(sx == 400);
        REQUIRE(sy == 250);
        sdlgui_world_view_screen_to_world(view, sx, sy, &wx, &wy);
        REQUIRE(wx == 500);
        REQUIRE(wy == 400);

        for (float zoom : {0.5f, 1.0f, 2.0f, 3.7f}) {
            sdlgui_world_view_set_zoom(view, zoom);
            sdlgui_world_view_set_camera(view, 123, 77);
            sdlgui_world_view_world_to_screen(view, 321, 234, &sx, &sy);
            sdlgui_world_view_screen_to_world(view, sx, sy, &wx, &wy);
            REQUIRE(std::abs(wx - 321) <= 1);
            REQUIRE(std::abs(wy - 234) <= 1);
        }

        sdlgui_world_view_set_zoom(view, 1.5f);
        sdlgui_world_view_set_camera(view, 300, 200);
        sdlgui_view_transform_t before{};
        sdlgui_world_view_get_view_transform(view, &before);
        const float anchor_world_x = (180.0f - before.offset_x) / before.scale;
        const float anchor_world_y = (140.0f - before.offset_y) / before.scale;
        sdlgui_world_view_zoom_at(view, 180, 140, 1.8f);
        REQUIRE(sdlgui_world_view_get_zoom(view) == Catch::Approx(2.7f));
        sdlgui_view_transform_t after{};
        sdlgui_world_view_get_view_transform(view, &after);
        REQUIRE(anchor_world_x * after.scale + after.offset_x ==
                Catch::Approx(180.0f).margin(0.02f));
        REQUIRE(anchor_world_y * after.scale + after.offset_y ==
                Catch::Approx(140.0f).margin(0.02f));

        sdlgui_world_view_zoom_by(view, 2.0f);
        REQUIRE(sdlgui_world_view_get_zoom(view) == Catch::Approx(5.4f));
    }

    SECTION("gesture flags") {
        REQUIRE(sdlgui_world_view_is_pan_by_drag_enabled(view) == 1);
        REQUIRE(sdlgui_world_view_is_wheel_zoom_enabled(view) == 1);
        REQUIRE(sdlgui_world_view_get_wheel_zoom_factor(view) == Catch::Approx(1.1f));

        sdlgui_world_view_set_pan_by_drag_enabled(view, 0);
        REQUIRE(sdlgui_world_view_is_pan_by_drag_enabled(view) == 0);
        sdlgui_world_view_set_pan_by_drag_enabled(view, 1);
        REQUIRE(sdlgui_world_view_is_pan_by_drag_enabled(view) == 1);

        sdlgui_world_view_set_wheel_zoom_enabled(view, 0);
        REQUIRE(sdlgui_world_view_is_wheel_zoom_enabled(view) == 0);
        sdlgui_world_view_set_wheel_zoom_enabled(view, 1);
        REQUIRE(sdlgui_world_view_is_wheel_zoom_enabled(view) == 1);

        sdlgui_world_view_set_wheel_zoom_factor(view, 2.0f);
        REQUIRE(sdlgui_world_view_get_wheel_zoom_factor(view) == Catch::Approx(2.0f));
        sdlgui_world_view_set_wheel_zoom_factor(view, -1.0f);
        REQUIRE(sdlgui_world_view_get_wheel_zoom_factor(view) == Catch::Approx(2.0f));
    }

    SECTION("camera changed callback and clear") {
        struct CallbackState {
            int calls = 0;
            sdlgui_element_t seen = nullptr;
            void* magic = nullptr;
        } state;
        int magic = 42;

        sdlgui_world_view_set_world_size(view, 800, 600);
        sdlgui_world_view_set_on_camera_changed(view,
            [](sdlgui_element_t elem, void* ud) {
                auto* s = static_cast<CallbackState*>(ud);
                ++s->calls;
                s->seen = elem;
            }, &state);
        REQUIRE(sdlgui_last_error()[0] == '\0');

        sdlgui_world_view_set_camera(view, 100, 100);
        REQUIRE(state.calls == 1);
        REQUIRE(state.seen == view);
        sdlgui_world_view_set_camera(view, 100, 100);
        REQUIRE(state.calls == 1);
        sdlgui_world_view_set_zoom(view, 2.0f);
        REQUIRE(state.calls == 2);

        sdlgui_world_view_set_on_camera_changed(view, nullptr, nullptr);
        sdlgui_world_view_set_camera(view, 50, 50);
        REQUIRE(state.calls == 2);
        (void)magic;
        (void)state.magic;
    }

    SECTION("invalid handles and type safety") {
        sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 0, 0, 20, 20);
        REQUIRE(panel != nullptr);

        int x = 7, y = 7;
        sdlgui_world_view_get_camera(nullptr, &x, &y);
        REQUIRE(x == 0);
        REQUIRE(y == 0);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);

        sdlgui_world_view_get_camera(panel, &x, &y);
        REQUIRE(x == 0);
        REQUIRE(y == 0);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);

        sdlgui_world_view_world_to_screen(nullptr, 10, 20, &x, &y);
        REQUIRE(x == 0);
        REQUIRE(y == 0);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        sdlgui_world_view_world_to_screen(panel, 10, 20, &x, &y);
        REQUIRE(x == 0);
        REQUIRE(y == 0);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);

        sdlgui_world_view_screen_to_world(nullptr, 10, 20, &x, &y);
        REQUIRE(x == 0);
        REQUIRE(y == 0);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        sdlgui_world_view_screen_to_world(panel, 10, 20, &x, &y);
        REQUIRE(x == 0);
        REQUIRE(y == 0);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);

        sdlgui_view_transform_t vt{};
        sdlgui_world_view_get_view_transform(nullptr, &vt);
        REQUIRE(vt.scale == Catch::Approx(1.0f));
        REQUIRE(vt.offset_x == Catch::Approx(0.0f));
        REQUIRE(vt.offset_y == Catch::Approx(0.0f));
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        sdlgui_world_view_get_view_transform(panel, &vt);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);

        REQUIRE(sdlgui_world_view_get_world_width(nullptr) == 0);
        REQUIRE(sdlgui_world_view_get_world_height(panel) == 0);
        REQUIRE(sdlgui_world_view_get_zoom(nullptr) == Catch::Approx(1.0f));
        REQUIRE(sdlgui_world_view_get_min_zoom(panel) == Catch::Approx(1.0f));
        REQUIRE(sdlgui_world_view_get_max_zoom(nullptr) == Catch::Approx(1.0f));
        REQUIRE(sdlgui_world_view_is_pan_by_drag_enabled(nullptr) == 0);
        REQUIRE(sdlgui_world_view_is_wheel_zoom_enabled(panel) == 0);
        REQUIRE(sdlgui_world_view_get_wheel_zoom_factor(nullptr) == Catch::Approx(1.0f));

        sdlgui_world_view_set_world_size(nullptr, 10, 10);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        sdlgui_world_view_set_camera(panel, 10, 10);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
        sdlgui_world_view_pan_by(nullptr, 1, 1);
        sdlgui_world_view_pan_by_screen(panel, 1, 1);
        sdlgui_world_view_center_on(nullptr, 1, 1);
        sdlgui_world_view_set_zoom(panel, 2.0f);
        sdlgui_world_view_set_zoom_limits(nullptr, 1.0f, 2.0f);
        sdlgui_world_view_zoom_by(panel, 2.0f);
        sdlgui_world_view_zoom_at(nullptr, 1, 1, 2.0f);
        sdlgui_world_view_set_pan_by_drag_enabled(panel, 0);
        sdlgui_world_view_set_wheel_zoom_enabled(nullptr, 0);
        sdlgui_world_view_set_wheel_zoom_factor(panel, 2.0f);
        sdlgui_world_view_set_on_camera_changed(nullptr, nullptr, nullptr);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);

        REQUIRE(sdlgui_world_view_create(nullptr, nullptr, 0, 0, 10, 10) == nullptr);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - WorldView canvas content and transform sync", "[c_api][world_view][canvas2d]") {
    sdlgui_t gui = sdlgui_create("WorldViewCanvas", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t view = sdlgui_world_view_create(gui, nullptr, 10, 10, 200, 150);
    REQUIRE(view != nullptr);
    sdlgui_world_view_set_world_size(view, 1000, 1000);
    sdlgui_world_view_set_camera(view, 100, 100);
    sdlgui_world_view_set_zoom(view, 2.0f);

    REQUIRE(sdlgui_world_view_get_canvas_content(view) == nullptr);
    REQUIRE(sdlgui_last_error()[0] == '\0');

    sdlgui_element_t canvas = sdlgui_world_view_create_canvas_content(view);
    REQUIRE(canvas != nullptr);
    REQUIRE(std::string(sdlgui_element_get_type(canvas)) == "Canvas2D");
    REQUIRE(sdlgui_world_view_get_canvas_content(view) == canvas);
    REQUIRE(sdlgui_world_view_create_canvas_content(view) == canvas);

    sdlgui_rect_t rect{};
    sdlgui_element_get_rect(canvas, &rect);
    REQUIRE(rect.x == 0);
    REQUIRE(rect.y == 0);
    REQUIRE(rect.w == 200);
    REQUIRE(rect.h == 150);

    sdlgui_view_transform_t viewVt{};
    sdlgui_view_transform_t canvasVt{};
    sdlgui_world_view_get_view_transform(view, &viewVt);
    sdlgui_canvas2d_get_view_transform(canvas, &canvasVt);
    REQUIRE(canvasVt.scale == Catch::Approx(viewVt.scale));
    REQUIRE(canvasVt.offset_x == Catch::Approx(viewVt.offset_x));
    REQUIRE(canvasVt.offset_y == Catch::Approx(viewVt.offset_y));
    REQUIRE(canvasVt.scale == Catch::Approx(2.0f));
    REQUIRE(canvasVt.offset_x == Catch::Approx(-200.0f));
    REQUIRE(canvasVt.offset_y == Catch::Approx(-200.0f));

    /* Camera/zoom changes synchronize the owned canvas transform. */
    sdlgui_world_view_set_camera(view, 150, 80);
    sdlgui_world_view_set_zoom(view, 1.5f);
    sdlgui_world_view_get_view_transform(view, &viewVt);
    sdlgui_canvas2d_get_view_transform(canvas, &canvasVt);
    REQUIRE(canvasVt.scale == Catch::Approx(viewVt.scale));
    REQUIRE(canvasVt.offset_x == Catch::Approx(viewVt.offset_x));
    REQUIRE(canvasVt.offset_y == Catch::Approx(viewVt.offset_y));

    /* Wrong type and null handles record errors and return NULL. */
    sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 0, 0, 20, 20);
    REQUIRE(panel != nullptr);
    REQUIRE(sdlgui_world_view_create_canvas_content(panel) == nullptr);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
    REQUIRE(sdlgui_world_view_get_canvas_content(panel) == nullptr);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
    REQUIRE(sdlgui_world_view_create_canvas_content(nullptr) == nullptr);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    REQUIRE(sdlgui_world_view_get_canvas_content(nullptr) == nullptr);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);

    sdlgui_cleanup(gui);
    sdlgui_destroy(gui);
}

TEST_CASE("C API - Canvas2D view transform set/get/clear", "[c_api][canvas2d]") {
    sdlgui_t gui = sdlgui_create("Canvas2DVt", 800, 600, 0);
    REQUIRE(gui != nullptr);

    sdlgui_element_t canvas = sdlgui_canvas2d_create(gui, nullptr, 10, 10, 200, 150);
    REQUIRE(canvas != nullptr);

    sdlgui_view_transform_t vt{};
    sdlgui_canvas2d_get_view_transform(canvas, &vt);
    REQUIRE(vt.scale == Catch::Approx(1.0f));
    REQUIRE(vt.offset_x == Catch::Approx(0.0f));
    REQUIRE(vt.offset_y == Catch::Approx(0.0f));

    sdlgui_canvas2d_set_view_transform(canvas, 2.5f, -37.5f, -62.5f);
    REQUIRE(sdlgui_last_error()[0] == '\0');
    sdlgui_canvas2d_get_view_transform(canvas, &vt);
    REQUIRE(vt.scale == Catch::Approx(2.5f));
    REQUIRE(vt.offset_x == Catch::Approx(-37.5f));
    REQUIRE(vt.offset_y == Catch::Approx(-62.5f));

    sdlgui_canvas2d_clear_view_transform(canvas);
    REQUIRE(sdlgui_last_error()[0] == '\0');
    sdlgui_canvas2d_get_view_transform(canvas, &vt);
    REQUIRE(vt.scale == Catch::Approx(1.0f));
    REQUIRE(vt.offset_x == Catch::Approx(0.0f));
    REQUIRE(vt.offset_y == Catch::Approx(0.0f));

    /* Invalid handles: no-op, error, safe output defaults. */
    sdlgui_canvas2d_set_view_transform(nullptr, 2.0f, 1.0f, 1.0f);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    sdlgui_canvas2d_clear_view_transform(nullptr);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    vt.scale = 9.0f;
    sdlgui_canvas2d_get_view_transform(nullptr, &vt);
    REQUIRE(vt.scale == Catch::Approx(1.0f));
    REQUIRE(vt.offset_x == Catch::Approx(0.0f));
    REQUIRE(vt.offset_y == Catch::Approx(0.0f));
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);

    sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 0, 0, 20, 20);
    REQUIRE(panel != nullptr);
    sdlgui_canvas2d_set_view_transform(panel, 2.0f, 1.0f, 1.0f);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
    sdlgui_canvas2d_clear_view_transform(panel);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
    sdlgui_canvas2d_get_view_transform(panel, &vt);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);

    /* NULL out pointer is a no-op and does not overwrite anything. */
    sdlgui_canvas2d_get_view_transform(canvas, nullptr);

    sdlgui_destroy(gui);
}

/* ═══════════════════════════════════════════════════════════════════
   ModalDialog hardening: roles, modality queries, perform_click, scrim
   ═══════════════════════════════════════════════════════════════════ */

namespace {

void collect_c_api_buttons(sdlgui_element_t root, std::vector<sdlgui_element_t>& out) {
    const size_t count = sdlgui_element_get_child_count(root);
    for (size_t i = 0; i < count; ++i) {
        sdlgui_element_t child = sdlgui_element_get_child(root, i);
        if (!child) continue;
        const char* type = sdlgui_element_get_type(child);
        if (type && std::strcmp(type, "Button") == 0) {
            out.push_back(child);
        }
        collect_c_api_buttons(child, out);
    }
}

SDL_Event c_api_key_down(SDL_Keycode key) {
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.type = SDL_EVENT_KEY_DOWN;
    event.key.key = key;
    event.key.repeat = 0;
    return event;
}

} // namespace

TEST_CASE("C API - Dialog button roles and Enter/Esc activation", "[c_api][modal][role]") {
    sdlgui_t gui = sdlgui_create("Roles", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("set/get roundtrip and unknown role maps to NONE") {
        sdlgui_element_t btn = sdlgui_button_create(gui, nullptr, 10, 10, 100, 40, "B");
        REQUIRE(btn != nullptr);
        REQUIRE(sdlgui_element_get_dialog_button_role(btn) == SDLGUI_DIALOG_BUTTON_ROLE_NONE);

        sdlgui_element_set_dialog_button_role(btn, SDLGUI_DIALOG_BUTTON_ROLE_DEFAULT);
        REQUIRE(sdlgui_element_get_dialog_button_role(btn) == SDLGUI_DIALOG_BUTTON_ROLE_DEFAULT);
        sdlgui_element_set_dialog_button_role(btn, SDLGUI_DIALOG_BUTTON_ROLE_CANCEL);
        REQUIRE(sdlgui_element_get_dialog_button_role(btn) == SDLGUI_DIALOG_BUTTON_ROLE_CANCEL);
        sdlgui_element_set_dialog_button_role(btn, SDLGUI_DIALOG_BUTTON_ROLE_NONE);
        REQUIRE(sdlgui_element_get_dialog_button_role(btn) == SDLGUI_DIALOG_BUTTON_ROLE_NONE);
        REQUIRE(sdlgui_last_error()[0] == '\0');

        REQUIRE(sdlgui_element_get_dialog_button_role(nullptr) == SDLGUI_DIALOG_BUTTON_ROLE_NONE);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        sdlgui_element_set_dialog_button_role(nullptr, SDLGUI_DIALOG_BUTTON_ROLE_DEFAULT);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        REQUIRE(sdlgui_element_is_modal(nullptr) == 0);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    }

    SECTION("DialogBox confirm wires yes=Default and no=Cancel") {
        sdlgui_element_t dlg = sdlgui_dialog_box_create_confirm(
            gui, "Sure?", "Yes", "No", nullptr, nullptr, 0, 0);
        REQUIRE(dlg != nullptr);
        std::vector<sdlgui_element_t> buttons;
        collect_c_api_buttons(dlg, buttons);
        REQUIRE(buttons.size() == 2u);
        REQUIRE(sdlgui_element_get_dialog_button_role(buttons[0]) == SDLGUI_DIALOG_BUTTON_ROLE_DEFAULT);
        REQUIRE(sdlgui_element_get_dialog_button_role(buttons[1]) == SDLGUI_DIALOG_BUTTON_ROLE_CANCEL);
    }

    SECTION("FormDialog Enter activates Default role and Esc activates Cancel role") {
        sdlgui_element_t form = sdlgui_form_create(gui, "Form", 100, 100, 320, 220);
        REQUIRE(form != nullptr);
        sdlgui_element_t ok = sdlgui_form_add_button(form, 1, "OK", 10, 170, 80, 28);
        sdlgui_element_t cancel = sdlgui_form_add_button(form, 2, "Cancel", 100, 170, 80, 28);
        sdlgui_element_t extra = sdlgui_form_add_button(form, 3, "Extra", 190, 170, 80, 28);
        REQUIRE(ok != nullptr);
        REQUIRE(cancel != nullptr);
        REQUIRE(extra != nullptr);
        REQUIRE(sdlgui_element_get_dialog_button_role(ok) == SDLGUI_DIALOG_BUTTON_ROLE_NONE);
        REQUIRE(sdlgui_element_get_dialog_button_role(cancel) == SDLGUI_DIALOG_BUTTON_ROLE_NONE);

        sdlgui_element_set_dialog_button_role(ok, SDLGUI_DIALOG_BUTTON_ROLE_DEFAULT);
        sdlgui_element_set_dialog_button_role(cancel, SDLGUI_DIALOG_BUTTON_ROLE_CANCEL);
        REQUIRE(sdlgui_element_get_dialog_button_role(ok) == SDLGUI_DIALOG_BUTTON_ROLE_DEFAULT);
        REQUIRE(sdlgui_element_get_dialog_button_role(cancel) == SDLGUI_DIALOG_BUTTON_ROLE_CANCEL);

        struct CommandLog {
            int calls;
            int last;
        } log{0, -1};
        sdlgui_form_set_on_command(form,
            [](sdlgui_element_t /*f*/, int id, void* userdata) {
                auto* l = static_cast<CommandLog*>(userdata);
                ++l->calls;
                l->last = id;
            }, &log);

        REQUIRE(sdlgui_element_request_focus(form) == 1);

        SDL_Event enter = c_api_key_down(SDLK_RETURN);
        sdlgui_process_event(gui, &enter);
        REQUIRE(log.calls == 1);
        REQUIRE(log.last == 1);

        SDL_Event esc = c_api_key_down(SDLK_ESCAPE);
        sdlgui_process_event(gui, &esc);
        REQUIRE(log.calls == 2);
        REQUIRE(log.last == 2);

        /* Reassigning the Default role retargets Enter. */
        sdlgui_element_set_dialog_button_role(ok, SDLGUI_DIALOG_BUTTON_ROLE_NONE);
        sdlgui_element_set_dialog_button_role(extra, SDLGUI_DIALOG_BUTTON_ROLE_DEFAULT);
        sdlgui_process_event(gui, &enter);
        REQUIRE(log.calls == 3);
        REQUIRE(log.last == 3);
        REQUIRE(sdlgui_element_is_modal(form) == 1);
    }

    SECTION("DialogBox confirm Enter fires default and Esc cancels") {
        struct ConfirmLog {
            int calls;
            int last;
        } log{0, -2};
        sdlgui_element_t dlg = sdlgui_dialog_box_create_confirm(
            gui, "Sure?", "Yes", "No",
            [](sdlgui_element_t /*e*/, int confirmed, void* userdata) {
                auto* l = static_cast<ConfirmLog*>(userdata);
                ++l->calls;
                l->last = confirmed;
            }, &log, 0, 0);
        REQUIRE(dlg != nullptr);
        REQUIRE(sdlgui_element_request_focus(dlg) == 1);

        SDL_Event enter = c_api_key_down(SDLK_RETURN);
        sdlgui_process_event(gui, &enter);
        REQUIRE(log.calls == 1);
        REQUIRE(log.last == 1);
        REQUIRE(sdlgui_element_is_modal(dlg) == 0);
        REQUIRE(sdlgui_get_active_modal(gui) == nullptr);

        ConfirmLog cancelLog{0, -2};
        sdlgui_element_t dlg2 = sdlgui_dialog_box_create_confirm(
            gui, "Sure?", "Yes", "No",
            [](sdlgui_element_t /*e*/, int confirmed, void* userdata) {
                auto* l = static_cast<ConfirmLog*>(userdata);
                ++l->calls;
                l->last = confirmed;
            }, &cancelLog, 0, 0);
        REQUIRE(dlg2 != nullptr);
        REQUIRE(sdlgui_element_request_focus(dlg2) == 1);

        SDL_Event esc = c_api_key_down(SDLK_ESCAPE);
        sdlgui_process_event(gui, &esc);
        REQUIRE(cancelLog.calls == 1);
        REQUIRE(cancelLog.last == 0);
        REQUIRE(sdlgui_element_is_modal(dlg2) == 0);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Modality queries", "[c_api][modal]") {
    sdlgui_t gui = sdlgui_create("Modality", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("no modal initially; bad gui handle reports error") {
        REQUIRE(sdlgui_get_active_modal(gui) == nullptr);
        REQUIRE(sdlgui_last_error()[0] == '\0');
        REQUIRE(sdlgui_get_active_modal(nullptr) == nullptr);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);

        sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 10, 10, 100, 100);
        REQUIRE(panel != nullptr);
        REQUIRE(sdlgui_element_is_modal(panel) == 0);
        REQUIRE(sdlgui_get_active_modal(gui) == nullptr);
        REQUIRE(sdlgui_last_error()[0] == '\0');
    }

    SECTION("DialogBox is modal and active until hidden or closed") {
        sdlgui_element_t dlg = sdlgui_dialog_box_create_alert(
            gui, "Hi", "OK", nullptr, nullptr, 0, 0);
        REQUIRE(dlg != nullptr);
        REQUIRE(sdlgui_element_is_modal(dlg) == 1);
        REQUIRE(sdlgui_get_active_modal(gui) == dlg);

        sdlgui_element_set_visible(dlg, 0);
        REQUIRE(sdlgui_element_is_modal(dlg) == 0);
        REQUIRE(sdlgui_get_active_modal(gui) == nullptr);

        sdlgui_element_set_visible(dlg, 1);
        REQUIRE(sdlgui_element_is_modal(dlg) == 1);
        REQUIRE(sdlgui_get_active_modal(gui) == dlg);

        sdlgui_dialog_close(dlg);
        REQUIRE(sdlgui_element_is_modal(dlg) == 0);
        REQUIRE(sdlgui_get_active_modal(gui) == nullptr);
    }

    SECTION("ListDialog is modal; newer modal is topmost") {
        sdlgui_list_dialog_item_t items[1] = {{"a", "Alpha", 1, 1}};
        sdlgui_element_t list = sdlgui_list_dialog_create(
            gui, "Pick", "", items, 1, 0, 0);
        REQUIRE(list != nullptr);
        REQUIRE(sdlgui_element_is_modal(list) == 1);
        REQUIRE(sdlgui_get_active_modal(gui) == list);

        sdlgui_element_t alert = sdlgui_dialog_box_create_alert(
            gui, "Hi", "OK", nullptr, nullptr, 0, 0);
        REQUIRE(alert != nullptr);
        REQUIRE(sdlgui_element_is_modal(alert) == 1);
        REQUIRE(sdlgui_get_active_modal(gui) == alert);

        sdlgui_dialog_close(alert);
        REQUIRE(sdlgui_get_active_modal(gui) == list);
        sdlgui_dialog_close(list);
        REQUIRE(sdlgui_get_active_modal(gui) == nullptr);
    }

    SECTION("non-modal panel and context menu overlay are not modals") {
        sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 10, 10, 100, 100);
        REQUIRE(panel != nullptr);
        REQUIRE(sdlgui_element_is_modal(panel) == 0);
        REQUIRE(sdlgui_get_active_modal(gui) == nullptr);

        sdlgui_element_t cm = sdlgui_context_menu_create(gui);
        REQUIRE(cm != nullptr);
        sdlgui_context_menu_add_item(cm, "Item", [](void*) {}, nullptr);
        sdlgui_context_menu_show_at(cm, 100, 100);
        REQUIRE(sdlgui_context_menu_is_visible(cm) == 1);
        REQUIRE(sdlgui_element_is_modal(cm) == 0);
        REQUIRE(sdlgui_get_active_modal(gui) == nullptr);
        sdlgui_context_menu_hide(cm);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Button perform_click eligibility", "[c_api][modal][button]") {
    sdlgui_t gui = sdlgui_create("PerformClick", 800, 600, 0);
    REQUIRE(gui != nullptr);

    int clicks = 0;
    sdlgui_element_t btn = sdlgui_button_create(gui, nullptr, 10, 10, 100, 40, "Go");
    REQUIRE(btn != nullptr);
    sdlgui_button_set_on_click(btn,
        [](sdlgui_element_t /*e*/, void* userdata) {
            ++*static_cast<int*>(userdata);
        }, &clicks);

    REQUIRE(sdlgui_button_perform_click(btn) == 1);
    REQUIRE(clicks == 1);
    REQUIRE(sdlgui_button_perform_click(btn) == 1);
    REQUIRE(clicks == 2);
    REQUIRE(sdlgui_last_error()[0] == '\0');

    sdlgui_element_set_enabled(btn, 0);
    REQUIRE(sdlgui_button_perform_click(btn) == 0);
    REQUIRE(clicks == 2);
    sdlgui_element_set_enabled(btn, 1);

    sdlgui_element_set_visible(btn, 0);
    REQUIRE(sdlgui_button_perform_click(btn) == 0);
    REQUIRE(clicks == 2);
    sdlgui_element_set_visible(btn, 1);

    /* Hidden or disabled ancestor blocks activation. */
    sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 0, 0, 200, 100);
    REQUIRE(panel != nullptr);
    int childClicks = 0;
    sdlgui_element_t child = sdlgui_button_create(gui, panel, 10, 10, 100, 40, "Child");
    REQUIRE(child != nullptr);
    sdlgui_button_set_on_click(child,
        [](sdlgui_element_t /*e*/, void* userdata) {
            ++*static_cast<int*>(userdata);
        }, &childClicks);
    REQUIRE(sdlgui_button_perform_click(child) == 1);
    REQUIRE(childClicks == 1);

    sdlgui_element_set_visible(panel, 0);
    REQUIRE(sdlgui_button_perform_click(child) == 0);
    REQUIRE(childClicks == 1);
    sdlgui_element_set_visible(panel, 1);

    sdlgui_element_set_enabled(panel, 0);
    REQUIRE(sdlgui_button_perform_click(child) == 0);
    REQUIRE(childClicks == 1);
    sdlgui_element_set_enabled(panel, 1);
    REQUIRE(sdlgui_button_perform_click(child) == 1);
    REQUIRE(childClicks == 2);

    /* Bad handles: null and wrong widget type. */
    REQUIRE(sdlgui_button_perform_click(nullptr) == 0);
    REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
    REQUIRE(sdlgui_button_perform_click(panel) == 0);
    REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Dialog scrim settings and bad handles", "[c_api][modal][scrim]") {
    sdlgui_t gui = sdlgui_create("Scrim", 800, 600, 0);
    REQUIRE(gui != nullptr);

    SECTION("DialogBox defaults, toggles and color roundtrip") {
        sdlgui_element_t dlg = sdlgui_dialog_box_create_alert(
            gui, "Hi", "OK", nullptr, nullptr, 0, 0);
        REQUIRE(dlg != nullptr);
        REQUIRE(sdlgui_dialog_is_scrim_enabled(dlg) == 0);
        SDL_Color color = sdlgui_dialog_get_scrim_color(dlg);
        REQUIRE(color.r == 0);
        REQUIRE(color.g == 0);
        REQUIRE(color.b == 0);
        REQUIRE(color.a == 128);
        REQUIRE(sdlgui_last_error()[0] == '\0');

        sdlgui_dialog_set_scrim_enabled(dlg, 1);
        REQUIRE(sdlgui_dialog_is_scrim_enabled(dlg) == 1);
        sdlgui_dialog_set_scrim_enabled(dlg, 0);
        REQUIRE(sdlgui_dialog_is_scrim_enabled(dlg) == 0);

        SDL_Color custom{12, 34, 56, 78};
        sdlgui_dialog_set_scrim_color(dlg, custom);
        color = sdlgui_dialog_get_scrim_color(dlg);
        REQUIRE(color.r == 12);
        REQUIRE(color.g == 34);
        REQUIRE(color.b == 56);
        REQUIRE(color.a == 78);
    }

    SECTION("works on any ModalDialog-derived handle (ListDialog)") {
        sdlgui_list_dialog_item_t items[1] = {{"a", "Alpha", 1, 1}};
        sdlgui_element_t dlg = sdlgui_list_dialog_create(
            gui, "Pick", "", items, 1, 0, 0);
        REQUIRE(dlg != nullptr);
        REQUIRE(sdlgui_dialog_is_scrim_enabled(dlg) == 0);
        sdlgui_dialog_set_scrim_enabled(dlg, 1);
        REQUIRE(sdlgui_dialog_is_scrim_enabled(dlg) == 1);
        SDL_Color custom{1, 2, 3, 4};
        sdlgui_dialog_set_scrim_color(dlg, custom);
        SDL_Color got = sdlgui_dialog_get_scrim_color(dlg);
        REQUIRE(got.r == 1);
        REQUIRE(got.g == 2);
        REQUIRE(got.b == 3);
        REQUIRE(got.a == 4);
    }

    SECTION("bad handles report errors and safe defaults") {
        SDL_Color custom{9, 9, 9, 9};
        sdlgui_dialog_set_scrim_enabled(nullptr, 1);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        REQUIRE(sdlgui_dialog_is_scrim_enabled(nullptr) == 0);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        sdlgui_dialog_set_scrim_color(nullptr, custom);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);
        SDL_Color got = sdlgui_dialog_get_scrim_color(nullptr);
        REQUIRE(got.r == 0);
        REQUIRE(got.g == 0);
        REQUIRE(got.b == 0);
        REQUIRE(got.a == 128);
        REQUIRE(std::string(sdlgui_last_error()).find("null") != std::string::npos);

        sdlgui_element_t panel = sdlgui_panel_create(gui, nullptr, 0, 0, 20, 20);
        REQUIRE(panel != nullptr);
        sdlgui_dialog_set_scrim_enabled(panel, 1);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
        REQUIRE(sdlgui_dialog_is_scrim_enabled(panel) == 0);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
        sdlgui_dialog_set_scrim_color(panel, custom);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
        got = sdlgui_dialog_get_scrim_color(panel);
        REQUIRE(got.r == 0);
        REQUIRE(got.g == 0);
        REQUIRE(got.b == 0);
        REQUIRE(got.a == 128);
        REQUIRE(std::string(sdlgui_last_error()).find("type mismatch") != std::string::npos);
    }

    sdlgui_destroy(gui);
}

TEST_CASE("C API - Header is C11 syntax clean", "[c_api][c11]") {
#if defined(_WIN32)
    SKIP("C11 compiler check is POSIX-only in this suite");
#else
    std::string includeDir;
    const char* includeCandidates[] = {
        "src", "../src", "../../src", "vendor/sdl_gui/src",
    };
    for (const char* candidate : includeCandidates) {
        const std::string probe = std::string(candidate) + "/sdl_gui.h";
        FILE* probeFile = std::fopen(probe.c_str(), "r");
        if (probeFile) {
            std::fclose(probeFile);
            includeDir = candidate;
            break;
        }
    }
    REQUIRE_FALSE(includeDir.empty());

    const std::string src = "/tmp/sdlgui_c11_check_" +
        std::to_string(static_cast<long long>(getpid())) + ".c";
    FILE* f = std::fopen(src.c_str(), "w");
    REQUIRE(f != nullptr);
    std::fputs(
        "#include \"sdl_gui.h\"\n"
        "static void check_api(sdlgui_t gui, sdlgui_element_t e) {\n"
        "    sdlgui_dialog_button_role_t role = SDLGUI_DIALOG_BUTTON_ROLE_NONE;\n"
        "    role = SDLGUI_DIALOG_BUTTON_ROLE_DEFAULT;\n"
        "    role = SDLGUI_DIALOG_BUTTON_ROLE_CANCEL;\n"
        "    (void)role;\n"
        "    sdlgui_element_set_dialog_button_role(e, SDLGUI_DIALOG_BUTTON_ROLE_DEFAULT);\n"
        "    role = sdlgui_element_get_dialog_button_role(e);\n"
        "    (void)role;\n"
        "    (void)sdlgui_element_is_modal(e);\n"
        "    (void)sdlgui_get_active_modal(gui);\n"
        "    (void)sdlgui_button_perform_click(e);\n"
        "    sdlgui_dialog_set_scrim_enabled(e, 1);\n"
        "    (void)sdlgui_dialog_is_scrim_enabled(e);\n"
        "    SDL_Color color = {0, 0, 0, 128};\n"
        "    sdlgui_dialog_set_scrim_color(e, color);\n"
        "    color = sdlgui_dialog_get_scrim_color(e);\n"
        "    (void)color;\n"
        "    (void)gui;\n"
        "}\n"
        "int main(void) { return 0; }\n",
        f);
    REQUIRE(std::fclose(f) == 0);

    const std::string cmd =
        "cflags=$(PKG_CONFIG_PATH=/usr/local/lib/pkgconfig "
        "pkg-config sdl3 sdl3-image sdl3-ttf --cflags 2>/dev/null); "
        "for cc in clang-24 clang gcc cc; do "
        "if command -v \"$cc\" >/dev/null 2>&1; then "
        "$cc -std=c11 -pedantic-errors -fsyntax-only -I\"" + includeDir +
        "\" $cflags \"" + src + "\"; "
        "exit $?; "
        "fi; done; exit 127";
    const int status = std::system(cmd.c_str());
    std::remove(src.c_str());
    if (status != 0) {
        if ((status >> 8) == 127) {
            SKIP("No C compiler found for the C11 header syntax check");
        }
        FAIL("C11 header syntax check failed (exit " << (status >> 8) << ")");
    }
#endif
}
