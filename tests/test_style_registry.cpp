#include "../lib/catch_amalgamated.hpp"

#include "../src/style_registry.hpp"
#include "../src/theme.hpp"
#include "../src/style.hpp"

#include "test_helper.hpp"
#include "../src/gui.hpp"
#include "../src/gui_manager.hpp"
#include "../src/panel.hpp"

namespace {

Style bgStyle(Uint8 r, Uint8 g, Uint8 b) {
    Style s;
    s.backgroundColor = SDL_Color{r, g, b, 255};
    return s;
}

LocalStyleSet deltaWith(ElementState state, const Style& style) {
    LocalStyleSet set;
    const size_t idx = static_cast<size_t>(state);
    set.mask = static_cast<uint8_t>(1u << idx);
    set.states[idx] = style;
    return set;
}

TEST_CASE("Theme - epoch is globally unique", "[theme][epoch]") {
    SECTION("fresh themes never share an epoch") {
        Theme a;
        Theme b;
        REQUIRE(a.epoch() != b.epoch());
        REQUIRE(a.epoch() != 0);
    }

    SECTION("copy and move get a fresh epoch, not the source's") {
        Theme original;
        const uint64_t e = original.epoch();

        Theme copied = original;
        REQUIRE(copied.epoch() != e);

        Theme moved = std::move(copied);
        REQUIRE(moved.epoch() != copied.epoch());
        REQUIRE(moved.epoch() != e);
    }

    SECTION("copy/move assignment bumps the epoch") {
        Theme a;
        Theme b;
        const uint64_t ea = a.epoch();
        b = a;
        REQUIRE(b.epoch() != ea);
        const uint64_t eb = b.epoch();
        Theme c;
        c = std::move(b);
        REQUIRE(c.epoch() != eb);
    }

    SECTION("every mutation bumps the epoch") {
        Theme theme;
        const uint64_t e0 = theme.epoch();
        theme.setStyle(ComponentType::Button, bgStyle(1, 2, 3));
        const uint64_t e1 = theme.epoch();
        REQUIRE(e1 != e0);
        theme.setDefaultStyle(bgStyle(4, 5, 6));
        REQUIRE(theme.epoch() != e1);
    }

    SECTION("self-assignment keeps the epoch") {
        Theme theme;
        const uint64_t e = theme.epoch();
        theme = theme;
        REQUIRE(theme.epoch() == e);
    }
}

TEST_CASE("StyleRegistry - base styles", "[style_registry]") {
    Theme theme;
    theme.setDefaultStyle(bgStyle(10, 10, 10));
    theme.setStyle(ComponentType::Button, ElementState::Normal, bgStyle(20, 20, 20));
    Style hover;
    hover.backgroundColor = SDL_Color{30, 30, 30, 255};
    hover.borderWidth = 3;
    theme.setStyle(ComponentType::Button, ElementState::Hover, hover);

    StyleRegistry registry(theme);

    SECTION("base equals Theme::getStyle (already default-merged)") {
        for (ComponentType t : {ComponentType::Button, ComponentType::Panel, ComponentType::Unknown}) {
            for (ElementState s : {ElementState::Normal, ElementState::Hover,
                                   ElementState::Pressed, ElementState::Disabled}) {
                REQUIRE(registry.base(t, s) == theme.getStyle(t, s));
            }
        }
    }

    SECTION("theme fallback state -> Normal -> default is preserved") {
        // Button has no Pressed style: falls back to Button Normal.
        REQUIRE(registry.base(ComponentType::Button, ElementState::Pressed).backgroundColor ==
                SDL_Color{20, 20, 20, 255});
        // Panel has no style at all: falls back to the default style.
        REQUIRE(registry.base(ComponentType::Panel, ElementState::Normal).backgroundColor ==
                SDL_Color{10, 10, 10, 255});
    }

    SECTION("base reference is stable across calls") {
        const Style& a = registry.base(ComponentType::Button, ElementState::Normal);
        const Style& b = registry.base(ComponentType::Button, ElementState::Normal);
        REQUIRE(&a == &b);
    }
}

TEST_CASE("StyleRegistry - delta interning", "[style_registry]") {
    Theme theme;
    StyleRegistry registry(theme);

    SECTION("empty delta interns to kNoStyleDelta") {
        REQUIRE(registry.internDelta(LocalStyleSet{}) == kNoStyleDelta);
        REQUIRE(registry.stats().deltas == 0);
    }

    SECTION("identical deltas share one id") {
        const auto set = deltaWith(ElementState::Normal, bgStyle(1, 2, 3));
        const StyleDeltaId a = registry.internDelta(set);
        const StyleDeltaId b = registry.internDelta(set);
        REQUIRE(a != kNoStyleDelta);
        REQUIRE(a == b);
        REQUIRE(registry.stats().deltas == 1);
    }

    SECTION("different deltas get different ids") {
        const StyleDeltaId a = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(1, 2, 3)));
        const StyleDeltaId b = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(4, 5, 6)));
        const StyleDeltaId c = registry.internDelta(deltaWith(ElementState::Hover, bgStyle(1, 2, 3)));
        REQUIRE(a != b);
        REQUIRE(a != c);
        REQUIRE(registry.stats().deltas == 3);
    }

    SECTION("copyDelta round-trips the snapshot") {
        const auto set = deltaWith(ElementState::Pressed, bgStyle(7, 8, 9));
        const StyleDeltaId id = registry.internDelta(set);
        REQUIRE(registry.copyDelta(id) == set);
        REQUIRE(registry.copyDelta(kNoStyleDelta).empty());
    }

    SECTION("release is deferred until collectGarbage") {
        const StyleDeltaId id = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(1, 1, 1)));
        registry.releaseDelta(id);
        // Not freed yet: still interned (and resurrectable).
        REQUIRE(registry.stats().deltas == 1);
        registry.collectGarbage();
        REQUIRE(registry.stats().deltas == 0);
    }

    SECTION("re-interning a pending-release delta resurrects it") {
        const auto set = deltaWith(ElementState::Normal, bgStyle(2, 2, 2));
        const StyleDeltaId id = registry.internDelta(set);
        registry.releaseDelta(id);
        REQUIRE(registry.internDelta(set) == id);
        registry.collectGarbage();
        REQUIRE(registry.stats().deltas == 1);
    }

    SECTION("freed delta id is recycled") {
        const auto set = deltaWith(ElementState::Normal, bgStyle(3, 3, 3));
        const StyleDeltaId id = registry.internDelta(set);
        registry.releaseDelta(id);
        registry.collectGarbage();
        REQUIRE(registry.internDelta(set) == id);
        REQUIRE(registry.stats().deltas == 1);
    }

    SECTION("retain/release balance") {
        const StyleDeltaId id = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(4, 4, 4)));
        registry.retainDelta(id);
        registry.releaseDelta(id);
        registry.collectGarbage();
        REQUIRE(registry.stats().deltas == 1);
        registry.releaseDelta(id);
        registry.collectGarbage();
        REQUIRE(registry.stats().deltas == 0);
    }

    SECTION("releasing kNoStyleDelta or a dead id is a no-op") {
        registry.releaseDelta(kNoStyleDelta);
        registry.releaseDelta(9999);
        registry.retainDelta(kNoStyleDelta);
        REQUIRE(registry.stats().deltas == 0);
    }
}

TEST_CASE("StyleRegistry - composed styles", "[style_registry]") {
    Theme theme;
    Style base;
    base.backgroundColor = SDL_Color{200, 200, 200, 255};
    base.textColor = SDL_Color{9, 9, 9, 255};
    base.borderWidth = 1;
    theme.setStyle(ComponentType::Button, ElementState::Normal, base);
    Style hoverBase;
    hoverBase.backgroundColor = SDL_Color{220, 220, 220, 255};
    hoverBase.borderWidth = 2;
    theme.setStyle(ComponentType::Button, ElementState::Hover, hoverBase);

    StyleRegistry registry(theme);

    SECTION("no-delta composed is the base reference") {
        const Style& c = registry.composed(ComponentType::Button, ElementState::Normal, kNoStyleDelta);
        const Style& b = registry.base(ComponentType::Button, ElementState::Normal);
        REQUIRE(&c == &b);
        REQUIRE(registry.stats().composed == 0);
    }

    SECTION("local state wins, missing fields come from base") {
        const StyleDeltaId id = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(1, 2, 3)));
        const Style& c = registry.composed(ComponentType::Button, ElementState::Normal, id);
        REQUIRE(c.backgroundColor == SDL_Color{1, 2, 3, 255});
        REQUIRE(c.textColor == SDL_Color{9, 9, 9, 255});
        REQUIRE(c.borderWidth == 1);
    }

    SECTION("local Normal is the fallback base for other states") {
        const StyleDeltaId id = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(5, 5, 5)));
        const Style& hover = registry.composed(ComponentType::Button, ElementState::Hover, id);
        REQUIRE(hover.backgroundColor == SDL_Color{5, 5, 5, 255});
        // ...but fields the local Normal lacked come from the Hover base.
        REQUIRE(hover.borderWidth == 2);
    }

    SECTION("local state beats local Normal, theme state fills the rest") {
        LocalStyleSet set;
        set.mask = static_cast<uint8_t>((1u << 0) | (1u << 1));
        set.states[0] = bgStyle(1, 1, 1);
        set.states[1] = bgStyle(2, 2, 2);
        const StyleDeltaId id = registry.internDelta(set);
        REQUIRE(registry.composed(ComponentType::Button, ElementState::Hover, id).backgroundColor ==
                SDL_Color{2, 2, 2, 255});
        REQUIRE(registry.composed(ComponentType::Button, ElementState::Normal, id).backgroundColor ==
                SDL_Color{1, 1, 1, 255});
    }

    SECTION("identical composed requests share one entry") {
        const StyleDeltaId id = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(6, 6, 6)));
        const Style& a = registry.composed(ComponentType::Button, ElementState::Normal, id);
        const Style& b = registry.composed(ComponentType::Button, ElementState::Normal, id);
        REQUIRE(&a == &b);
        REQUIRE(registry.stats().composed == 1);
        // A different type with the same delta is a different entry.
        (void)registry.composed(ComponentType::Panel, ElementState::Normal, id);
        REQUIRE(registry.stats().composed == 2);
    }

    SECTION("references stay stable while the registry grows") {
        const StyleDeltaId id = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(7, 7, 7)));
        const Style& first = registry.composed(ComponentType::Button, ElementState::Normal, id);
        const Style* addr = &first;
        for (int i = 0; i < 200; ++i) {
            const StyleDeltaId other =
                registry.internDelta(deltaWith(ElementState::Normal, bgStyle(static_cast<Uint8>(i), 0, 0)));
            (void)registry.composed(ComponentType::Button, ElementState::Normal, other);
            (void)registry.composed(ComponentType::Label, ElementState::Hover, other);
        }
        REQUIRE(&first == addr);
        REQUIRE(first.backgroundColor == SDL_Color{7, 7, 7, 255});
    }

    SECTION("GC frees the delta's composed entries too") {
        const StyleDeltaId id = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(8, 8, 8)));
        (void)registry.composed(ComponentType::Button, ElementState::Normal, id);
        (void)registry.composed(ComponentType::Button, ElementState::Hover, id);
        REQUIRE(registry.stats().composed == 2);
        registry.releaseDelta(id);
        registry.collectGarbage();
        REQUIRE(registry.stats().deltas == 0);
        REQUIRE(registry.stats().composed == 0);
    }
}

TEST_CASE("StyleRegistry - theme change", "[style_registry]") {
    Theme theme;
    theme.setStyle(ComponentType::Button, ElementState::Normal, bgStyle(20, 20, 20));
    StyleRegistry registry(theme);

    const auto set = deltaWith(ElementState::Normal, bgStyle(1, 1, 1));
    const StyleDeltaId id = registry.internDelta(set);
    REQUIRE(registry.composed(ComponentType::Button, ElementState::Normal, id).backgroundColor ==
            SDL_Color{1, 1, 1, 255});
    REQUIRE(registry.stats().composed == 1);

    SECTION("direct theme mutation rebuilds base and drops composed") {
        theme.setStyle(ComponentType::Button, ElementState::Normal, bgStyle(99, 99, 99));
        // Deltas survive; composed is rebuilt lazily on next access.
        REQUIRE(registry.stats().deltas == 1);
        REQUIRE(registry.copyDelta(id) == set);
        REQUIRE(registry.base(ComponentType::Button, ElementState::Normal).backgroundColor ==
                SDL_Color{99, 99, 99, 255});
        const Style& c = registry.composed(ComponentType::Button, ElementState::Normal, id);
        // Local bg still wins; composed was recreated exactly once.
        REQUIRE(c.backgroundColor == SDL_Color{1, 1, 1, 255});
        REQUIRE(registry.stats().composed == 1);
    }

    SECTION("assigning a whole new theme is detected via epoch") {
        Theme fresh;
        fresh.setStyle(ComponentType::Button, ElementState::Normal, bgStyle(77, 77, 77));
        theme = fresh;
        REQUIRE(registry.base(ComponentType::Button, ElementState::Normal).backgroundColor ==
                SDL_Color{77, 77, 77, 255});
    }

    SECTION("no-delta composed follows the new base") {
        theme.setStyle(ComponentType::Button, ElementState::Normal, bgStyle(55, 55, 55));
        REQUIRE(registry.composed(ComponentType::Button, ElementState::Normal, kNoStyleDelta)
                    .backgroundColor == SDL_Color{55, 55, 55, 255});
    }
}

TEST_CASE("StyleRegistry - styleHash", "[style_registry]") {
    SECTION("equal styles hash equal") {
        Style a;
        a.backgroundColor = SDL_Color{1, 2, 3, 4};
        a.textColor = SDL_Color{5, 6, 7, 8};
        a.borderWidth = 2;
        a.borderRadius = 6;
        a.fontSize = 14;
        a.fontName = "DejaVu";
        a.thumbColor = SDL_Color{9, 9, 9, 255};
        a.fillColor = SDL_Color{8, 8, 8, 255};
        Style b = a;
        REQUIRE(StyleRegistry::styleHash(a) == StyleRegistry::styleHash(b));
    }

    SECTION("presence vs absence differs") {
        Style a;
        Style b;
        b.backgroundColor = SDL_Color{1, 2, 3, 4};
        REQUIRE(StyleRegistry::styleHash(a) != StyleRegistry::styleHash(b));
    }

    SECTION("every compared field affects the hash") {
        const Style base = bgStyle(10, 20, 30);
        const uint64_t h0 = StyleRegistry::styleHash(base);

        Style v = base;
        v.textColor = SDL_Color{1, 1, 1, 255};
        REQUIRE(StyleRegistry::styleHash(v) != h0);

        v = base;
        v.borderColor = SDL_Color{1, 1, 1, 255};
        REQUIRE(StyleRegistry::styleHash(v) != h0);

        v = base;
        v.borderWidth = 7;
        REQUIRE(StyleRegistry::styleHash(v) != h0);

        v = base;
        v.borderRadius = 7;
        REQUIRE(StyleRegistry::styleHash(v) != h0);

        v = base;
        v.borderColorOuterTopLeft = SDL_Color{1, 1, 1, 255};
        REQUIRE(StyleRegistry::styleHash(v) != h0);

        v = base;
        v.fontSize = 33;
        REQUIRE(StyleRegistry::styleHash(v) != h0);

        v = base;
        v.fontName = "Other";
        REQUIRE(StyleRegistry::styleHash(v) != h0);

        v = base;
        v.thumbColor = SDL_Color{1, 1, 1, 255};
        REQUIRE(StyleRegistry::styleHash(v) != h0);

        v = base;
        v.fillColor = SDL_Color{1, 1, 1, 255};
        REQUIRE(StyleRegistry::styleHash(v) != h0);
    }

    SECTION("texture hashes by pointer identity, like operator==") {
        auto noop = [](SDL_Texture*) {};
        Style a;
        a.texture = SharedTexture(reinterpret_cast<SDL_Texture*>(0x10), noop);
        Style b;
        b.texture = SharedTexture(reinterpret_cast<SDL_Texture*>(0x10), noop);
        Style c;
        c.texture = SharedTexture(reinterpret_cast<SDL_Texture*>(0x20), noop);
        REQUIRE(StyleRegistry::styleHash(a) == StyleRegistry::styleHash(b));
        REQUIRE(StyleRegistry::styleHash(a) != StyleRegistry::styleHash(c));
        REQUIRE(a == b);
        REQUIRE(a != c);
    }

    SECTION("composedHash is stable and style-sensitive") {
        Theme theme;
        theme.setStyle(ComponentType::Button, ElementState::Normal, bgStyle(3, 3, 3));
        StyleRegistry registry(theme);
        const StyleDeltaId a = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(1, 1, 1)));
        const StyleDeltaId b = registry.internDelta(deltaWith(ElementState::Normal, bgStyle(2, 2, 2)));
        REQUIRE(registry.composedHash(ComponentType::Button, ElementState::Normal, a) ==
                registry.composedHash(ComponentType::Button, ElementState::Normal, a));
        REQUIRE(registry.composedHash(ComponentType::Button, ElementState::Normal, a) !=
                registry.composedHash(ComponentType::Button, ElementState::Normal, b));
        // Matches hashing the composed style itself.
        REQUIRE(registry.composedHash(ComponentType::Button, ElementState::Normal, a) ==
                StyleRegistry::styleHash(
                    registry.composed(ComponentType::Button, ElementState::Normal, a)));
    }
}

TEST_CASE("GUIElement - style registry integration", "[style_registry]") {
    SECTION("per-element style buffers are gone") {
        // Was 1728 B with inline local/resolved style arrays; the registry
        // design targets ~590-650 B (acceptance portal: <= 1024 B).
        REQUIRE(sizeof(GUIElement) < 1024);
        REQUIRE(sizeof(GUIElement) >= sizeof(void*));  // sanity: not zero
    }

    SECTION("100 identical restyles share one delta and one composed style") {
        TestHelper helper;
        GUIManager& manager = helper.getManager();
        manager.setTheme(Theme::createDefaultTheme());
        REQUIRE(manager.getStyleRegistry().stats().deltas == 0);

        std::vector<GUIElement*> panels;
        for (int i = 0; i < 100; ++i) {
            auto panel = std::make_unique<Panel>(manager, i * 2, i * 2, 60, 30);
            panel->setBackgroundColor(ElementState::Normal, SDL_Color{45, 48, 58, 255});
            panels.push_back(panel.get());
            manager.addElement(std::move(panel));
        }
        manager.render();

        const auto stats = manager.getStyleRegistry().stats();
        REQUIRE(stats.deltas == 1);
        REQUIRE(stats.composed == 1);
        REQUIRE(panels[0]->getStyleDeltaId() != kNoStyleDelta);
        for (GUIElement* p : panels) {
            REQUIRE(p->getStyleDeltaId() == panels[0]->getStyleDeltaId());
        }
        // Same composed object, not just equal values.
        REQUIRE(&panels[0]->getComposedStyleRef(ElementState::Normal) ==
                &panels[99]->getComposedStyleRef(ElementState::Normal));
    }

    SECTION("100 different restyles intern to 100 deltas") {
        TestHelper helper;
        GUIManager& manager = helper.getManager();
        for (int i = 0; i < 100; ++i) {
            Panel panel(manager, i * 2, i * 2, 60, 30);
            panel.setBackgroundColor(ElementState::Normal,
                                     SDL_Color{static_cast<Uint8>(i), 0, 0, 255});
        }
        // All stack panels are gone; releases are queued but not yet freed.
        REQUIRE(manager.getStyleRegistry().stats().deltas == 100);
        manager.cleanup();
        REQUIRE(manager.getStyleRegistry().stats().deltas == 0);
    }

    SECTION("destroying styled elements releases the delta via cleanup GC") {
        TestHelper helper;
        GUIManager& manager = helper.getManager();
        {
            Panel panel(manager, 0, 0, 60, 30);
            panel.setBackgroundColor(ElementState::Normal, SDL_Color{1, 2, 3, 255});
            (void)panel.getComposedStyleRef(ElementState::Normal);
            REQUIRE(manager.getStyleRegistry().stats().deltas == 1);
            REQUIRE(manager.getStyleRegistry().stats().composed == 1);
        }
        manager.cleanup();
        REQUIRE(manager.getStyleRegistry().stats().deltas == 0);
        REQUIRE(manager.getStyleRegistry().stats().composed == 0);
    }

    SECTION("setStyle replaces the state, field setters mutate one field") {
        TestHelper helper;
        GUIManager& manager = helper.getManager();
        manager.setTheme(Theme::createDefaultTheme());

        Panel panel(manager, 0, 0, 60, 30);
        Style first;
        first.backgroundColor = SDL_Color{255, 0, 0, 255};
        first.borderWidth = 5;
        panel.setStyle(ElementState::Normal, first);
        REQUIRE(panel.getComposedStyle(ElementState::Normal).borderWidth == 5);

        Style second;
        second.backgroundColor = SDL_Color{0, 255, 0, 255};
        panel.setStyle(ElementState::Normal, second);
        const Style replaced = panel.getComposedStyle(ElementState::Normal);
        REQUIRE(replaced.backgroundColor == SDL_Color{0, 255, 0, 255});
        // borderWidth 5 came from the replaced style: theme value now.
        REQUIRE(replaced.borderWidth != 5);

        panel.setBackgroundColor(ElementState::Hover, SDL_Color{9, 9, 9, 255});
        panel.setTextColor(ElementState::Hover, SDL_Color{8, 8, 8, 255});
        const Style hover = panel.getComposedStyle(ElementState::Hover);
        REQUIRE(hover.backgroundColor == SDL_Color{9, 9, 9, 255});
        REQUIRE(hover.textColor == SDL_Color{8, 8, 8, 255});
    }

    SECTION("local Normal falls back for other states at the element level") {
        TestHelper helper;
        GUIManager& manager = helper.getManager();
        manager.setTheme(Theme::createDefaultTheme());

        Panel panel(manager, 0, 0, 60, 30);
        panel.setBackgroundColor(ElementState::Normal, SDL_Color{42, 42, 42, 255});
        REQUIRE(panel.getComposedStyle(ElementState::Hover).backgroundColor ==
                SDL_Color{42, 42, 42, 255});
        REQUIRE(panel.getComposedStyle(ElementState::Disabled).backgroundColor ==
                SDL_Color{42, 42, 42, 255});
    }

    SECTION("theme mutation through the manager reaches composed styles") {
        TestHelper helper;
        GUIManager& manager = helper.getManager();
        manager.setTheme(Theme::createDefaultTheme());

        Panel panel(manager, 0, 0, 60, 30);
        const SDL_Color before = *panel.getComposedStyle(ElementState::Normal).backgroundColor;
        Style custom = bgStyle(77, 88, 99);
        manager.getTheme().setStyle(ComponentType::Panel, ElementState::Normal, custom);
        REQUIRE(panel.getComposedStyle(ElementState::Normal).backgroundColor ==
                SDL_Color{77, 88, 99, 255});
        REQUIRE(panel.getComposedStyle(ElementState::Normal).backgroundColor != before);
    }

    SECTION("getComposedStyleRef and getComposedStyle agree") {
        TestHelper helper;
        GUIManager& manager = helper.getManager();
        manager.setTheme(Theme::createDefaultTheme());

        Panel panel(manager, 0, 0, 60, 30);
        panel.setBorder(ElementState::Normal, SDL_Color{3, 3, 3, 255}, 4);
        panel.setBorderRadius(ElementState::Normal, 9);
        panel.setThumbColor(ElementState::Normal, SDL_Color{6, 6, 6, 255});
        panel.setFillColor(ElementState::Normal, SDL_Color{7, 7, 7, 255});
        panel.setBevel(ElementState::Pressed, BevelType::Sunken);

        const Style& ref = panel.getComposedStyleRef(ElementState::Normal);
        const Style copy = panel.getComposedStyle(ElementState::Normal);
        REQUIRE(ref == copy);
        REQUIRE(ref.borderWidth == 4);
        REQUIRE(ref.borderRadius == 9);
        REQUIRE(ref.thumbColor == SDL_Color{6, 6, 6, 255});
        REQUIRE(ref.fillColor == SDL_Color{7, 7, 7, 255});
        // Pressed local bevel (set via setter) is composed over the theme.
        REQUIRE(panel.getComposedStyle(ElementState::Pressed).borderColorOuterTopLeft ==
                SDL_Color{128, 128, 128, 255});
    }
}

}  // namespace
