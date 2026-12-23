#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/cursor.hpp"
#include "../src/gui_manager.hpp"
#include "../src/panel.hpp"

namespace {

SDL_Event mouseButton(TestHelper& helper, SDL_EventType type, Uint8 button, int x, int y,
                      Uint8 clicks = 1) {
    SDL_Event e = helper.createMouseEvent(type, button, x, y);
    e.button.clicks = clicks;
    return e;
}

SDL_Event mouseWheelAt(TestHelper& helper, int x, int y, Sint32 deltaY, Sint32 deltaX = 0) {
    SDL_Event e = helper.createMouseWheel(deltaY, deltaX);
    e.wheel.mouse_x = static_cast<float>(x);
    e.wheel.mouse_y = static_cast<float>(y);
    return e;
}

class CaptureProbe : public GUIElement {
public:
    CaptureProbe(GUIManager& manager, int x, int y, int w, int h)
        : GUIElement(manager, x, y, w, h) {}
    int moves = 0;
    int lost = 0;
    int lastX = 0;
    int lastY = 0;

    ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
    void draw(SDL_Renderer*) override {}
    bool handleSelf(const SDL_Event& e) override {
        GUIElement::handleSelf(e);
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
            e.button.button == SDL_BUTTON_LEFT && contains(e.button.x, e.button.y)) {
            captureMouse(true);
            return true;
        }
        return false;
    }
    bool onDragMove(int x, int y) override {
        ++moves;
        lastX = x;
        lastY = y;
        return true;
    }
    void onMouseCaptureLost() override { ++lost; }
};

} // namespace

TEST_CASE("Pointer callbacks - child to parent bubbling and local coordinates",
          "[pointer_events][bubble]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto rootOwned = std::make_unique<Panel>(manager, 10, 10, 300, 200);
    Panel* root = rootOwned.get();
    auto childOwned = std::make_unique<Panel>(manager, 20, 20, 100, 100);
    Panel* child = childOwned.get();
    root->addChild(std::move(childOwned));
    manager.addElement(std::move(rootOwned));

    std::vector<std::string> order;
    PointerEvent capturedChild;
    PointerEvent capturedRoot;
    child->setOnPointerDown([&](GUIElement*, const PointerEvent& e) {
        order.push_back("child-down");
        capturedChild = e;
        return false;
    });
    root->setOnPointerDown([&](GUIElement*, const PointerEvent& e) {
        order.push_back("root-down");
        capturedRoot = e;
        return false;
    });
    child->setOnPointerUp([&](GUIElement*, const PointerEvent&) {
        order.push_back("child-up");
        return false;
    });
    root->setOnPointerUp([&](GUIElement*, const PointerEvent&) {
        order.push_back("root-up");
        return false;
    });
    child->setOnPointerMove([&](GUIElement*, const PointerEvent& e) {
        order.push_back("child-move");
        REQUIRE(e.localX == 20);
        REQUIRE(e.localY == 30);
        return false;
    });
    root->setOnPointerMove([&](GUIElement*, const PointerEvent& e) {
        order.push_back("root-move");
        REQUIRE(e.localX == 40);
        REQUIRE(e.localY == 50);
        return false;
    });

    // Child abs = (30,30). Window (50,60) => child local (20,30), root local (40,50).
    SDL_Event down = mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 50, 60, 2);
    down.button.clicks = 3;
    manager.processEvent(down);
    REQUIRE(order == std::vector<std::string>{"child-down", "root-down"});
    REQUIRE(capturedChild.windowX == 50);
    REQUIRE(capturedChild.windowY == 60);
    REQUIRE(capturedChild.localX == 20);
    REQUIRE(capturedChild.localY == 30);
    REQUIRE(capturedChild.button == PointerButton::Left);
    REQUIRE(capturedChild.clickCount == 3);
    REQUIRE(capturedChild.wheelX == 0.0f);
    REQUIRE(capturedChild.wheelY == 0.0f);
    REQUIRE(capturedRoot.localX == 40);
    REQUIRE(capturedRoot.localY == 50);

    order.clear();
    manager.processEvent(helper.createMouseEvent(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_RIGHT, 50, 60));
    REQUIRE(order == std::vector<std::string>{"child-up", "root-up"});
    REQUIRE(capturedChild.button == PointerButton::Left); // right event doesn't update child snapshot

    order.clear();
    manager.processEvent(helper.createMouseMotion(50, 60));
    REQUIRE(order == std::vector<std::string>{"child-move", "root-move"});
}

TEST_CASE("Pointer callbacks - consume stops bubbling and legacy handling",
          "[pointer_events][bubble][legacy]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto rootOwned = std::make_unique<Panel>(manager, 10, 10, 200, 150);
    Panel* root = rootOwned.get();
    auto childOwned = std::make_unique<Panel>(manager, 20, 20, 100, 100);
    Panel* child = childOwned.get();
    root->addChild(std::move(childOwned));
    manager.addElement(std::move(rootOwned));

    int childDown = 0;
    int rootDown = 0;
    int rootLegacy = 0;
    int childLegacy = 0;
    bool consume = true;
    child->setOnPointerDown([&](GUIElement*, const PointerEvent&) {
        ++childDown;
        return consume;
    });
    root->setOnPointerDown([&](GUIElement*, const PointerEvent&) {
        ++rootDown;
        return false;
    });
    child->setEventHook([&](const SDL_Event&, int, int, void*) {
        ++childLegacy;
        return false;
    });
    root->setEventHook([&](const SDL_Event&, int, int, void*) {
        ++rootLegacy;
        return false;
    });

    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 50, 60));
    REQUIRE(childDown == 1);
    REQUIRE(rootDown == 0);
    REQUIRE(childLegacy == 0);
    REQUIRE(rootLegacy == 0);

    consume = false;
    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 50, 60));
    REQUIRE(childDown == 2);
    REQUIRE(rootDown == 1);
    REQUIRE(childLegacy == 1);
    REQUIRE(rootLegacy == 1);
}

TEST_CASE("Pointer callbacks - disabled and hidden skipping", "[pointer_events][filter]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto rootOwned = std::make_unique<Panel>(manager, 0, 0, 300, 200);
    Panel* root = rootOwned.get();
    auto childOwned = std::make_unique<Panel>(manager, 50, 50, 100, 100);
    Panel* child = childOwned.get();
    root->addChild(std::move(childOwned));
    manager.addElement(std::move(rootOwned));

    int rootDown = 0;
    int childDown = 0;
    root->setOnPointerDown([&](GUIElement*, const PointerEvent&) { ++rootDown; return false; });
    child->setOnPointerDown([&](GUIElement*, const PointerEvent&) { ++childDown; return false; });

    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 80, 80));
    REQUIRE(rootDown == 1);
    REQUIRE(childDown == 1);

    rootDown = childDown = 0;
    child->setEnabled(false);
    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 80, 80));
    REQUIRE(childDown == 0);
    REQUIRE(rootDown == 1);

    rootDown = childDown = 0;
    child->setEnabled(true);
    child->setVisible(false);
    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 80, 80));
    REQUIRE(childDown == 0);
    REQUIRE(rootDown == 1);

    // A disabled ancestor disables its subtree, but enabled ancestors above
    // it still receive the bubbled event.
    auto grandOwned = std::make_unique<Panel>(manager, 0, 0, 400, 300);
    Panel* grand = grandOwned.get();
    root->setVisible(true);
    root->setEnabled(false);
    // Re-parent root under grand.
    manager.detachElement(root);
    // root was owned by manager; use a fresh hierarchy instead to avoid ownership complexity.
    manager.addElement(std::move(grandOwned));
    auto disabledParentOwned = std::make_unique<Panel>(manager, 0, 0, 300, 200);
    Panel* disabledParent = disabledParentOwned.get();
    auto enabledChildOwned = std::make_unique<Panel>(manager, 50, 50, 100, 100);
    Panel* enabledChild = enabledChildOwned.get();
    disabledParent->addChild(std::move(enabledChildOwned));
    grand->addChild(std::move(disabledParentOwned));

    int grandDown = 0;
    int childDownInDisabled = 0;
    grand->setOnPointerDown([&](GUIElement*, const PointerEvent&) { ++grandDown; return false; });
    enabledChild->setOnPointerDown([&](GUIElement*, const PointerEvent&) {
        ++childDownInDisabled;
        return false;
    });
    disabledParent->setEnabled(false);
    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 80, 80));
    REQUIRE(childDownInDisabled == 0);
    REQUIRE(grandDown == 1);
}

TEST_CASE("Pointer callbacks - wheel bubbles with wheel deltas and position",
          "[pointer_events][wheel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto rootOwned = std::make_unique<Panel>(manager, 10, 10, 200, 150);
    Panel* root = rootOwned.get();
    auto childOwned = std::make_unique<Panel>(manager, 20, 20, 100, 100);
    Panel* child = childOwned.get();
    root->addChild(std::move(childOwned));
    manager.addElement(std::move(rootOwned));

    std::vector<std::string> order;
    float seenWheelX = 0.0f;
    float seenWheelY = 0.0f;
    float rootWheelY = 0.0f;
    bool consumeChild = false;
    child->setOnWheel([&](GUIElement*, const PointerEvent& e) {
        order.push_back("child");
        seenWheelX = e.wheelX;
        seenWheelY = e.wheelY;
        REQUIRE(e.windowX == 50);
        REQUIRE(e.windowY == 60);
        REQUIRE(e.localX == 20);
        REQUIRE(e.localY == 30);
        REQUIRE(e.button == PointerButton::None);
        return consumeChild;
    });
    root->setOnWheel([&](GUIElement*, const PointerEvent& e) {
        order.push_back("root");
        rootWheelY = e.wheelY;
        REQUIRE(e.localX == 40);
        REQUIRE(e.localY == 50);
        return false;
    });

    manager.processEvent(mouseWheelAt(helper, 50, 60, 3, -1));
    REQUIRE(order == std::vector<std::string>{"child", "root"});
    REQUIRE(seenWheelX == -1.0f);
    REQUIRE(seenWheelY == 3.0f);
    REQUIRE(rootWheelY == 3.0f);

    order.clear();
    consumeChild = true;
    manager.processEvent(mouseWheelAt(helper, 50, 60, 2, 0));
    REQUIRE(order == std::vector<std::string>{"child"});
}

TEST_CASE("Pointer callbacks - wheel updates position, hover and cursor shape",
          "[pointer_events][wheel][hover][cursor]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto rootOwned = std::make_unique<Panel>(manager, 0, 0, 300, 200);
    Panel* root = rootOwned.get();
    auto childAOwned = std::make_unique<Panel>(manager, 10, 10, 80, 80);
    Panel* childA = childAOwned.get();
    auto childBOwned = std::make_unique<Panel>(manager, 100, 10, 80, 80);
    Panel* childB = childBOwned.get();
    root->addChild(std::move(childAOwned));
    root->addChild(std::move(childBOwned));
    manager.addElement(std::move(rootOwned));

    root->setCursorShape(CursorShape::Move);
    childA->setCursorShape(CursorShape::Pointer);
    childB->setCursorShape(CursorShape::Text);

    std::vector<std::string> events;
    int wheelCalls = 0;
    PointerEvent wheelEvent;
    auto addHover = [&](Panel* panel, const char* name) {
        panel->setOnHoverEnter([&events, name](GUIElement*, const PointerEvent&) {
            events.push_back(std::string(name) + "-enter");
            return false;
        });
        panel->setOnHoverLeave([&events, name](GUIElement*, const PointerEvent&) {
            events.push_back(std::string(name) + "-leave");
            return false;
        });
    };
    addHover(root, "root");
    addHover(childA, "A");
    addHover(childB, "B");
    childB->setOnWheel([&](GUIElement*, const PointerEvent& e) {
        ++wheelCalls;
        wheelEvent = e;
        return false;
    });

    manager.processEvent(mouseWheelAt(helper, 150, 50, 2));
    REQUIRE(events == std::vector<std::string>{"B-enter", "root-enter"});
    REQUIRE(wheelCalls == 1);
    REQUIRE(wheelEvent.windowX == 150);
    REQUIRE(wheelEvent.windowY == 50);
    REQUIRE(wheelEvent.wheelY == 2.0f);
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Text);
    REQUIRE(manager.getCursorShapeAt(150, 50) == CursorShape::Text);
    int mx = 0, my = 0;
    manager.getMousePosition(mx, my);
    REQUIRE(mx == 150);
    REQUIRE(my == 50);

    events.clear();
    manager.processEvent(mouseWheelAt(helper, 50, 50, -1));
    REQUIRE(events == std::vector<std::string>{"B-leave", "A-enter"});
    REQUIRE(wheelCalls == 1);
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Pointer);
    manager.getMousePosition(mx, my);
    REQUIRE(mx == 50);
    REQUIRE(my == 50);

    events.clear();
    manager.processEvent(mouseWheelAt(helper, 400, 400, 1));
    REQUIRE(events == std::vector<std::string>{"A-leave", "root-leave"});
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Default);
    manager.getMousePosition(mx, my);
    REQUIRE(mx == 400);
    REQUIRE(my == 400);
}

TEST_CASE("Pointer callbacks - hover enter/leave transitions", "[pointer_events][hover]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto rootOwned = std::make_unique<Panel>(manager, 0, 0, 300, 200);
    Panel* root = rootOwned.get();
    auto childAOwned = std::make_unique<Panel>(manager, 10, 10, 80, 80);
    Panel* childA = childAOwned.get();
    auto childBOwned = std::make_unique<Panel>(manager, 100, 10, 80, 80);
    Panel* childB = childBOwned.get();
    root->addChild(std::move(childAOwned));
    root->addChild(std::move(childBOwned));
    manager.addElement(std::move(rootOwned));

    std::vector<std::string> events;
    root->setOnHoverEnter([&](GUIElement*, const PointerEvent&) { events.push_back("root-enter"); return false; });
    root->setOnHoverLeave([&](GUIElement*, const PointerEvent&) { events.push_back("root-leave"); return false; });
    childA->setOnHoverEnter([&](GUIElement*, const PointerEvent&) { events.push_back("A-enter"); return false; });
    childA->setOnHoverLeave([&](GUIElement*, const PointerEvent&) { events.push_back("A-leave"); return false; });
    childB->setOnHoverEnter([&](GUIElement*, const PointerEvent&) { events.push_back("B-enter"); return false; });
    childB->setOnHoverLeave([&](GUIElement*, const PointerEvent&) { events.push_back("B-leave"); return false; });

    manager.processEvent(helper.createMouseMotion(400, 400));
    REQUIRE(events.empty());

    manager.processEvent(helper.createMouseMotion(150, 50));
    // Enters are deepest-first (child B before root).
    REQUIRE(events == std::vector<std::string>{"B-enter", "root-enter"});

    events.clear();
    manager.processEvent(helper.createMouseMotion(160, 60));
    REQUIRE(events.empty()); // no duplicate enter

    events.clear();
    manager.processEvent(helper.createMouseMotion(50, 50));
    // Leaves deepest-first, then enters deepest-first.
    REQUIRE(events == std::vector<std::string>{"B-leave", "A-enter"});

    events.clear();
    manager.processEvent(helper.createMouseMotion(400, 400));
    REQUIRE(events == std::vector<std::string>{"A-leave", "root-leave"});

    // Moving directly into child A: child enters before parent (deepest-first).
    events.clear();
    manager.processEvent(helper.createMouseMotion(50, 50));
    REQUIRE(events == std::vector<std::string>{"A-enter", "root-enter"});

    // Hiding a hovered element fires leave immediately.
    events.clear();
    childA->setVisible(false);
    REQUIRE(events == std::vector<std::string>{"A-leave"});
    manager.processEvent(helper.createMouseMotion(51, 51));
    REQUIRE(events == std::vector<std::string>{"A-leave"});

    // Disabling a hovered element fires leave once.
    events.clear();
    childB->setVisible(true);
    manager.processEvent(helper.createMouseMotion(120, 50));
    events.clear();
    childB->setEnabled(false);
    REQUIRE(events == std::vector<std::string>{"B-leave"});
    manager.processEvent(helper.createMouseMotion(121, 51));
    REQUIRE(events == std::vector<std::string>{"B-leave"});

    // Marking for deletion fires leave once; cleanup does not repeat it.
    events.clear();
    childB->setEnabled(true);
    manager.processEvent(helper.createMouseMotion(122, 52));
    REQUIRE(events == std::vector<std::string>{"B-enter"});
    events.clear();
    childB->markForDeletion();
    REQUIRE(events == std::vector<std::string>{"B-leave"});
    manager.cleanup();
    REQUIRE(events == std::vector<std::string>{"B-leave"});
}

TEST_CASE("PointerCapture - onDragMove moves outside bounds until LMB-up",
          "[pointer_events][drag]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto elementOwned = std::make_unique<CaptureProbe>(manager, 50, 50, 100, 100);
    CaptureProbe* element = elementOwned.get();
    manager.addElement(std::move(elementOwned));

    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 60, 70));
    REQUIRE(manager.getMouseCapture() == element);
    REQUIRE(element->lost == 0);

    // Move far outside the owner: capture routes motion to onDragMove().
    manager.processEvent(helper.createMouseMotion(400, 300));
    REQUIRE(element->moves == 1);
    REQUIRE(manager.getMouseCapture() == element);
    REQUIRE(element->lastX == 400);
    REQUIRE(element->lastY == 300);

    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 400, 300));
    REQUIRE(manager.getMouseCapture() == nullptr);
    REQUIRE(element->lost == 1);

    // No drag moves after auto-release.
    manager.processEvent(helper.createMouseMotion(410, 310));
    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 410, 310));
    REQUIRE(element->moves == 1);
    REQUIRE(element->lost == 1);
}

TEST_CASE("PointerCapture - hide/disable/delete/release cancel drag cleanly",
          "[pointer_events][drag][cancel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto makeDraggable = [&](int x, int y) {
        auto owned = std::make_unique<CaptureProbe>(manager, x, y, 80, 80);
        CaptureProbe* raw = owned.get();
        manager.addElement(std::move(owned));
        return raw;
    };

    SECTION("hide cancels drag cleanly") {
        CaptureProbe* el = makeDraggable(20, 20);
        manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 30, 30));
        REQUIRE(manager.getMouseCapture() == el);
        el->setVisible(false);
        REQUIRE(manager.getMouseCapture() == nullptr);
        REQUIRE(el->lost == 1);
        manager.processEvent(helper.createMouseMotion(500, 500));
        manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 500, 500));
        REQUIRE(el->moves == 0);
        REQUIRE(el->lost == 1);
    }

    SECTION("disable cancels drag cleanly") {
        CaptureProbe* el = makeDraggable(20, 20);
        manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 30, 30));
        el->setEnabled(false);
        REQUIRE(manager.getMouseCapture() == nullptr);
        REQUIRE(el->lost == 1);
        manager.processEvent(helper.createMouseMotion(500, 500));
        manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 500, 500));
        REQUIRE(el->moves == 0);
        REQUIRE(el->lost == 1);
    }

    SECTION("mark for deletion cancels drag cleanly") {
        CaptureProbe* el = makeDraggable(20, 20);
        manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 30, 30));
        el->markForDeletion();
        REQUIRE(manager.getMouseCapture() == nullptr);
        REQUIRE(el->lost == 1);
        manager.processEvent(helper.createMouseMotion(500, 500));
        manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 500, 500));
        REQUIRE(el->moves == 0);
        REQUIRE(el->lost == 1);
        manager.cleanup();
        REQUIRE(manager.getMouseCapture() == nullptr);
    }

    SECTION("explicit releaseMouse cancels drag cleanly") {
        CaptureProbe* el = makeDraggable(20, 20);
        manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 30, 30));
        el->releaseMouse();
        REQUIRE(manager.getMouseCapture() == nullptr);
        REQUIRE(el->lost == 1);
        manager.processEvent(helper.createMouseMotion(500, 500));
        manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 500, 500));
        REQUIRE(el->moves == 0);
        REQUIRE(el->lost == 1);
    }
}

TEST_CASE("Pointer callbacks - existing capture owner is not stolen and receives routing",
          "[pointer_events][capture]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    class Probe : public GUIElement {
    public:
        Probe(GUIManager& m, int x, int y, int w, int h) : GUIElement(m, x, y, w, h) {}
        int moves = 0;
        int ups = 0;
        ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
        void draw(SDL_Renderer*) override {}
    };

    auto ownerOwned = std::make_unique<Probe>(manager, 10, 10, 100, 100);
    Probe* owner = ownerOwned.get();
    owner->setOnPointerMove([&](GUIElement*, const PointerEvent&) { ++owner->moves; return false; });
    owner->setOnPointerUp([&](GUIElement*, const PointerEvent&) { ++owner->ups; return false; });
    manager.addElement(std::move(ownerOwned));

    auto dragOwned = std::make_unique<Panel>(manager, 200, 10, 100, 100);
    Panel* drag = dragOwned.get();
    int dragDowns = 0;
    drag->setOnPointerDown([&](GUIElement*, const PointerEvent&) { ++dragDowns; return false; });
    manager.addElement(std::move(dragOwned));

    owner->captureMouse(true);
    REQUIRE(manager.getMouseCapture() == owner);

    // Pointer down on the other element while capture is held must route to
    // the capture owner and must not steal capture.
    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_RIGHT, 250, 50));
    REQUIRE(dragDowns == 0);
    REQUIRE(manager.getMouseCapture() == owner);

    manager.processEvent(helper.createMouseMotion(250, 50));
    REQUIRE(owner->moves == 1);

    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 250, 50));
    REQUIRE(owner->ups == 1);
}

TEST_CASE("Pointer callbacks - cursor shape resolution and overlay cursor",
          "[pointer_events][cursor]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto rootOwned = std::make_unique<Panel>(manager, 0, 0, 300, 200);
    Panel* root = rootOwned.get();
    root->setCursorShape(CursorShape::Move);
    auto childOwned = std::make_unique<Panel>(manager, 20, 20, 100, 100);
    Panel* child = childOwned.get();
    child->setCursorShape(CursorShape::Text);
    root->addChild(std::move(childOwned));
    manager.addElement(std::move(rootOwned));

    REQUIRE(root->getCursorShape() == CursorShape::Move);
    REQUIRE(child->getCursorShape() == CursorShape::Text);

    manager.processEvent(helper.createMouseMotion(50, 50));
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Text);
    REQUIRE(manager.getCursorShapeAt(50, 50) == CursorShape::Text);

    manager.processEvent(helper.createMouseMotion(200, 150));
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Move);
    REQUIRE(manager.getCursorShapeAt(200, 150) == CursorShape::Move);

    manager.processEvent(helper.createMouseMotion(400, 400));
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Default);

    // Disabled child is skipped; the enabled parent shape applies.
    child->setEnabled(false);
    manager.processEvent(helper.createMouseMotion(50, 50));
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Move);

    // Installed overlay Cursor widget: hovered shape remains queryable.
    child->setEnabled(true);
    auto cursorOwned = std::make_unique<Cursor>(manager);
    Cursor* overlayCursor = cursorOwned.get();
    manager.setCursor(std::move(cursorOwned));
    REQUIRE(manager.getCursor() == overlayCursor);
    manager.processEvent(helper.createMouseMotion(50, 50));
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Text);
    REQUIRE_FALSE(overlayCursor->isSystemCursor());
}

TEST_CASE("Pointer callbacks - legacy EventHook and onDragMove virtual still operate",
          "[pointer_events][legacy]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    class DragProbe : public GUIElement {
    public:
        DragProbe(GUIManager& m, int x, int y, int w, int h) : GUIElement(m, x, y, w, h) {}
        int dragMoves = 0;
        ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
        void draw(SDL_Renderer*) override {}
        bool handleSelf(const SDL_Event& e) override {
            GUIElement::handleSelf(e);
            if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                e.button.button == SDL_BUTTON_LEFT && contains(e.button.x, e.button.y)) {
                captureMouse(true);
                return true;
            }
            if (e.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                e.button.button == SDL_BUTTON_LEFT && hasMouseCapture()) {
                releaseMouse();
                return true;
            }
            return false;
        }
        bool onDragMove(int, int) override {
            ++dragMoves;
            return true;
        }
    };

    auto probeOwned = std::make_unique<DragProbe>(manager, 10, 10, 100, 100);
    DragProbe* probe = probeOwned.get();
    int hookCalls = 0;
    probe->setEventHook([&](const SDL_Event& e, int, int, void*) {
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) ++hookCalls;
        return false;
    });
    manager.addElement(std::move(probeOwned));

    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 20, 20));
    REQUIRE(hookCalls == 1);
    REQUIRE(probe->hasMouseCapture());
    manager.processEvent(helper.createMouseMotion(300, 300));
    REQUIRE(probe->dragMoves == 1); // virtual onDragMove still runs via capture
    manager.processEvent(mouseButton(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 300, 300));
    REQUIRE_FALSE(probe->hasMouseCapture());
}
