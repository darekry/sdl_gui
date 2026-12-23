#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/world_view.hpp"
#include "../src/button.hpp"
#include "../src/gui_manager.hpp"
#include "../src/widget_factory.hpp"
#include "../src/canvas2d.hpp"
#include "../src/theme.hpp"

#include <array>
#include <cmath>
#include <vector>

TEST_CASE("WorldView - construction", "[world_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("constructor defaults world to view size, camera at 0,0") {
        auto view = std::make_unique<WorldView>(manager, 10, 20, 400, 300);
        WorldView* ptr = view.get();
        manager.addElement(std::move(view));

        REQUIRE(ptr->getComponentTypeId() == ComponentType::WorldView);
        REQUIRE(ptr->getWorldWidth() == 400);
        REQUIRE(ptr->getWorldHeight() == 300);
        REQUIRE(ptr->getCamX() == 0);
        REQUIRE(ptr->getCamY() == 0);
        REQUIRE(ptr->getContent() != nullptr);
    }

    SECTION("setWorldSize stores size and clamps camera") {
        WorldView view(manager, 0, 0, 400, 300);
        view.setWorldSize(800, 600);
        REQUIRE(view.getWorldWidth() == 800);
        REQUIRE(view.getWorldHeight() == 600);
        view.setCamera(500, 500); // max is (400, 300)
        REQUIRE(view.getCamX() == 400);
        REQUIRE(view.getCamY() == 300);
        view.setWorldSize(2000, 2000);
        REQUIRE(view.getCamX() == 400);
        REQUIRE(view.getCamY() == 300);
    }

    SECTION("world smaller than view clamps camera to zero") {
        WorldView view(manager, 0, 0, 400, 300);
        view.setWorldSize(100, 100);
        view.setCamera(50, 50);
        REQUIRE(view.getCamX() == 0);
        REQUIRE(view.getCamY() == 0);
    }
    SECTION("all panels transparent — raw world layer stays visible") {
        auto view = std::make_unique<WorldView>(manager, 0, 0, 400, 300);
        WorldView* ptr = view.get();
        manager.addElement(std::move(view));

        static constexpr ElementState kStates[] = {
            ElementState::Normal, ElementState::Hover, ElementState::Pressed,
            ElementState::Disabled};
        for (ElementState state : kStates) {
            auto bg = ptr->getComposedStyle(state).backgroundColor;
            REQUIRE(bg.has_value());
            REQUIRE(bg->a == 0);
            auto contentBg =
                ptr->getContent()->getComposedStyle(state).backgroundColor;
            REQUIRE(contentBg.has_value());
            REQUIRE(contentBg->a == 0);
        }
    }
}

TEST_CASE("WorldView - camera and coords", "[world_view]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setCamera moves content to negative offset") {
        auto view = std::make_unique<WorldView>(manager, 0, 0, 400, 300);
        WorldView* ptr = view.get();
        manager.addElement(std::move(view));

        ptr->setWorldSize(800, 600);
        ptr->setCamera(100, 150);
        REQUIRE(ptr->getCamX() == 100);
        REQUIRE(ptr->getCamY() == 150);
        REQUIRE(ptr->getContent()->getX() == -100);
        REQUIRE(ptr->getContent()->getY() == -150);
    }

    SECTION("worldToScreen/screenToWorld round-trip") {
        WorldView view(manager, 0, 0, 400, 300);
        view.setWorldSize(800, 600);
        view.setCamera(100, 150);
        SDL_Point s = view.worldToScreen(500, 400);
        REQUIRE(s.x == 400);
        REQUIRE(s.y == 250);
        SDL_Point w = view.screenToWorld(s.x, s.y);
        REQUIRE(w.x == 500);
        REQUIRE(w.y == 400);
    }

    SECTION("panBy accumulates and clamps") {
        WorldView view(manager, 0, 0, 400, 300);
        view.setWorldSize(800, 600);
        view.panBy(1000, 0); // max X is 400
        REQUIRE(view.getCamX() == 400);
        view.panBy(-500, 0);
        REQUIRE(view.getCamX() == 0);
    }

    SECTION("centerOn puts world point in view center") {
        WorldView view(manager, 0, 0, 400, 300);
        view.setWorldSize(800, 600);
        view.centerOn(500, 400);
        REQUIRE(view.getCamX() == 300);
        REQUIRE(view.getCamY() == 250);
    }

    SECTION("world child keeps world coords, screen pos follows camera") {
        auto view = std::make_unique<WorldView>(manager, 0, 0, 400, 300);
        WorldView* ptr = view.get();
        manager.addElement(std::move(view));
        ptr->setWorldSize(800, 600);

        auto btn = std::make_unique<Button>(manager, 500, 400, 60, 30, "U");
        Button* btnPtr = btn.get();
        ptr->addWorldChild(std::move(btn));
        REQUIRE(btnPtr->getX() == 500);
        REQUIRE(btnPtr->getY() == 400);

        ptr->setCamera(100, 150);
        SDL_Point abs = btnPtr->getAbsolutePosition();
        REQUIRE(abs.x == 400);
        REQUIRE(abs.y == 250);
    }

    SECTION("widget factory builds WorldView with world size props") {
        WidgetProps props;
        props.w = 400;
        props.h = 300;
        props.contentWidth = 800;
        props.contentHeight = 600;
        auto wv = WidgetFactory::create(manager, "WorldView", props);
        REQUIRE(wv);
        REQUIRE(wv->getComponentTypeId() == ComponentType::WorldView);
        auto* view = static_cast<WorldView*>(wv.get());
        REQUIRE(view->getWorldWidth() == 800);
        REQUIRE(view->getWorldHeight() == 600);
    }
}

TEST_CASE("WorldView - focus outline respects viewport clip", "[world_view][render]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto view = std::make_unique<WorldView>(manager, 50, 50, 200, 200);
    WorldView* viewPtr = view.get();
    manager.addElement(std::move(view));
    viewPtr->setWorldSize(400, 400);

    auto btn = std::make_unique<Button>(manager, 0, 80, 100, 40, "edge");
    Button* btnPtr = btn.get();
    btnPtr->setBorderRadius(ElementState::Normal, 0);
    viewPtr->addWorldChild(std::move(btn));

    // Kamera 50px w prawo: przycisk (abs x 0..100) wystaje 50px za lewy
    // brzeg viewportu (50..250). Górna krawędź obrysu: y = 50+80 = 130.
    viewPtr->setCamera(50, 0);
    manager.setKeyboardFocus(btnPtr);
    manager.update();
    manager.cleanup();
    manager.render();

    auto readPixel = [&](int x, int y) {
        SDL_Rect r{x, y, 1, 1};
        SDL_Surface* surf = SDL_RenderReadPixels(helper.getRenderer(), &r);
        REQUIRE(surf != nullptr);
        auto result = readbackPixel(surf);
        SDL_DestroySurface(surf);
        return result;
    };

    SECTION("focus outline outside viewport is clipped away") {
        // (49,130): na górnej krawędzi obrysu, ale 1px na lewo od viewportu.
        // Przed fixem renderFocusOverlay rysował bez clipa → focus-blue.
        auto px = readPixel(49, 130);
        bool isFocusBlue = (px[0] == 0 && px[1] == 120 && px[2] == 215);
        REQUIRE(!isFocusBlue);
    }

    SECTION("focus outline inside viewport still draws (control)") {
        // (60,130): ten sam obrys, ale wewnątrz viewportu.
        auto px = readPixel(60, 130);
        REQUIRE(px[0] == 0);
        REQUIRE(px[1] == 120);
        REQUIRE(px[2] == 215);
    }
}


namespace world_view_test {

SDL_Event mouseButtonEvent(TestHelper& helper, SDL_EventType type, Uint8 button, int x, int y) {
    return helper.createMouseEvent(type, button, x, y);
}

SDL_Event wheelAt(TestHelper& helper, int x, int y, Sint32 dy, Sint32 dx = 0) {
    SDL_Event e = helper.createMouseWheel(dy, dx);
    e.wheel.mouse_x = static_cast<float>(x);
    e.wheel.mouse_y = static_cast<float>(y);
    return e;
}

std::array<Uint8, 4> readPixel(SDL_Renderer* renderer, int x, int y) {
    SDL_Rect r{x, y, 1, 1};
    SDL_Surface* surf = SDL_RenderReadPixels(renderer, &r);
    REQUIRE(surf != nullptr);
    auto result = readbackPixel(surf);
    SDL_DestroySurface(surf);
    return result;
}

void renderFrame(TestHelper& helper, GUIManager& manager) {
    manager.update();
    manager.cleanup();
    SDL_SetRenderDrawColor(helper.getRenderer(), 0, 0, 0, 255);
    SDL_RenderClear(helper.getRenderer());
    manager.render();
}

} // namespace world_view_test

TEST_CASE("WorldView - zoom clamping limits and ViewTransform", "[world_view][zoom]") {
    using namespace world_view_test;
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());

    WorldView view(manager, 0, 0, 400, 300);
    view.setWorldSize(2000, 2000);

    REQUIRE(view.getZoom() == Catch::Approx(1.0f));
    REQUIRE(view.getMinZoom() == Catch::Approx(0.25f));
    REQUIRE(view.getMaxZoom() == Catch::Approx(8.0f));
    REQUIRE(view.getViewTransform() == ViewTransform{1.0f, 0.0f, 0.0f});

    view.setCamera(100, 80);
    const ViewTransform vt = view.getViewTransform();
    REQUIRE(vt.scale == Catch::Approx(1.0f));
    REQUIRE(vt.offsetX == Catch::Approx(-100.0f));
    REQUIRE(vt.offsetY == Catch::Approx(-80.0f));
    const SDL_FPoint p = vt.worldToScreen(SDL_FPoint{250.0f, 140.0f});
    REQUIRE(p.x == Catch::Approx(150.0f));
    REQUIRE(p.y == Catch::Approx(60.0f));
    REQUIRE(view.worldToScreen(250, 140).x == 150);
    REQUIRE(view.worldToScreen(250, 140).y == 60);
    REQUIRE(view.screenToWorld(150, 60).x == 250);
    REQUIRE(view.screenToWorld(150, 60).y == 140);

    view.setZoom(100.0f);
    REQUIRE(view.getZoom() == Catch::Approx(8.0f));
    view.setZoom(0.001f);
    REQUIRE(view.getZoom() == Catch::Approx(0.25f));

    view.setZoomLimits(0.5f, 4.0f);
    REQUIRE(view.getMinZoom() == Catch::Approx(0.5f));
    REQUIRE(view.getMaxZoom() == Catch::Approx(4.0f));
    REQUIRE(view.getZoom() == Catch::Approx(0.5f));
    view.setZoom(10.0f);
    REQUIRE(view.getZoom() == Catch::Approx(4.0f));

    view.setZoomLimits(-2.0f, 1.0f);
    REQUIRE(view.getMinZoom() > 0.0f);
    REQUIRE(view.getMaxZoom() >= view.getMinZoom());

    view.setZoomLimits(3.0f, 1.0f);
    REQUIRE(view.getMinZoom() == Catch::Approx(3.0f));
    REQUIRE(view.getMaxZoom() == Catch::Approx(3.0f));
    REQUIRE(view.getZoom() == Catch::Approx(3.0f));
}

TEST_CASE("WorldView - zoomAt anchor invariance and coordinate roundtrip", "[world_view][zoom]") {
    using namespace world_view_test;
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    WorldView view(manager, 0, 0, 400, 300);
    view.setWorldSize(3000, 3000);
    view.setCamera(300, 200);
    view.setZoom(1.5f);

    const SDL_FPoint anchorWorld = view.getViewTransform().screenToWorld(SDL_FPoint{180.0f, 140.0f});
    view.zoomAt(180, 140, 1.8f);
    REQUIRE(view.getZoom() == Catch::Approx(2.7f));
    const SDL_FPoint mapped = view.getViewTransform().worldToScreen(anchorWorld);
    REQUIRE(mapped.x == Catch::Approx(180.0f).margin(0.01f));
    REQUIRE(mapped.y == Catch::Approx(140.0f).margin(0.01f));

    for (float zoom : {0.5f, 1.0f, 2.0f, 3.7f}) {
        view.setZoom(zoom);
        view.setCamera(123, 77);
        const SDL_FPoint world{321.0f, 234.0f};
        const SDL_FPoint screen = view.getViewTransform().worldToScreen(world);
        const SDL_FPoint back = view.getViewTransform().screenToWorld(screen);
        REQUIRE(back.x == Catch::Approx(world.x).margin(0.001f));
        REQUIRE(back.y == Catch::Approx(world.y).margin(0.001f));

        const SDL_Point si = view.worldToScreen(321, 234);
        const SDL_Point ri = view.screenToWorld(si.x, si.y);
        REQUIRE(std::abs(ri.x - 321) <= 1);
        REQUIRE(std::abs(ri.y - 234) <= 1);
    }

    // Exact legacy results at zoom == 1.
    view.setZoom(1.0f);
    view.setCamera(100, 150);
    const SDL_Point s = view.worldToScreen(500, 400);
    REQUIRE(s.x == 400);
    REQUIRE(s.y == 250);
    const SDL_Point w = view.screenToWorld(400, 250);
    REQUIRE(w.x == 500);
    REQUIRE(w.y == 400);
}

TEST_CASE("WorldView - zoomBy center and camera clamps", "[world_view][zoom]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    WorldView view(manager, 0, 0, 400, 300);
    view.setWorldSize(2000, 2000);
    view.setCamera(100, 50);

    const SDL_FPoint centerWorld = view.getViewTransform().screenToWorld(SDL_FPoint{200.0f, 150.0f});
    view.zoomBy(2.0f);
    REQUIRE(view.getZoom() == Catch::Approx(2.0f));
    REQUIRE(view.getCamX() == 200);
    REQUIRE(view.getCamY() == 125);
    const SDL_FPoint centerScreen = view.getViewTransform().worldToScreen(centerWorld);
    REQUIRE(centerScreen.x == Catch::Approx(200.0f).margin(0.01f));
    REQUIRE(centerScreen.y == Catch::Approx(150.0f).margin(0.01f));

    // At zoom 2 the camera max is (1800, 1850).
    view.setCamera(5000, 5000);
    REQUIRE(view.getCamX() == 1800);
    REQUIRE(view.getCamY() == 1850);

    // World shrink re-clamps: max = (500 - 200, 400 - 150).
    view.setWorldSize(500, 400);
    REQUIRE(view.getCamX() == 300);
    REQUIRE(view.getCamY() == 250);

    // Resize re-clamps: 800x600 view at zoom 2 over 2000x2000 -> (1600, 1700).
    view.setWorldSize(2000, 2000);
    view.setCamera(1800, 1850);
    view.setSize(800, 600);
    REQUIRE(view.getCamX() == 1600);
    REQUIRE(view.getCamY() == 1700);
}

TEST_CASE("WorldView - onCameraChanged callback and reentrancy", "[world_view][callback]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    WorldView view(manager, 0, 0, 400, 300);
    view.setWorldSize(800, 600);
    int calls = 0;
    WorldView* seen = nullptr;
    view.setOnCameraChanged([&](WorldView* v) {
        ++calls;
        seen = v;
    });
    REQUIRE(view.hasOnCameraChanged());

    view.setCamera(100, 100);
    REQUIRE(calls == 1);
    REQUIRE(seen == &view);
    view.setCamera(100, 100);
    REQUIRE(calls == 1);

    view.setZoom(2.0f);
    REQUIRE(calls == 2);
    view.setZoom(2.0f);
    REQUIRE(calls == 2);
    view.setZoom(100.0f); // clamps to 8
    REQUIRE(calls == 3);
    view.setZoom(100.0f);
    REQUIRE(calls == 3);

    view.setWorldSize(50, 50); // clamps camera
    REQUIRE(calls == 4);
    view.setWorldSize(50, 50);
    REQUIRE(calls == 4);

    // Reentrant mutation from the callback is delivered as a follow-up.
    int reentrantCalls = 0;
    bool once = false;
    view.setOnCameraChanged([&](WorldView* v) {
        ++reentrantCalls;
        if (!once) {
            once = true;
            v->setCamera(10, 10);
        }
    });
    view.setWorldSize(800, 600);
    view.setCamera(100, 100);
    REQUIRE(reentrantCalls == 2);
    REQUIRE(view.getCamX() == 10);
    REQUIRE(view.getCamY() == 10);
}

TEST_CASE("WorldView - pointer pan and wheel zoom gestures", "[world_view][gesture]") {
    using namespace world_view_test;
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(640, 480);

    auto viewOwned = std::make_unique<WorldView>(manager, 50, 40, 200, 150);
    WorldView* view = viewOwned.get();
    manager.addElement(std::move(viewOwned));
    view->setWorldSize(1000, 1000);
    view->setCamera(100, 100);

    SECTION("LMB drag on background pans and continues outside widget") {
        manager.processEvent(mouseButtonEvent(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 100, 100));
        REQUIRE(manager.getMouseCapture() == view);
        manager.processEvent(helper.createMouseMotion(60, 60));
        REQUIRE(view->getCamX() == 140);
        REQUIRE(view->getCamY() == 140);

        // Outside the widget bounds (view abs 50..250 x 40..190).
        manager.processEvent(helper.createMouseMotion(10, 10));
        REQUIRE(manager.getMouseCapture() == view);
        REQUIRE(view->getCamX() == 190);
        REQUIRE(view->getCamY() == 190);

        manager.processEvent(mouseButtonEvent(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 10, 10));
        REQUIRE(manager.getMouseCapture() == nullptr);
        manager.processEvent(helper.createMouseMotion(200, 200));
        REQUIRE(view->getCamX() == 190);
        REQUIRE(view->getCamY() == 190);
    }

    SECTION("middle button drag pans") {
        manager.processEvent(mouseButtonEvent(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_MIDDLE, 120, 100));
        REQUIRE(manager.getMouseCapture() == view);
        manager.processEvent(helper.createMouseMotion(100, 80));
        REQUIRE(view->getCamX() == 120);
        REQUIRE(view->getCamY() == 120);
        manager.processEvent(mouseButtonEvent(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_MIDDLE, 100, 80));
        REQUIRE(manager.getMouseCapture() == nullptr);
    }

    SECTION("wheel zooms at cursor and clamps") {
        const SDL_FPoint anchorBefore =
            view->getViewTransform().screenToWorld(SDL_FPoint{50.0f, 40.0f});
        manager.processEvent(wheelAt(helper, 100, 80, 1));
        REQUIRE(view->getZoom() == Catch::Approx(1.1f));
        const SDL_FPoint anchorAfter = view->getViewTransform().worldToScreen(anchorBefore);
        REQUIRE(anchorAfter.x == Catch::Approx(50.0f).margin(0.02f));
        REQUIRE(anchorAfter.y == Catch::Approx(40.0f).margin(0.02f));

        const float zoomedIn = view->getZoom();
        manager.processEvent(wheelAt(helper, 100, 80, -2));
        REQUIRE(view->getZoom() < zoomedIn);

        view->setZoomLimits(0.5f, 2.0f);
        view->setZoom(2.0f);
        manager.processEvent(wheelAt(helper, 100, 80, 10));
        REQUIRE(view->getZoom() == Catch::Approx(2.0f));
    }

    SECTION("custom wheel zoom factor") {
        view->setWheelZoomFactor(2.0f);
        REQUIRE(view->getWheelZoomFactor() == Catch::Approx(2.0f));
        manager.processEvent(wheelAt(helper, 100, 80, 1));
        REQUIRE(view->getZoom() == Catch::Approx(2.0f));
        view->setWheelZoomFactor(-1.0f);
        REQUIRE(view->getWheelZoomFactor() == Catch::Approx(2.0f));
    }

    SECTION("disabled gestures are ignored") {
        view->setPanByDragEnabled(false);
        REQUIRE_FALSE(view->isPanByDragEnabled());
        manager.processEvent(mouseButtonEvent(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 100, 100));
        REQUIRE(manager.getMouseCapture() == nullptr);
        manager.processEvent(helper.createMouseMotion(60, 60));
        REQUIRE(view->getCamX() == 100);
        REQUIRE(view->getCamY() == 100);
        manager.processEvent(mouseButtonEvent(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 60, 60));

        view->setWheelZoomEnabled(false);
        REQUIRE_FALSE(view->isWheelZoomEnabled());
        manager.processEvent(wheelAt(helper, 100, 80, 1));
        REQUIRE(view->getZoom() == Catch::Approx(1.0f));
        manager.processEvent(wheelAt(helper, 100, 80, -1));
        REQUIRE(view->getZoom() == Catch::Approx(1.0f));
    }

    SECTION("click on world child button is not a pan drag") {
        int clicks = 0;
        auto btn = std::make_unique<Button>(manager, 120, 120, 60, 40, "B");
        Button* btnPtr = btn.get();
        btnPtr->setOnClickCallback([&clicks](GUIElement*) { ++clicks; });
        view->addWorldChild(std::move(btn));

        // Button abs = view (50,40) + content (-100,-100) + world (120,120) = (70,60).
        REQUIRE(btnPtr->getAbsolutePosition().x == 70);
        REQUIRE(btnPtr->getAbsolutePosition().y == 60);

        manager.processEvent(mouseButtonEvent(helper, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 80, 70));
        REQUIRE(manager.getMouseCapture() != view);
        REQUIRE(view->getCamX() == 100);
        manager.processEvent(helper.createMouseMotion(90, 75));
        manager.processEvent(mouseButtonEvent(helper, SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 90, 75));
        REQUIRE(view->getCamX() == 100);
        REQUIRE(view->getCamY() == 100);
        REQUIRE(clicks == 1);
    }
}

TEST_CASE("WorldView - Canvas2D content transform and resize", "[world_view][canvas][pixel]") {
    using namespace world_view_test;
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto viewOwned = std::make_unique<WorldView>(manager, 10, 10, 200, 150);
    WorldView* view = viewOwned.get();
    manager.addElement(std::move(viewOwned));
    view->setWorldSize(1000, 1000);
    view->setCamera(100, 100);
    view->setZoom(2.0f);

    Canvas2D* canvas = view->createCanvasContent();
    REQUIRE(canvas != nullptr);
    REQUIRE(view->getCanvasContent() == canvas);
    REQUIRE(canvas->getX() == 0);
    REQUIRE(canvas->getY() == 0);
    REQUIRE(canvas->getWidth() == 200);
    REQUIRE(canvas->getHeight() == 150);
    REQUIRE(canvas->getViewTransform() == view->getViewTransform());

    const auto bg = canvas->getComposedStyle(ElementState::Normal).backgroundColor;
    REQUIRE(bg.has_value());
    REQUIRE(bg->a == 0);

    canvas->fillRect(150, 120, 10, 10, SDL_Color{255, 0, 0, 255});
    // world (150,120) -> view-local ((150-100)*2, (120-100)*2) = (100,40)
    REQUIRE(view->worldToScreen(150, 120).x == 100);
    REQUIRE(view->worldToScreen(150, 120).y == 40);

    renderFrame(helper, manager);
    auto inside = readPixel(helper.getRenderer(), 10 + 100 + 3, 10 + 40 + 3);
    REQUIRE(inside[0] == 255);
    REQUIRE(inside[1] == 0);
    REQUIRE(inside[2] == 0);
    auto empty = readPixel(helper.getRenderer(), 10 + 50, 10 + 50);
    REQUIRE(empty[0] == 0);
    REQUIRE(empty[1] == 0);
    REQUIRE(empty[2] == 0);

    // Camera change updates the canvas transform and pixel alignment.
    canvas->clear();
    view->setCamera(120, 100);
    REQUIRE(canvas->getViewTransform() == view->getViewTransform());
    canvas->fillRect(150, 120, 10, 10, SDL_Color{0, 255, 0, 255});
    renderFrame(helper, manager);
    auto moved = readPixel(helper.getRenderer(), 10 + 60 + 2, 10 + 40 + 2);
    REQUIRE(moved[1] == 255);
    REQUIRE(moved[0] == 0);

    // Resize updates the canvas size and keeps the transform in sync.
    view->setSize(120, 80);
    REQUIRE(canvas->getWidth() == 120);
    REQUIRE(canvas->getHeight() == 80);
    REQUIRE(canvas->getX() == 0);
    REQUIRE(canvas->getY() == 0);
    REQUIRE(canvas->getViewTransform() == view->getViewTransform());
}

TEST_CASE("WorldView - legacy world child 1:1 at zoom 1 with canvas content", "[world_view][canvas]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());

    auto viewOwned = std::make_unique<WorldView>(manager, 0, 0, 400, 300);
    WorldView* view = viewOwned.get();
    manager.addElement(std::move(viewOwned));
    view->setWorldSize(800, 600);
    view->setCamera(100, 150);

    auto btn = std::make_unique<Button>(manager, 500, 400, 60, 30, "U");
    Button* btnPtr = btn.get();
    view->addWorldChild(std::move(btn));
    Canvas2D* canvas = view->createCanvasContent();

    const SDL_Point abs = btnPtr->getAbsolutePosition();
    REQUIRE(abs.x == 400);
    REQUIRE(abs.y == 250);
    REQUIRE(view->worldToScreen(500, 400).x == 400);
    REQUIRE(view->worldToScreen(500, 400).y == 250);
    REQUIRE(canvas->getViewTransform() == view->getViewTransform());
    const SDL_FPoint mapped = canvas->getViewTransform().worldToScreen(SDL_FPoint{500.0f, 400.0f});
    REQUIRE(mapped.x == Catch::Approx(400.0f));
    REQUIRE(mapped.y == Catch::Approx(250.0f));
}
