#if defined(__clang__)
#pragma clang diagnostic ignored "-Wcounter-extension"
#endif

#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/canvas2d.hpp"
#include "../src/gui_manager.hpp"
#include "../src/theme.hpp"

#include <array>
#include <vector>

namespace canvas2d_test {

struct Canvas2DTest : public Canvas2D {
    using Canvas2D::Canvas2D;
    using Canvas2D::drawDirect;
};

inline void renderFrame(TestHelper& helper, GUIManager& manager) {
    manager.update();
    manager.cleanup();
    SDL_SetRenderDrawColor(helper.getRenderer(), 0, 0, 0, 255);
    SDL_RenderClear(helper.getRenderer());
    manager.render();
}

inline std::array<Uint8, 4> readPixel(SDL_Renderer* renderer, int x, int y) {
    SDL_Rect r{x, y, 1, 1};
    SDL_Surface* surf = SDL_RenderReadPixels(renderer, &r);
    REQUIRE(surf != nullptr);
    auto result = readbackPixel(surf);
    SDL_DestroySurface(surf);
    return result;
}

inline void makeTransparentGradient(Canvas2D* canvas) {
    canvas->setBackgroundColor(ElementState::Normal, SDL_Color{0, 0, 0, 0});
    canvas->setBorder(ElementState::Normal, SDL_Color{0, 0, 0, 0}, 0);
}

inline SDL_Color rgb(int r, int g, int b) {
    return SDL_Color{static_cast<Uint8>(r), static_cast<Uint8>(g), static_cast<Uint8>(b), 255};
}

} // namespace canvas2d_test

using namespace canvas2d_test;

TEST_CASE("Canvas2D - component type and command retention", "[canvas2d]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2D>(manager, 10, 20, 100, 50);
    Canvas2D* ptr = canvas.get();
    manager.addElement(std::move(canvas));

    REQUIRE(ptr->getComponentTypeId() == ComponentType::Canvas2D);
    REQUIRE(componentTypeFromString("Canvas2D") == ComponentType::Canvas2D);
    REQUIRE(componentTypeToString(ComponentType::Canvas2D) == "Canvas2D");
    REQUIRE(ptr->supportsBevel());
    REQUIRE(ptr->getCommandCount() == 0);
    REQUIRE_FALSE(ptr->hasCommands());
    REQUIRE(ptr->commandsDirty());

    const auto tex = helper.makeStubTexture(4, 4);
    const std::array<SDL_FPoint, 3> pts{{{0, 0}, {5, 0}, {5, 5}}};
    ptr->fillRect(0, 0, 10, 10, rgb(255, 0, 0));
    ptr->strokeRect(0, 0, 10, 10, rgb(0, 255, 0));
    ptr->line(0, 0, 10, 10, rgb(0, 0, 255));
    ptr->polyline(pts, rgb(255, 255, 0));
    ptr->text(0, 0, "hi", rgb(0, 0, 0));
    ptr->image(0, 0, 4, 4, "some_stub_path.png");
    ptr->image(0, 0, 4, 4, tex);
    ptr->pushClip(0, 0, 10, 10);
    ptr->popClip();
    ptr->pushTransform(1.0f, 2.0f);
    ptr->popTransform();

    REQUIRE(ptr->getCommandCount() == 11);
    REQUIRE(ptr->hasCommands());

    renderFrame(helper, manager);
    REQUIRE_FALSE(ptr->commandsDirty());

    ptr->fillRect(0, 0, 1, 1, rgb(255, 255, 255));
    REQUIRE(ptr->commandsDirty());
    REQUIRE(ptr->getCommandCount() == 12);

    ptr->clear();
    REQUIRE(ptr->getCommandCount() == 0);
    REQUIRE_FALSE(ptr->hasCommands());
    REQUIRE(ptr->commandsDirty());

    ptr->markCommandsDirty();
    renderFrame(helper, manager);
    REQUIRE_FALSE(ptr->commandsDirty());

    ptr->invalidateCommands();
    REQUIRE(ptr->commandsDirty());
}

TEST_CASE("Canvas2D - fillRect and chrome pixels", "[canvas2d][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2D>(manager, 20, 30, 100, 80);
    Canvas2D* ptr = canvas.get();
    makeTransparentGradient(ptr);
    ptr->fillRect(10, 15, 30, 20, rgb(255, 0, 0));
    manager.addElement(std::move(canvas));

    renderFrame(helper, manager);

    auto inside = readPixel(helper.getRenderer(), 35, 50);
    REQUIRE(inside[0] == 255);
    REQUIRE(inside[1] == 0);
    REQUIRE(inside[2] == 0);
    REQUIRE(inside[3] == 255);

    auto leftOutside = readPixel(helper.getRenderer(), 29, 50);
    REQUIRE(leftOutside[0] == 0);
    REQUIRE(leftOutside[1] == 0);
    REQUIRE(leftOutside[2] == 0);

    auto topOutside = readPixel(helper.getRenderer(), 35, 44);
    REQUIRE(topOutside[0] == 0);

    auto edge = readPixel(helper.getRenderer(), 30, 45);
    REQUIRE(edge[0] == 255);

    SECTION("Panel style background and border are drawn at absolute position") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto chrome = std::make_unique<Canvas2D>(manager2, 40, 50, 60, 40);
        chrome->setBackgroundColor(ElementState::Normal, rgb(10, 20, 30));
        chrome->setBorder(ElementState::Normal, rgb(200, 100, 50), 2);
        chrome->setBorderRadius(ElementState::Normal, 0);
        manager2.addElement(std::move(chrome));

        renderFrame(helper2, manager2);

        auto center = readPixel(helper2.getRenderer(), 70, 70);
        REQUIRE(center[0] == 10);
        REQUIRE(center[1] == 20);
        REQUIRE(center[2] == 30);

        auto border = readPixel(helper2.getRenderer(), 40, 70);
        REQUIRE(border[0] == 200);
        REQUIRE(border[1] == 100);
        REQUIRE(border[2] == 50);
    }
}

TEST_CASE("Canvas2D - strokeRect pixels", "[canvas2d][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2D>(manager, 20, 20, 100, 80);
    Canvas2D* ptr = canvas.get();
    makeTransparentGradient(ptr);
    ptr->strokeRect(10, 10, 40, 30, rgb(0, 255, 0), 2.0f);
    manager.addElement(std::move(canvas));

    renderFrame(helper, manager);

    auto topLeft = readPixel(helper.getRenderer(), 30, 30);
    REQUIRE(topLeft[0] == 0);
    REQUIRE(topLeft[1] == 255);
    REQUIRE(topLeft[2] == 0);

    auto topEdge = readPixel(helper.getRenderer(), 50, 30);
    REQUIRE(topEdge[1] == 255);
    REQUIRE(topEdge[0] == 0);

    auto rightEdge = readPixel(helper.getRenderer(), 68, 45);
    REQUIRE(rightEdge[1] == 255);
    auto rightOutside = readPixel(helper.getRenderer(), 70, 45);
    REQUIRE(rightOutside[1] == 0);

    auto bottomEdge = readPixel(helper.getRenderer(), 50, 58);
    REQUIRE(bottomEdge[1] == 255);
    auto bottomOutside = readPixel(helper.getRenderer(), 50, 61);
    REQUIRE(bottomOutside[1] == 0);

    auto interior = readPixel(helper.getRenderer(), 50, 45);
    REQUIRE(interior[0] == 0);
    REQUIRE(interior[1] == 0);
    REQUIRE(interior[2] == 0);

    SECTION("thickness larger than half rect fills it") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto filled = std::make_unique<Canvas2D>(manager2, 10, 10, 40, 40);
        Canvas2D* p = filled.get();
        makeTransparentGradient(p);
        p->strokeRect(5, 5, 10, 10, rgb(255, 255, 0), 10.0f);
        manager2.addElement(std::move(filled));

        renderFrame(helper2, manager2);
        auto px = readPixel(helper2.getRenderer(), 20, 20);
        REQUIRE(px[0] == 255);
        REQUIRE(px[1] == 255);
        REQUIRE(px[2] == 0);
    }
}

TEST_CASE("Canvas2D - line and polyline pixels", "[canvas2d][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(480, 360);

    auto canvas = std::make_unique<Canvas2D>(manager, 10, 10, 200, 150);
    Canvas2D* ptr = canvas.get();
    makeTransparentGradient(ptr);
    ptr->line(10, 15, 60, 15, rgb(0, 0, 255), 1.0f);
    ptr->line(10, 40, 60, 40, rgb(255, 255, 0), 2.0f);
    manager.addElement(std::move(canvas));

    renderFrame(helper, manager);

    bool foundThinLine = false;
    for (int y = 23; y <= 27; ++y) {
        auto px = readPixel(helper.getRenderer(), 40, y);
        if (px[0] == 0 && px[1] == 0 && px[2] == 255) {
            foundThinLine = true;
        }
    }
    REQUIRE(foundThinLine);

    auto thickCenter = readPixel(helper.getRenderer(), 40, 49);
    REQUIRE(thickCenter[0] == 255);
    REQUIRE(thickCenter[1] == 255);
    REQUIRE(thickCenter[2] == 0);

    auto thickSecondRow = readPixel(helper.getRenderer(), 40, 50);
    REQUIRE(thickSecondRow[0] == 255);
    REQUIRE(thickSecondRow[1] == 255);
    REQUIRE(thickSecondRow[2] == 0);

    auto away = readPixel(helper.getRenderer(), 40, 40);
    REQUIRE(away[0] == 0);
    REQUIRE(away[1] == 0);
    REQUIRE(away[2] == 0);
}

TEST_CASE("Canvas2D - polyline open and closed", "[canvas2d][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2D>(manager, 10, 10, 100, 100);
    Canvas2D* ptr = canvas.get();
    makeTransparentGradient(ptr);
    const std::array<SDL_FPoint, 4> rectPoints{{{5.0f, 5.0f}, {35.0f, 5.0f}, {35.0f, 25.0f}, {5.0f, 25.0f}}};
    ptr->polyline(rectPoints, rgb(255, 0, 255), 2.0f, true);
    manager.addElement(std::move(canvas));

    renderFrame(helper, manager);

    bool topDrawn = false;
    bool rightDrawn = false;
    bool bottomDrawn = false;
    bool leftDrawn = false;
    auto check = [&](int x, int y) {
        auto px = readPixel(helper.getRenderer(), x, y);
        return px[0] == 255 && px[1] == 0 && px[2] == 255;
    };
    for (int y = 12; y <= 17; ++y) {
        if (check(30, y)) topDrawn = true;
    }
    for (int x = 42; x <= 47; ++x) {
        if (check(x, 30)) rightDrawn = true;
    }
    for (int y = 32; y <= 37; ++y) {
        if (check(30, y)) bottomDrawn = true;
    }
    for (int x = 12; x <= 17; ++x) {
        if (check(x, 30)) leftDrawn = true;
    }
    REQUIRE(topDrawn);
    REQUIRE(rightDrawn);
    REQUIRE(bottomDrawn);
    REQUIRE(leftDrawn);

    auto interior = readPixel(helper.getRenderer(), 30, 30);
    REQUIRE(interior[0] == 0);
    REQUIRE(interior[1] == 0);
    REQUIRE(interior[2] == 0);

    SECTION("open polyline omits closing segment") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto open = std::make_unique<Canvas2D>(manager2, 10, 10, 100, 100);
        Canvas2D* p = open.get();
        makeTransparentGradient(p);
        p->polyline(rectPoints, rgb(255, 0, 255), 2.0f, false);
        manager2.addElement(std::move(open));

        renderFrame(helper2, manager2);
        bool leftSegment = false;
        for (int x = 12; x <= 17; ++x) {
            auto px = readPixel(helper2.getRenderer(), x, 30);
            if (px[0] == 255 && px[1] == 0 && px[2] == 255) {
                leftSegment = true;
            }
        }
        REQUIRE_FALSE(leftSegment);
    }
}

TEST_CASE("Canvas2D - clip stack", "[canvas2d][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2D>(manager, 10, 10, 100, 100);
    Canvas2D* ptr = canvas.get();
    makeTransparentGradient(ptr);
    ptr->fillRect(0, 0, 100, 100, rgb(255, 0, 0));
    ptr->pushClip(0, 0, 20, 20);
    ptr->fillRect(0, 0, 100, 100, rgb(0, 0, 255));
    ptr->popClip();
    ptr->fillRect(0, 50, 10, 10, rgb(0, 255, 0));
    manager.addElement(std::move(canvas));

    renderFrame(helper, manager);

    auto insideClip = readPixel(helper.getRenderer(), 15, 15);
    REQUIRE(insideClip[0] == 0);
    REQUIRE(insideClip[1] == 0);
    REQUIRE(insideClip[2] == 255);

    auto outsideClip = readPixel(helper.getRenderer(), 60, 30);
    REQUIRE(outsideClip[0] == 255);
    REQUIRE(outsideClip[1] == 0);
    REQUIRE(outsideClip[2] == 0);

    auto afterPop = readPixel(helper.getRenderer(), 12, 65);
    REQUIRE(afterPop[0] == 0);
    REQUIRE(afterPop[1] == 255);
    REQUIRE(afterPop[2] == 0);

    SECTION("nested clips intersect") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto nested = std::make_unique<Canvas2D>(manager2, 10, 10, 100, 100);
        Canvas2D* p = nested.get();
        makeTransparentGradient(p);
        p->fillRect(0, 0, 100, 100, rgb(255, 0, 0));
        p->pushClip(0, 0, 50, 50);
        p->pushClip(40, 40, 50, 50);
        p->fillRect(0, 0, 100, 100, rgb(0, 0, 255));
        p->popClip();
        p->popClip();
        manager2.addElement(std::move(nested));

        renderFrame(helper2, manager2);

        auto both = readPixel(helper2.getRenderer(), 55, 55);
        REQUIRE(both[2] == 255);
        REQUIRE(both[0] == 0);

        auto onlyFirst = readPixel(helper2.getRenderer(), 30, 30);
        REQUIRE(onlyFirst[0] == 255);
        REQUIRE(onlyFirst[2] == 0);

        auto neither = readPixel(helper2.getRenderer(), 75, 75);
        REQUIRE(neither[0] == 255);
        REQUIRE(neither[2] == 0);
    }

    SECTION("pushClip is transform-aware") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto transformed = std::make_unique<Canvas2D>(manager2, 10, 10, 100, 100);
        Canvas2D* p = transformed.get();
        makeTransparentGradient(p);
        p->fillRect(0, 0, 100, 100, rgb(255, 0, 0));
        p->pushTransform(20, 20);
        p->pushClip(0, 0, 10, 10);
        p->fillRect(0, 0, 100, 100, rgb(0, 255, 0));
        p->popClip();
        p->popTransform();
        manager2.addElement(std::move(transformed));

        renderFrame(helper2, manager2);

        auto inside = readPixel(helper2.getRenderer(), 10 + 25, 10 + 25);
        REQUIRE(inside[1] == 255);
        REQUIRE(inside[0] == 0);

        auto outside = readPixel(helper2.getRenderer(), 10 + 5, 10 + 5);
        REQUIRE(outside[0] == 255);
        REQUIRE(outside[1] == 0);
    }

    SECTION("unbalanced popClip is safe") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto unbalanced = std::make_unique<Canvas2D>(manager2, 10, 10, 100, 100);
        Canvas2D* p = unbalanced.get();
        makeTransparentGradient(p);
        p->popClip();
        p->fillRect(0, 0, 20, 20, rgb(0, 255, 0));
        manager2.addElement(std::move(unbalanced));

        renderFrame(helper2, manager2);
        auto px = readPixel(helper2.getRenderer(), 15, 15);
        REQUIRE(px[1] == 255);
    }
}

TEST_CASE("Canvas2D - transform translation and scale", "[canvas2d][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2D>(manager, 10, 10, 200, 200);
    Canvas2D* ptr = canvas.get();
    makeTransparentGradient(ptr);
    ptr->pushTransform(20, 30);
    ptr->fillRect(0, 0, 10, 10, rgb(255, 0, 0));
    ptr->popTransform();
    ptr->fillRect(0, 0, 5, 5, rgb(0, 0, 255));
    manager.addElement(std::move(canvas));

    renderFrame(helper, manager);

    auto translated = readPixel(helper.getRenderer(), 10 + 25, 10 + 35);
    REQUIRE(translated[0] == 255);
    REQUIRE(translated[1] == 0);
    REQUIRE(translated[2] == 0);

    auto untranslated = readPixel(helper.getRenderer(), 10 + 2, 10 + 2);
    REQUIRE(untranslated[2] == 255);
    REQUIRE(untranslated[0] == 0);

    auto aboveTranslated = readPixel(helper.getRenderer(), 10 + 25, 10 + 15);
    REQUIRE(aboveTranslated[0] == 0);
    REQUIRE(aboveTranslated[1] == 0);
    REQUIRE(aboveTranslated[2] == 0);

    SECTION("scale scales geometry and thickness") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto scaled = std::make_unique<Canvas2D>(manager2, 10, 10, 200, 200);
        Canvas2D* p = scaled.get();
        makeTransparentGradient(p);
        p->fillRect(0, 0, 200, 200, rgb(0, 0, 0));
        p->pushTransform(10, 10, 2.0f, 2.0f);
        p->fillRect(5, 5, 10, 10, rgb(0, 255, 0));
        p->strokeRect(25, 5, 10, 10, rgb(255, 255, 0), 1.0f);
        p->popTransform();
        manager2.addElement(std::move(scaled));

        renderFrame(helper2, manager2);

        auto inside = readPixel(helper2.getRenderer(), 10 + 25, 10 + 25);
        REQUIRE(inside[1] == 255);
        REQUIRE(inside[0] == 0);

        auto leftOfScaled = readPixel(helper2.getRenderer(), 10 + 18, 10 + 25);
        REQUIRE(leftOfScaled[1] == 0);

        auto rightOfScaled = readPixel(helper2.getRenderer(), 10 + 42, 10 + 25);
        REQUIRE(rightOfScaled[1] == 0);

        auto strokeThickness = readPixel(helper2.getRenderer(), 10 + 78, 10 + 30);
        REQUIRE(strokeThickness[0] == 255);
        REQUIRE(strokeThickness[1] == 255);
        REQUIRE(strokeThickness[2] == 0);

        auto strokeThicknessSecond = readPixel(helper2.getRenderer(), 10 + 79, 10 + 30);
        REQUIRE(strokeThicknessSecond[0] == 255);
        REQUIRE(strokeThicknessSecond[1] == 255);
    }

    SECTION("nested transforms compose") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto nested = std::make_unique<Canvas2D>(manager2, 10, 10, 200, 200);
        Canvas2D* p = nested.get();
        makeTransparentGradient(p);
        p->pushTransform(10, 0, 2.0f, 2.0f);
        p->pushTransform(5, 5, 1.0f, 1.0f);
        p->fillRect(0, 0, 5, 5, rgb(255, 0, 255));
        p->popTransform();
        p->popTransform();
        manager2.addElement(std::move(nested));

        renderFrame(helper2, manager2);

        auto px = readPixel(helper2.getRenderer(), 10 + 10 + 5 * 2 + 2, 10 + 0 + 5 * 2 + 2);
        REQUIRE(px[0] == 255);
        REQUIRE(px[2] == 255);
    }
}

TEST_CASE("Canvas2D - opacity and alpha", "[canvas2d][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2D>(manager, 10, 10, 120, 120);
    Canvas2D* ptr = canvas.get();
    makeTransparentGradient(ptr);
    ptr->fillRect(10, 10, 40, 40, rgb(255, 0, 0), 0.5f);
    ptr->fillRect(60, 10, 40, 40, SDL_Color{0, 255, 0, 128}, 1.0f);
    ptr->fillRect(10, 60, 40, 40, rgb(0, 0, 255), 0.0f);
    manager.addElement(std::move(canvas));

    renderFrame(helper, manager);

    auto half = readPixel(helper.getRenderer(), 25, 25);
    REQUIRE(half[0] >= 120);
    REQUIRE(half[0] <= 135);
    REQUIRE(half[1] == 0);
    REQUIRE(half[2] == 0);

    auto alphaColor = readPixel(helper.getRenderer(), 75, 25);
    REQUIRE(alphaColor[1] >= 120);
    REQUIRE(alphaColor[1] <= 135);
    REQUIRE(alphaColor[0] == 0);

    auto zeroOpacity = readPixel(helper.getRenderer(), 25, 75);
    REQUIRE(zeroOpacity[2] == 0);

    SECTION("widget effective opacity combines with command opacity") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto faded = std::make_unique<Canvas2D>(manager2, 10, 10, 80, 80);
        Canvas2D* p = faded.get();
        makeTransparentGradient(p);
        p->setOpacity(0.5f);
        p->fillRect(0, 0, 40, 40, rgb(255, 0, 0), 1.0f);
        manager2.addElement(std::move(faded));

        renderFrame(helper2, manager2);
        auto px = readPixel(helper2.getRenderer(), 25, 25);
        REQUIRE(px[0] >= 120);
        REQUIRE(px[0] <= 135);

        renderFrame(helper2, manager2);
    }

    SECTION("effective opacity inherits from parent") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto parent = std::make_unique<Panel>(manager2, 10, 10, 120, 120);
        parent->setBackgroundColor(ElementState::Normal, SDL_Color{0, 0, 0, 0});
        parent->setBorder(ElementState::Normal, SDL_Color{0, 0, 0, 0}, 0);
        parent->setOpacity(0.5f);
        auto child = std::make_unique<Canvas2D>(manager2, 0, 0, 100, 100);
        Canvas2D* cp = child.get();
        makeTransparentGradient(cp);
        cp->fillRect(0, 0, 50, 50, rgb(0, 0, 255));
        parent->addChild(std::move(child));
        manager2.addElement(std::move(parent));

        renderFrame(helper2, manager2);
        auto px = readPixel(helper2.getRenderer(), 30, 30);
        REQUIRE(px[2] >= 120);
        REQUIRE(px[2] <= 135);
        REQUIRE(px[0] == 0);
    }
}

TEST_CASE("Canvas2D - onPaint callback", "[canvas2d]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2D>(manager, 10, 10, 80, 80);
    Canvas2D* ptr = canvas.get();
    makeTransparentGradient(ptr);
    manager.addElement(std::move(canvas));

    int paintCount = 0;
    ptr->setOnPaint([&paintCount](Canvas2D* c) {
        ++paintCount;
        c->clear();
        c->fillRect(0, 0, 20, 20, rgb(0, 255, 0));
    });
    REQUIRE(ptr->hasOnPaintCallback());

    renderFrame(helper, manager);
    REQUIRE(paintCount == 1);
    auto green = readPixel(helper.getRenderer(), 15, 15);
    REQUIRE(green[1] == 255);
    REQUIRE(green[0] == 0);

    renderFrame(helper, manager);
    REQUIRE(paintCount == 1);

    ptr->markCommandsDirty();
    renderFrame(helper, manager);
    REQUIRE(paintCount == 2);

    ptr->clear();
    renderFrame(helper, manager);
    REQUIRE(paintCount == 3);

    ptr->fillRect(30, 30, 10, 10, rgb(255, 0, 0));
    renderFrame(helper, manager);
    REQUIRE(paintCount == 4);
    renderFrame(helper, manager);
    REQUIRE(paintCount == 4);

    SECTION("setOnRebuild alias triggers the callback") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto reb = std::make_unique<Canvas2D>(manager2, 10, 10, 80, 80);
        Canvas2D* p = reb.get();
        makeTransparentGradient(p);
        manager2.addElement(std::move(reb));

        int rebuilds = 0;
        p->setOnRebuild([&rebuilds](Canvas2D* c) {
            ++rebuilds;
            c->clear();
            c->fillRect(0, 0, 10, 10, rgb(255, 0, 0));
        });

        renderFrame(helper2, manager2);
        REQUIRE(rebuilds == 1);
        auto px = readPixel(helper2.getRenderer(), 15, 15);
        REQUIRE(px[0] == 255);
    }

    SECTION("commands rebuilt inside the callback do not re-trigger every frame") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto selfDirty = std::make_unique<Canvas2D>(manager2, 10, 10, 80, 80);
        Canvas2D* p = selfDirty.get();
        makeTransparentGradient(p);
        manager2.addElement(std::move(selfDirty));

        int calls = 0;
        p->setOnPaint([&calls](Canvas2D* c) {
            ++calls;
            c->fillRect(0, 0, 5, 5, rgb(255, 255, 255));
            c->markCommandsDirty();
        });

        renderFrame(helper2, manager2);
        REQUIRE(calls == 1);
        renderFrame(helper2, manager2);
        REQUIRE(calls == 1);
    }
}

TEST_CASE("Canvas2D - text and image commands", "[canvas2d][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2D>(manager, 10, 10, 200, 160);
    Canvas2D* ptr = canvas.get();
    ptr->setBackgroundColor(ElementState::Normal, rgb(255, 255, 255));
    ptr->setBorder(ElementState::Normal, SDL_Color{0, 0, 0, 0}, 0);
    ptr->text(5, 5, "Hello", rgb(0, 0, 0));
    ptr->text(5, 40, "Hello", rgb(0, 0, 0), 18, "assets/fonts/font.ttf");
    auto stub = helper.makeStubTexture(8, 8, 255, 0, 0, 255);
    helper.primeTextureAs("canvas2d_stub.png", stub);
    ptr->image(120, 5, 8, 8, "canvas2d_stub.png");
    ptr->image(120, 30, 8, 8, stub);
    ptr->image(120, 60, 20, 20, "canvas2d_missing_file_xyz.png");
    manager.addElement(std::move(canvas));

    renderFrame(helper, manager);

    bool textPixels = false;
    for (int y = 15; y < 35 && !textPixels; ++y) {
        for (int x = 15; x < 120; ++x) {
            auto px = readPixel(helper.getRenderer(), x, y);
            if (px[0] < 100 && px[1] < 100 && px[2] < 100) {
                textPixels = true;
                break;
            }
        }
    }
    REQUIRE(textPixels);

    auto pathImage = readPixel(helper.getRenderer(), 130, 15);
    REQUIRE(pathImage[0] == 255);
    REQUIRE(pathImage[1] == 0);
    REQUIRE(pathImage[2] == 0);

    auto sharedImage = readPixel(helper.getRenderer(), 130, 40);
    REQUIRE(sharedImage[0] == 255);
    REQUIRE(sharedImage[1] == 0);
    REQUIRE(sharedImage[2] == 0);

    auto missing = readPixel(helper.getRenderer(), 175, 80);
    REQUIRE(missing[0] == 255);
    REQUIRE(missing[1] == 255);
    REQUIRE(missing[2] == 255);

    renderFrame(helper, manager);
    REQUIRE(ptr->getCommandCount() == 5);

    SECTION("image respects transform scale") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto scaled = std::make_unique<Canvas2D>(manager2, 10, 10, 100, 100);
        Canvas2D* p = scaled.get();
        makeTransparentGradient(p);
        auto tex = helper2.makeStubTexture(4, 4, 0, 255, 0, 255);
        p->pushTransform(20, 10, 2.0f, 2.0f);
        p->image(0, 0, 4, 4, tex);
        p->popTransform();
        manager2.addElement(std::move(scaled));

        renderFrame(helper2, manager2);
        auto inside = readPixel(helper2.getRenderer(), 10 + 24, 10 + 14);
        REQUIRE(inside[1] == 255);
        REQUIRE(inside[0] == 0);

        auto outside = readPixel(helper2.getRenderer(), 10 + 5, 10 + 5);
        REQUIRE(outside[1] == 0);
    }

    SECTION("text respects transform translation") {
        TestHelper helper2;
        GUIManager& manager2 = helper2.getManager();
        manager2.setTheme(Theme::createDefaultTheme());
        manager2.handleResize(320, 240);

        auto moved = std::make_unique<Canvas2D>(manager2, 10, 10, 200, 100);
        Canvas2D* p = moved.get();
        p->setBackgroundColor(ElementState::Normal, rgb(255, 255, 255));
        p->setBorder(ElementState::Normal, SDL_Color{0, 0, 0, 0}, 0);
        p->pushTransform(60, 0);
        p->text(0, 0, "M", rgb(0, 0, 0), 16, "assets/fonts/font.ttf");
        p->popTransform();
        manager2.addElement(std::move(moved));

        renderFrame(helper2, manager2);
        bool leftText = false;
        bool rightText = false;
        for (int y = 13; y < 36; ++y) {
            for (int x = 12; x < 60; ++x) {
                auto px = readPixel(helper2.getRenderer(), x, y);
                if (px[0] < 100 && px[1] < 100 && px[2] < 100) {
                    leftText = true;
                }
            }
            for (int x = 80; x < 140; ++x) {
                auto px = readPixel(helper2.getRenderer(), x, y);
                if (px[0] < 100 && px[1] < 100 && px[2] < 100) {
                    rightText = true;
                }
            }
        }
        REQUIRE_FALSE(leftText);
        REQUIRE(rightText);
    }
}

TEST_CASE("Canvas2D - direct draw preserves entry clip", "[canvas2d][clip]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2DTest>(manager, 10, 10, 100, 100);
    Canvas2DTest* ptr = canvas.get();
    makeTransparentGradient(ptr);
    ptr->fillRect(0, 0, 100, 100, rgb(255, 0, 0));
    ptr->pushClip(0, 0, 10, 10);
    ptr->popClip();
    manager.addElement(std::move(canvas));

    SDL_Renderer* renderer = helper.getRenderer();
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    SDL_Rect entry{5, 5, 40, 40};
    SDL_SetRenderClipRect(renderer, &entry);
    ptr->drawDirect(renderer);

    REQUIRE(SDL_RenderClipEnabled(renderer));
    SDL_Rect after{};
    SDL_GetRenderClipRect(renderer, &after);
    REQUIRE(after.x == entry.x);
    REQUIRE(after.y == entry.y);
    REQUIRE(after.w == entry.w);
    REQUIRE(after.h == entry.h);

    auto clippedOut = readPixel(renderer, 80, 80);
    REQUIRE(clippedOut[0] == 0);
    auto clippedIn = readPixel(renderer, 30, 30);
    REQUIRE(clippedIn[0] == 255);

    SDL_SetRenderClipRect(renderer, nullptr);
    ptr->drawDirect(renderer);
    REQUIRE_FALSE(SDL_RenderClipEnabled(renderer));
    auto unclipped = readPixel(renderer, 80, 80);
    REQUIRE(unclipped[0] == 255);
}


TEST_CASE("Canvas2D - ViewTransform base transform", "[canvas2d][view_transform][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    manager.handleResize(320, 240);

    auto canvas = std::make_unique<Canvas2D>(manager, 20, 20, 160, 120);
    Canvas2D* ptr = canvas.get();
    makeTransparentGradient(ptr);
    manager.addElement(std::move(canvas));

    SECTION("translation maps world commands to canvas-local pixels") {
        ptr->setViewTransform(ViewTransform{1.0f, 10.0f, 5.0f});
        REQUIRE(ptr->getViewTransform() == ViewTransform{1.0f, 10.0f, 5.0f});
        ptr->fillRect(0, 0, 10, 10, rgb(255, 0, 0));
        renderFrame(helper, manager);

        auto inside = readPixel(helper.getRenderer(), 35, 30);
        REQUIRE(inside[0] == 255);
        REQUIRE(inside[1] == 0);
        REQUIRE(inside[2] == 0);

        auto outside = readPixel(helper.getRenderer(), 25, 25);
        REQUIRE(outside[0] == 0);
        REQUIRE(outside[1] == 0);
        REQUIRE(outside[2] == 0);
    }

    SECTION("scale maps geometry and stroke thickness") {
        ptr->setViewTransform(ViewTransform{2.0f, -4.0f, -6.0f});
        // world (5,5) -> local (6,4); 10x10 -> 20x20
        ptr->fillRect(5, 5, 10, 10, rgb(0, 255, 0));
        renderFrame(helper, manager);

        auto inside = readPixel(helper.getRenderer(), 30, 30);
        REQUIRE(inside[1] == 255);
        REQUIRE(inside[0] == 0);

        auto outside = readPixel(helper.getRenderer(), 23, 23);
        REQUIRE(outside[1] == 0);
        REQUIRE(outside[0] == 0);
    }

    SECTION("stroke thickness respects base transform") {
        ptr->setViewTransform(ViewTransform{3.0f, 0.0f, 0.0f});
        ptr->strokeRect(5, 5, 10, 10, rgb(255, 255, 0), 1.0f);
        renderFrame(helper, manager);

        auto top = readPixel(helper.getRenderer(), 40, 36);
        REQUIRE(top[0] == 255);
        REQUIRE(top[1] == 255);
        REQUIRE(top[2] == 0);

        auto interior = readPixel(helper.getRenderer(), 50, 50);
        REQUIRE(interior[0] == 0);
        REQUIRE(interior[1] == 0);
        REQUIRE(interior[2] == 0);
    }

    SECTION("clip stack respects base transform") {
        ptr->setViewTransform(ViewTransform{2.0f, 0.0f, 0.0f});
        ptr->fillRect(0, 0, 100, 100, rgb(255, 0, 0));
        ptr->pushClip(0, 0, 10, 10); // world -> local 0..20
        ptr->fillRect(0, 0, 100, 100, rgb(0, 0, 255));
        renderFrame(helper, manager);

        auto inside = readPixel(helper.getRenderer(), 30, 30);
        REQUIRE(inside[2] == 255);
        REQUIRE(inside[0] == 0);

        auto outside = readPixel(helper.getRenderer(), 45, 45);
        REQUIRE(outside[0] == 255);
        REQUIRE(outside[2] == 0);
    }

    SECTION("image dst rect respects base transform") {
        auto tex = helper.makeStubTexture(4, 4, 0, 255, 0, 255);
        ptr->setViewTransform(ViewTransform{2.0f, 10.0f, 4.0f});
        ptr->image(0, 0, 4, 4, tex);
        renderFrame(helper, manager);

        auto inside = readPixel(helper.getRenderer(), 34, 28);
        REQUIRE(inside[1] == 255);
        REQUIRE(inside[0] == 0);

        auto outside = readPixel(helper.getRenderer(), 25, 25);
        REQUIRE(outside[1] == 0);
    }

    SECTION("base transform composes before pushed local transforms") {
        ptr->setViewTransform(ViewTransform{2.0f, 10.0f, 0.0f});
        ptr->pushTransform(5.0f, 0.0f);
        // screen = ViewTransform(local(p)): (p + 5) * 2 + 10 = 2p + 20
        ptr->fillRect(0, 0, 5, 5, rgb(0, 255, 0));
        ptr->popTransform();
        renderFrame(helper, manager);

        auto inside = readPixel(helper.getRenderer(), 45, 25);
        REQUIRE(inside[1] == 255);
        REQUIRE(inside[0] == 0);

        auto left = readPixel(helper.getRenderer(), 35, 25);
        REQUIRE(left[1] == 0);
    }

    SECTION("clearViewTransform restores identity") {
        ptr->setViewTransform(ViewTransform{2.0f, 10.0f, 10.0f});
        ptr->clearViewTransform();
        REQUIRE(ptr->getViewTransform() == ViewTransform{});
        ptr->fillRect(0, 0, 10, 10, rgb(255, 0, 0));
        renderFrame(helper, manager);

        auto inside = readPixel(helper.getRenderer(), 25, 25);
        REQUIRE(inside[0] == 255);
    }

    SECTION("ViewTransform roundtrip") {
        ViewTransform view{2.5f, -37.5f, -62.5f};
        ptr->setViewTransform(view);
        const SDL_FPoint world{42.0f, 71.0f};
        const SDL_FPoint screen = view.worldToScreen(world);
        const SDL_FPoint back = view.screenToWorld(screen);
        REQUIRE(back.x == Catch::Approx(world.x));
        REQUIRE(back.y == Catch::Approx(world.y));
        REQUIRE(ptr->getViewTransform().worldToScreen(world).x == Catch::Approx(screen.x));
        REQUIRE(ptr->getViewTransform().worldToScreen(world).y == Catch::Approx(screen.y));
    }
}
