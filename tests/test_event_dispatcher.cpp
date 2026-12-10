#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/button.hpp"
#include "../src/checkbox.hpp"
#include "../src/context_menu.hpp"
#include "../src/gui_manager.hpp"
#include "../src/panel.hpp"
#include "../src/slider.hpp"
#include "../src/text_input.hpp"

namespace {

class CaptureProbe : public GUIElement {
public:
    CaptureProbe(GUIManager& manager, int x, int y, int w, int h, int* lost = nullptr)
        : GUIElement(manager, x, y, w, h), m_lost(lost) {}

    int gained = 0;
    int lost = 0;
    void onMouseCaptureGained() override { ++gained; }
    void onMouseCaptureLost() override {
        ++lost;
        if (m_lost) ++*m_lost;
    }
    ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
    void draw(SDL_Renderer*) override {}

private:
    int* m_lost = nullptr;
};

} // namespace

TEST_CASE("Point 1 - buttons do not steal keyboard focus", "[event_dispatcher][focus]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto input = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
    TextInput* field = input.get();
    manager.addElement(std::move(input));

    auto button = std::make_unique<Button>(manager, 10, 100, 120, 40, "B");
    Button* btn = button.get();
    manager.addElement(std::move(button));

    auto checkbox = std::make_unique<Checkbox>(manager, 150, 100, 30, 30);
    Checkbox* cb = checkbox.get();
    manager.addElement(std::move(checkbox));

    manager.processEvent(helper.createMouseEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 20, 20));
    manager.processEvent(helper.createMouseEvent(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 20, 20));
    REQUIRE(manager.getKeyboardFocus() == field);

    manager.processEvent(helper.createMouseEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 20, 110));
    manager.processEvent(helper.createMouseEvent(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 20, 110));
    REQUIRE(manager.getKeyboardFocus() == field);

    manager.processEvent(helper.createMouseEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 160, 110));
    manager.processEvent(helper.createMouseEvent(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 160, 110));
    REQUIRE(manager.getKeyboardFocus() == field);

    // Explicit focus policy still works.
    REQUIRE(manager.requestFocus(btn));
    REQUIRE(manager.getKeyboardFocus() == btn);
    REQUIRE(manager.requestFocus(cb));
    REQUIRE(manager.getKeyboardFocus() == cb);
}

TEST_CASE("Point 1 - hover returns after an outside drag", "[event_dispatcher][hover]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto slider = std::make_unique<Slider>(manager, 50, 50, 200, 40, 0, 100, 50, Orientation::Horizontal);
    Slider* ptr = slider.get();
    manager.addElement(std::move(slider));

    manager.processEvent(helper.createMouseMotion(150, 70));
    REQUIRE(ptr->isHovered());

    // Track x is [90, 210); grab the track and drag far outside.
    manager.processEvent(helper.createMouseEvent(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 150, 70));
    REQUIRE(ptr->hasMouseCapture());
    manager.processEvent(helper.createMouseMotion(600, 400));
    REQUIRE_FALSE(ptr->isHovered());

    // Drag continues outside and clamps to max.
    REQUIRE(ptr->getValue() == 100);
    manager.processEvent(helper.createMouseEvent(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 600, 400));
    REQUIRE_FALSE(ptr->hasMouseCapture());

    // Next real motion inside restores hover (no synthetic events).
    manager.processEvent(helper.createMouseMotion(150, 70));
    REQUIRE(ptr->isHovered());
}

TEST_CASE("Point 1 - capture lost on visible/enabled/deletion", "[event_dispatcher][capture]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setVisible(false) releases capture exactly once") {
        auto probe = std::make_unique<CaptureProbe>(manager, 10, 10, 100, 30);
        CaptureProbe* ptr = probe.get();
        manager.addElement(std::move(probe));

        ptr->captureMouse();
        REQUIRE(ptr->gained == 1);
        ptr->setVisible(false);
        REQUIRE(ptr->lost == 1);
        REQUIRE(manager.getMouseCapture() == nullptr);

        manager.processEvent(helper.createMouseMotion(50, 20));
        REQUIRE(ptr->lost == 1);
    }

    SECTION("setEnabled(false) releases capture exactly once") {
        auto probe = std::make_unique<CaptureProbe>(manager, 10, 10, 100, 30);
        CaptureProbe* ptr = probe.get();
        manager.addElement(std::move(probe));

        ptr->captureMouse();
        ptr->setEnabled(false);
        REQUIRE(ptr->lost == 1);
        REQUIRE(manager.getMouseCapture() == nullptr);
        manager.processEvent(helper.createMouseMotion(50, 20));
        REQUIRE(ptr->lost == 1);
    }

    SECTION("markForDeletion() releases capture and cleanup does not notify twice") {
        int externalLost = 0;
        auto probe = std::make_unique<CaptureProbe>(manager, 10, 10, 100, 30, &externalLost);
        CaptureProbe* ptr = probe.get();
        manager.addElement(std::move(probe));

        ptr->captureMouse();
        ptr->markForDeletion();
        REQUIRE(externalLost == 1);
        REQUIRE(manager.getMouseCapture() == nullptr);

        manager.cleanup();
        REQUIRE(externalLost == 1);
    }
}

TEST_CASE("Point 1 - keyboard Menu gesture uses the cursor hit-test", "[event_dispatcher][context_menu]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto button = std::make_unique<Button>(manager, 10, 10, 120, 40, "Menu");
    Button* btn = button.get();
    manager.addElement(std::move(button));

    int calls = 0;
    float lastX = -1.0f;
    float lastY = -1.0f;
    btn->setOnRightClickCallback([&](GUIElement*, float x, float y) {
        ++calls;
        lastX = x;
        lastY = y;
    });
    REQUIRE(btn->hasOnRightClickCallback());
    REQUIRE(btn->hasContextMenu());

    // Position the cursor over the button without clicking.
    manager.processEvent(helper.createMouseMotion(20, 30));
    REQUIRE(calls == 0);

    manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_APPLICATION));
    REQUIRE(calls == 1);
    REQUIRE(lastX == 20.0f);
    REQUIRE(lastY == 30.0f);

    manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_F10, SDL_KMOD_SHIFT));
    REQUIRE(calls == 2);
    REQUIRE(lastX == 20.0f);
    REQUIRE(lastY == 30.0f);

    // The gesture is independent of keyboard focus.
    REQUIRE(manager.getKeyboardFocus() == nullptr);
}

TEST_CASE("Point 1 - keyboard Menu keeps text fields' own context menu", "[event_dispatcher][context_menu]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto input = std::make_unique<TextInput>(manager, 100, 100, 200, 30);
    TextInput* field = input.get();
    manager.addElement(std::move(input));
    field->setText(std::string("hello"));

    manager.processEvent(helper.createMouseMotion(150, 115));
    manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_APPLICATION));

    REQUIRE(manager.isContextMenuVisible());
    REQUIRE(manager.getContextMenu() != nullptr);
    REQUIRE(manager.getContextMenu()->getItemCount() == 6);
    REQUIRE(field->hasKeyboardFocus() == false);
}
