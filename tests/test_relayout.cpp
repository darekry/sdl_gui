#define CATCH_CONFIG_MAIN
#include "../lib/catch_amalgamated.hpp"
#include "test_helper.hpp"
#include "../src/anchor.hpp"
#include "../src/layout.hpp"
#include "../src/gui_manager.hpp"
#include "../src/panel.hpp"

namespace {

Panel* addStackChild(Panel* parent, GUIManager& manager, int w, int h) {
    auto child = std::make_unique<Panel>(manager, 0, 0, w, h);
    Panel* raw = child.get();
    parent->addChild(std::move(child));
    return raw;
}

Panel* addDocked(Panel* parent, GUIManager& manager, int w, int h, Dock dock) {
    auto child = std::make_unique<Panel>(manager, 0, 0, w, h);
    child->setDock(dock);
    Panel* raw = child.get();
    parent->addChild(std::move(child));
    return raw;
}

class FitChildrenLayout : public ILayoutManager {
public:
    LayoutSize measure(GUIElement& c, LayoutConstraints constraints) override {
        return AnchorLayout{}.measure(c, constraints);
    }
    void arrange(GUIElement& c) override {
        ++arrangeCalls;
        for (const auto& child : c.getChildren()) {
            if (!child->isVisible()) continue;
            child->setSize(c.getWidth() - 20, c.getHeight());
        }
    }
    int arrangeCalls = 0;
};

class OscillatingLayout : public ILayoutManager {
public:
    LayoutSize measure(GUIElement& c, LayoutConstraints constraints) override {
        return AnchorLayout{}.measure(c, constraints);
    }
    void arrange(GUIElement& c) override {
        ++arrangeCalls;
        const int nextWidth = toggle ? 50 : 60;
        toggle = !toggle;
        for (const auto& child : c.getChildren()) {
            child->setSize(nextWidth, 20);
        }
        c.setSize(c.getWidth() + 1, c.getHeight());
    }
    int arrangeCalls = 0;
    bool toggle = false;
};

} // namespace

TEST_CASE("Relayout - anchor after visibility and size changes", "[relayout]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("top-level anchor re-applies after setSize on flush") {
        auto panel = std::make_unique<Panel>(manager, 0, 0, 100, 50);
        panel->setAnchor(Anchor::center());
        Panel* raw = panel.get();
        manager.addElement(std::move(panel));

        REQUIRE(raw->getX() == 350);
        REQUIRE(raw->getY() == 275);

        raw->setSize(200, 50);
        manager.flushLayout();
        REQUIRE(raw->getX() == 300);
        REQUIRE(raw->getY() == 275);
    }

    SECTION("anchored child follows parent after child size change") {
        auto parent = std::make_unique<Panel>(manager, 0, 0, 400, 300);
        Panel* parentRaw = parent.get();
        manager.addElement(std::move(parent));

        auto child = std::make_unique<Panel>(manager, 0, 0, 50, 30);
        child->setAnchor(Anchor::bottomRight(10));
        Panel* childRaw = child.get();
        parentRaw->addChild(std::move(child));

        REQUIRE(childRaw->getX() == 340);
        REQUIRE(childRaw->getY() == 260);

        childRaw->setSize(100, 60);
        manager.flushLayout();
        REQUIRE(childRaw->getX() == 290);
        REQUIRE(childRaw->getY() == 230);
    }

    SECTION("visibility toggle on anchored child re-runs parent layout") {
        auto parent = std::make_unique<Panel>(manager, 0, 0, 400, 300);
        Panel* parentRaw = parent.get();
        manager.addElement(std::move(parent));

        auto child = std::make_unique<Panel>(manager, 0, 0, 50, 30);
        child->setAnchor(Anchor::center());
        Panel* childRaw = child.get();
        parentRaw->addChild(std::move(child));

        parentRaw->setSize(600, 500);
        manager.flushLayout();
        REQUIRE(childRaw->getX() == 275);
        REQUIRE(childRaw->getY() == 235);

        childRaw->invalidateLayout();
        manager.flushLayout();
        REQUIRE(childRaw->getX() == 275);
        REQUIRE(childRaw->getY() == 235);
    }
}

TEST_CASE("Relayout - StackLayout recalculation", "[relayout][stack]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto parent = std::make_unique<Panel>(manager, 0, 0, 400, 200);
    parent->setLayoutManager(std::make_unique<StackLayout>(StackLayout::Direction::Horizontal, 0));
    Panel* parentRaw = parent.get();
    manager.addElement(std::move(parent));

    Panel* a = addStackChild(parentRaw, manager, 50, 20);
    Panel* b = addStackChild(parentRaw, manager, 60, 20);
    Panel* c = addStackChild(parentRaw, manager, 40, 20);

    REQUIRE(a->getX() == 0);
    REQUIRE(b->getX() == 50);
    REQUIRE(c->getX() == 110);

    SECTION("hidden child skipped, deferred until flush") {
        b->setVisible(false);
        REQUIRE(c->getX() == 110);
        manager.flushLayout();
        REQUIRE(b->getX() == 50);
        REQUIRE(c->getX() == 50);
    }

    SECTION("shown child restored on flush") {
        b->setVisible(false);
        manager.flushLayout();
        REQUIRE(c->getX() == 50);
        b->setVisible(true);
        REQUIRE(c->getX() == 50);
        manager.flushLayout();
        REQUIRE(b->getX() == 50);
        REQUIRE(c->getX() == 110);
    }

    SECTION("child size change shifts siblings") {
        a->setSize(80, 20);
        manager.flushLayout();
        REQUIRE(b->getX() == 80);
        REQUIRE(c->getX() == 140);
    }

    SECTION("explicit invalidateLayout repositions moved child") {
        a->setPosition(200, 90);
        REQUIRE(a->getX() == 200);
        a->invalidateLayout();
        manager.flushLayout();
        REQUIRE(a->getX() == 0);
        REQUIRE(a->getY() == 0);
    }

    SECTION("auto-size-like growth via Panel setSize") {
        b->setSize(120, 30);
        b->invalidateLayout();
        manager.flushLayout();
        REQUIRE(c->getX() == 50 + 120);
    }
}

TEST_CASE("Relayout - DockLayout recalculation", "[relayout][dock]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto parent = std::make_unique<Panel>(manager, 0, 0, 400, 300);
    parent->setLayoutManager(std::make_unique<DockLayout>());
    Panel* parentRaw = parent.get();
    manager.addElement(std::move(parent));

    Panel* top = addDocked(parentRaw, manager, 100, 50, Dock::Top);
    Panel* middle = addDocked(parentRaw, manager, 100, 30, Dock::Top);
    Panel* fill = addDocked(parentRaw, manager, 100, 100, Dock::Fill);

    REQUIRE(fill->getY() == 80);
    REQUIRE(fill->getHeight() == 220);

    SECTION("hiding docked child is deferred until flush") {
        middle->setVisible(false);
        REQUIRE(fill->getY() == 80);
        manager.flushLayout();
        REQUIRE(fill->getY() == 50);
        REQUIRE(fill->getHeight() == 250);
    }

    SECTION("showing docked child reclaims space") {
        middle->setVisible(false);
        manager.flushLayout();
        middle->setVisible(true);
        manager.flushLayout();
        REQUIRE(fill->getY() == 80);
        REQUIRE(fill->getHeight() == 220);
    }

    SECTION("docked child height change shifts fill") {
        top->setSize(100, 70);
        manager.flushLayout();
        REQUIRE(top->getHeight() == 70);
        REQUIRE(fill->getY() == 100);
        REQUIRE(fill->getHeight() == 200);
    }

    SECTION("setDock and setAnchor invalidate layout") {
        middle->setDock(Dock::None);
        manager.flushLayout();
        REQUIRE(fill->getY() == 50);
        middle->setSize(100, 30);
        middle->setAnchor(Anchor::bottomRight(10));
        manager.flushLayout();
        REQUIRE(middle->getX() == 400 - 10 - 100);
        REQUIRE(middle->getY() == 300 - 10 - 30);
        middle->setDock(Dock::Bottom);
        manager.flushLayout();
        REQUIRE(middle->getY() == 300 - 30);
    }
}

TEST_CASE("Relayout - deferred flush paths", "[relayout]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto makeDockWithHidden = [&](int& fillY) {
        auto parent = std::make_unique<Panel>(manager, 0, 0, 400, 300);
        parent->setLayoutManager(std::make_unique<DockLayout>());
        Panel* parentRaw = parent.get();
        manager.addElement(std::move(parent));
        addDocked(parentRaw, manager, 100, 50, Dock::Top);
        Panel* hidden = addDocked(parentRaw, manager, 100, 30, Dock::Top);
        Panel* fill = addDocked(parentRaw, manager, 100, 100, Dock::Fill);
        hidden->setVisible(false);
        fillY = fill->getY();
        return std::pair{parentRaw, fill};
    };

    SECTION("flushLayout applies pending invalidation") {
        int fillY = 0;
        auto [parent, fill] = makeDockWithHidden(fillY);
        (void)parent;
        REQUIRE(fillY == 80);
        manager.flushLayout();
        REQUIRE(fill->getY() == 50);
    }

    SECTION("update flushes pending invalidation") {
        int fillY = 0;
        auto [parent, fill] = makeDockWithHidden(fillY);
        (void)parent;
        REQUIRE(fillY == 80);
        manager.update();
        REQUIRE(fill->getY() == 50);
    }

    SECTION("render flushes pending invalidation before drawing") {
        int fillY = 0;
        auto [parent, fill] = makeDockWithHidden(fillY);
        (void)parent;
        REQUIRE(fillY == 80);
        manager.render();
        REQUIRE(fill->getY() == 50);
    }

    SECTION("relayoutNow forces all top-levels") {
        auto parent = std::make_unique<Panel>(manager, 0, 0, 400, 300);
        parent->setAnchor(Anchor::center());
        Panel* raw = parent.get();
        manager.addElement(std::move(parent));
        REQUIRE(raw->getX() == 200);
        raw->setSize(500, 300);
        manager.relayoutNow();
        REQUIRE(raw->getX() == 150);
    }
}

TEST_CASE("Relayout - convergence and re-entrancy guards", "[relayout][loop]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("layout manager that stretches children converges") {
        auto parent = std::make_unique<Panel>(manager, 0, 0, 400, 200);
        auto layout = std::make_unique<FitChildrenLayout>();
        FitChildrenLayout* layoutRaw = layout.get();
        parent->setLayoutManager(std::move(layout));
        Panel* parentRaw = parent.get();
        manager.addElement(std::move(parent));

        Panel* child = addStackChild(parentRaw, manager, 10, 10);
        manager.flushLayout();
        REQUIRE(child->getWidth() == 380);
        REQUIRE(child->getHeight() == 200);

        const int callsAfterFlush = layoutRaw->arrangeCalls;
        manager.update();
        manager.render();
        REQUIRE(layoutRaw->arrangeCalls == callsAfterFlush);
    }

    SECTION("oscillating layout manager and self-resize terminate") {
        auto parent = std::make_unique<Panel>(manager, 0, 0, 400, 200);
        auto layout = std::make_unique<OscillatingLayout>();
        OscillatingLayout* layoutRaw = layout.get();
        parent->setLayoutManager(std::move(layout));
        Panel* parentRaw = parent.get();
        manager.addElement(std::move(parent));
        addStackChild(parentRaw, manager, 50, 20);

        const int beforeFlush = layoutRaw->arrangeCalls;
        manager.flushLayout();
        REQUIRE(layoutRaw->arrangeCalls - beforeFlush <= 16);
        REQUIRE(parentRaw->getWidth() < 500);

        const int afterFlush = layoutRaw->arrangeCalls;
        manager.update();
        manager.render();
        manager.flushLayout();
        REQUIRE(layoutRaw->arrangeCalls == afterFlush);
    }

    SECTION("invalidation from inside layout pass is deferred") {
        auto parent = std::make_unique<Panel>(manager, 0, 0, 400, 200);
        parent->setLayoutManager(std::make_unique<StackLayout>(StackLayout::Direction::Vertical, 0));
        Panel* parentRaw = parent.get();
        manager.addElement(std::move(parent));
        Panel* child = addStackChild(parentRaw, manager, 80, 30);

        manager.flushLayout();
        REQUIRE(child->getY() == 0);
        manager.update();
        manager.render();
        REQUIRE(child->getY() == 0);
    }
}

TEST_CASE("Relayout - dirty tracking survives cleanup and destroy", "[relayout][lifetime]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto makeTop = [&](Panel*& fillOut) {
        auto parent = std::make_unique<Panel>(manager, 0, 0, 400, 300);
        parent->setLayoutManager(std::make_unique<DockLayout>());
        Panel* parentRaw = parent.get();
        manager.addElement(std::move(parent));
        addDocked(parentRaw, manager, 100, 50, Dock::Top);
        Panel* hidden = addDocked(parentRaw, manager, 100, 30, Dock::Top);
        fillOut = addDocked(parentRaw, manager, 100, 100, Dock::Fill);
        hidden->setVisible(false);
        return parentRaw;
    };

    SECTION("destroyed dirty top-level is skipped, live one lays out") {
        Panel* deadFill = nullptr;
        Panel* liveFill = nullptr;
        Panel* dead = makeTop(deadFill);
        Panel* live = makeTop(liveFill);

        REQUIRE(deadFill->getY() == 80);
        REQUIRE(liveFill->getY() == 80);

        dead->markForDeletion();
        manager.cleanup();

        REQUIRE_NOTHROW(manager.flushLayout());
        REQUIRE(liveFill->getY() == 50);
    }

    SECTION("detached and destroyed dirty element does not crash flush") {
        Panel* fill = nullptr;
        Panel* top = makeTop(fill);
        auto detached = manager.detachElement(top);
        REQUIRE(detached != nullptr);
        detached.reset();

        REQUIRE_NOTHROW(manager.flushLayout());
        REQUIRE_NOTHROW(manager.update());
        REQUIRE_NOTHROW(manager.render());
    }

    SECTION("handle reuse cannot resurrect stale dirty entry") {
        Panel* fill = nullptr;
        Panel* top = makeTop(fill);
        top->markForDeletion();
        manager.cleanup();

        Panel* fresh = manager.create<Panel>(0, 0, 100, 50);
        fresh->setAnchor(Anchor::topLeft(5));
        REQUIRE(fresh->getX() == 5);

        REQUIRE_NOTHROW(manager.flushLayout());
        REQUIRE(fresh->getX() == 5);
    }
}
