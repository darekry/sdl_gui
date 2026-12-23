#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/label.hpp"
#include "../src/gui_manager.hpp"
#include "../src/constants.hpp"

TEST_CASE("Label text handling", "[label]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Constructor with text sets initial content") {
        Label label(manager, 10, 20, "Hello World", 16);
        REQUIRE(label.getWidth() > 0);
        REQUIRE(label.getHeight() > 0);
    }

    SECTION("Empty initial text produces zero dimensions") {
        Label label(manager, 0, 0, "", 16);
        REQUIRE(label.getWidth() == 0);
        REQUIRE(label.getHeight() == 0);
    }

    SECTION("setText updates text content and size") {
        auto label = std::make_unique<Label>(manager, 0, 0, "Initial", 16);
        Label* labelPtr = label.get();
        manager.addElement(std::move(label));

        int initialWidth = labelPtr->getWidth();
        REQUIRE(initialWidth > 0);

        labelPtr->setText("New Text");
        REQUIRE(labelPtr->getWidth() > 0);
        REQUIRE(labelPtr->getWidth() != initialWidth);
    }

    SECTION("setText with longer text increases width") {
        auto label = std::make_unique<Label>(manager, 0, 0, "Short", 16);
        Label* labelPtr = label.get();
        manager.addElement(std::move(label));

        int originalWidth = labelPtr->getWidth();
        labelPtr->setText("This is a much longer text string");
        REQUIRE(labelPtr->getWidth() > originalWidth);
    }

    SECTION("setText with shorter text decreases width") {
        auto label = std::make_unique<Label>(manager, 0, 0, "This is a very long text string", 16);
        Label* labelPtr = label.get();
        manager.addElement(std::move(label));

        int originalWidth = labelPtr->getWidth();
        labelPtr->setText("Short");
        REQUIRE(labelPtr->getWidth() < originalWidth);
    }

    SECTION("setText with same text produces no size change") {
        auto label = std::make_unique<Label>(manager, 0, 0, "Same Text", 16);
        Label* labelPtr = label.get();
        manager.addElement(std::move(label));

        int originalWidth = labelPtr->getWidth();
        int originalHeight = labelPtr->getHeight();
        labelPtr->setText("Same Text");
        REQUIRE(labelPtr->getWidth() == originalWidth);
        REQUIRE(labelPtr->getHeight() == originalHeight);
    }

    SECTION("setText to empty string resets dimensions to zero") {
        Label label(manager, 0, 0, "Some Text", 16);
        REQUIRE(label.getWidth() > 0);

        label.setText("");
        REQUIRE(label.getWidth() == 0);
        REQUIRE(label.getHeight() == 0);
    }
}

TEST_CASE("Label font size", "[label]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Default font_size (-1) uses theme default") {
        Label label(manager, 0, 0, "Test", -1);
        REQUIRE(label.getWidth() > 0);
        REQUIRE(label.getHeight() > 0);
    }

    SECTION("Larger font produces larger dimensions") {
        Label smallLabel(manager, 0, 0, "Test", 12);
        Label largeLabel(manager, 0, 0, "Test", 24);

        REQUIRE(largeLabel.getWidth() > smallLabel.getWidth());
        REQUIRE(largeLabel.getHeight() > smallLabel.getHeight());
    }

    SECTION("Different font sizes produce different dimensions") {
        Label label12(manager, 0, 0, "Text", 12);
        Label label16(manager, 0, 0, "Text", 16);
        Label label20(manager, 0, 0, "Text", 20);

        REQUIRE(label16.getWidth() > label12.getWidth());
        REQUIRE(label20.getWidth() > label16.getWidth());
        REQUIRE(label20.getHeight() > label16.getHeight());
        REQUIRE(label16.getHeight() > label12.getHeight());
    }
}

TEST_CASE("Label position", "[label]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Constructor sets correct position") {
        Label label(manager, 100, 200, "Test", 16);
        REQUIRE(label.getX() == 100);
        REQUIRE(label.getY() == 200);
    }

    SECTION("setPosition updates position") {
        Label label(manager, 0, 0, "Test", 16);
        label.setPosition(50, 75);
        REQUIRE(label.getX() == 50);
        REQUIRE(label.getY() == 75);
    }

    SECTION("getAbsolutePosition returns correct position") {
        Label label(manager, 100, 200, "Test", 16);
        SDL_Point pos = label.getAbsolutePosition();
        REQUIRE(pos.x == 100);
        REQUIRE(pos.y == 200);
    }

    SECTION("getRelativePosition returns correct position") {
        Label label(manager, 100, 200, "Test", 16);
        SDL_Point pos = label.getRelativePosition();
        REQUIRE(pos.x == 100);
        REQUIRE(pos.y == 200);
    }
}

TEST_CASE("Label visibility and enabled state", "[label]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Label is visible by default") {
        Label label(manager, 0, 0, "Test", 16);
        REQUIRE(label.isVisible());
    }

    SECTION("setVisible toggles visibility") {
        Label label(manager, 0, 0, "Test", 16);

        label.setVisible(false);
        REQUIRE_FALSE(label.isVisible());

        label.setVisible(true);
        REQUIRE(label.isVisible());
    }

    SECTION("Label is enabled by default") {
        Label label(manager, 0, 0, "Test", 16);
        REQUIRE(label.isEnabled());
    }

    SECTION("setEnabled toggles enabled state") {
        Label label(manager, 0, 0, "Test", 16);

        label.setEnabled(false);
        REQUIRE_FALSE(label.isEnabled());

        label.setEnabled(true);
        REQUIRE(label.isEnabled());
    }
}

TEST_CASE("Label special characters", "[label]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Label handles unicode characters correctly") {
        Label label(manager, 0, 0, "Unicode: éèêë 中文", 16);
        REQUIRE(label.getWidth() > 0);
        REQUIRE(label.getHeight() > 0);
    }

    SECTION("Label handles special characters") {
        Label label(manager, 0, 0, "Special: !@#$%^&*()_+-=[]{}|;':\",./<>?", 16);
        REQUIRE(label.getWidth() > 0);
        REQUIRE(label.getHeight() > 0);
    }

    SECTION("Label handles whitespace") {
        Label label(manager, 0, 0, "   ", 16);
        REQUIRE(label.getWidth() >= 0);
        REQUIRE(label.getHeight() >= 0);
    }

    SECTION("Label handles newline character without crash") {
        Label label(manager, 0, 0, "Line1\nLine2", 16);
        REQUIRE(label.getWidth() >= 0);
        REQUIRE(label.getHeight() >= 0);
    }

    SECTION("Label handles mixed content") {
        Label label(manager, 0, 0, "Hello 世界! @#$ 123", 16);
        REQUIRE(label.getWidth() > 0);
        REQUIRE(label.getHeight() > 0);
    }
}

TEST_CASE("Label multi-line support", "[label]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Two lines are taller than a single line") {
        Label single(manager, 0, 0, "Line1", 16);
        Label multi(manager, 0, 0, "Line1\nLine2", 16);
        REQUIRE(multi.getHeight() > single.getHeight());
        REQUIRE(multi.getWidth() > 0);
    }

    SECTION("Height equals line count times font height") {
        auto font = manager.getFontManager().loadFont(constants::kDefaultFontPath, 16);
        REQUIRE(font != nullptr);
        int lineHeight = TTF_GetFontHeight(font.get());

        Label twoLines(manager, 0, 0, "Line1\nLine2", 16);
        REQUIRE(twoLines.getHeight() == 2 * lineHeight);

        Label threeLines(manager, 0, 0, "Line1\nLine2\nLine3", 16);
        REQUIRE(threeLines.getHeight() == 3 * lineHeight);
    }

    SECTION("Width equals widest line") {
        Label wideRef(manager, 0, 0, "TheLongestLine", 16);
        Label multi(manager, 0, 0, "Short\nTheLongestLine\nTiny", 16);
        REQUIRE(multi.getWidth() == wideRef.getWidth());
    }

    SECTION("Empty lines count toward height") {
        auto font = manager.getFontManager().loadFont(constants::kDefaultFontPath, 16);
        REQUIRE(font != nullptr);
        int lineHeight = TTF_GetFontHeight(font.get());

        Label label(manager, 0, 0, "AA\n\nAA", 16);
        REQUIRE(label.getHeight() == 3 * lineHeight);

        Label singleRef(manager, 0, 0, "AA", 16);
        REQUIRE(label.getWidth() == singleRef.getWidth());
    }

    SECTION("Trailing newline adds empty last line") {
        auto font = manager.getFontManager().loadFont(constants::kDefaultFontPath, 16);
        REQUIRE(font != nullptr);
        int lineHeight = TTF_GetFontHeight(font.get());

        Label label(manager, 0, 0, "Text\n", 16);
        REQUIRE(label.getHeight() == 2 * lineHeight);
    }

    SECTION("Leading newline adds empty first line") {
        auto font = manager.getFontManager().loadFont(constants::kDefaultFontPath, 16);
        REQUIRE(font != nullptr);
        int lineHeight = TTF_GetFontHeight(font.get());

        Label label(manager, 0, 0, "\nText", 16);
        REQUIRE(label.getHeight() == 2 * lineHeight);
    }

    SECTION("CRLF is treated as a single line break") {
        Label lf(manager, 0, 0, "Line1\nLine2", 16);
        Label crlf(manager, 0, 0, "Line1\r\nLine2", 16);
        REQUIRE(crlf.getHeight() == lf.getHeight());
        REQUIRE(crlf.getWidth() == lf.getWidth());
    }

    SECTION("setText switches between single-line and multi-line") {
        Label label(manager, 0, 0, "One", 16);
        int singleHeight = label.getHeight();
        int singleWidth = label.getWidth();

        label.setText("One\nTwo");
        REQUIRE(label.getHeight() > singleHeight);

        label.setText("One");
        REQUIRE(label.getHeight() == singleHeight);
        REQUIRE(label.getWidth() == singleWidth);
    }

    SECTION("Multi-line label renders without crash") {
        auto label = std::make_unique<Label>(manager, 10, 10, "First\nSecond\nThird", 16);
        Label* labelPtr = label.get();
        manager.addElement(std::move(label));
        manager.render();
        REQUIRE(labelPtr->getHeight() > 0);
    }
}

TEST_CASE("Label component type ID", "[label]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Label has a component type ID ID") {
        Label label(manager, 0, 0, "Test", 16);
        REQUIRE(label.getComponentTypeId() == ComponentType::Label);
    }
}

TEST_CASE("Label hierarchy", "[label]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Label can be added to manager") {
        auto label = std::make_unique<Label>(manager, 50, 50, "Managed Label", 16);
        Label* labelPtr = label.get();
        manager.addElement(std::move(label));

        REQUIRE(labelPtr->getX() == 50);
        REQUIRE(labelPtr->getY() == 50);
    }

    SECTION("Label parent is null by default") {
        Label label(manager, 0, 0, "Test", 16);
        REQUIRE(label.getParent() == nullptr);
    }

    SECTION("Label has no children by default") {
        Label label(manager, 0, 0, "Test", 16);
        REQUIRE(label.getChildren().empty());
    }

    SECTION("Label ID can be set and retrieved") {
        Label label(manager, 0, 0, "Test", 16);
        label.setID("testLabel123");
        REQUIRE(label.getID() == "testLabel123");
    }

    SECTION("Label ID is empty by default") {
        Label label(manager, 0, 0, "Test", 16);
        REQUIRE(label.getID().empty());
    }
}

TEST_CASE("Label size calculations", "[label]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Long text has non-zero dimensions") {
        Label label(manager, 0, 0, "This is a very long text that should have significant width", 16);
        REQUIRE(label.getWidth() > 0);
        REQUIRE(label.getHeight() > 0);
    }

    SECTION("getSize returns same values as getWidth/getHeight") {
        Label label(manager, 0, 0, "Test", 16);
        int width, height;
        label.getSize(width, height);
        REQUIRE(width == label.getWidth());
        REQUIRE(height == label.getHeight());
    }

    SECTION("setText multiple times updates size correctly") {
        auto label = std::make_unique<Label>(manager, 0, 0, "First", 16);
        Label* labelPtr = label.get();
        manager.addElement(std::move(label));

        int width1 = labelPtr->getWidth();

        labelPtr->setText("Second Text");
        int width2 = labelPtr->getWidth();
        REQUIRE(width2 > width1);

        labelPtr->setText("Third");
        int width3 = labelPtr->getWidth();
        REQUIRE(width3 < width2);

        labelPtr->setText("");
        REQUIRE(labelPtr->getWidth() == 0);
    }
}
namespace {

struct TextPixelBounds {
    bool any = false;
    int minX = 0;
    int maxX = 0;
    int minY = 0;
    int maxY = 0;
};

TextPixelBounds scanTextPixels(SDL_Renderer* renderer, SDL_Rect region) {
    TextPixelBounds out;
    SDL_Surface* surf = SDL_RenderReadPixels(renderer, &region);
    REQUIRE(surf != nullptr);
    const int w = surf->w;
    const int h = surf->h;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            Uint8 r = 0, g = 0, b = 0, a = 0;
            SDL_ReadSurfacePixel(surf, x, y, &r, &g, &b, &a);
            if (r > 64 || g > 64 || b > 64) {
                if (!out.any) {
                    out.any = true;
                    out.minX = out.maxX = x;
                    out.minY = out.maxY = y;
                } else {
                    out.minX = std::min(out.minX, x);
                    out.maxX = std::max(out.maxX, x);
                    out.minY = std::min(out.minY, y);
                    out.maxY = std::max(out.maxY, y);
                }
            }
        }
    }
    SDL_DestroySurface(surf);
    return out;
}

void renderOnBlack(GUIManager& manager, SDL_Renderer* renderer) {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    manager.render();
}

int measureTextWidth(TTF_Font* font, std::string_view text) {
    int w = 0, h = 0;
    if (!TTF_GetStringSize(font, text.data(), text.size(), &w, &h)) {
        return 0;
    }
    return w;
}

} // namespace

TEST_CASE("Label word wrapping", "[label][wrap]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    auto font = manager.getFontManager().loadFont(constants::kDefaultFontPath, 16);
    REQUIRE(font != nullptr);
    const int lineHeight = TTF_GetFontHeight(font.get());

    SECTION("Wrap limits width and increases height") {
        const std::string longText = "The quick brown fox jumps over the lazy dog again and again";
        Label label(manager, 0, 0, longText, 16);
        const int unwrappedWidth = label.getWidth();
        const int unwrappedHeight = label.getHeight();
        REQUIRE(unwrappedWidth > 100);
        REQUIRE(unwrappedHeight > 0);

        label.setWrapWidth(100);
        REQUIRE(label.getWrapWidth() == 100);
        REQUIRE(label.getWidth() > 0);
        REQUIRE(label.getWidth() <= 100);
        REQUIRE(label.getHeight() > unwrappedHeight);
        REQUIRE(label.getHeight() >= 2 * lineHeight);
        REQUIRE(label.getHeight() % lineHeight == 0);

        LayoutSize pref = label.getPreferredSize();
        REQUIRE(pref.width == label.getWidth());
        REQUIRE(pref.height == label.getHeight());
    }

    SECTION("Wrapped width is the widest visual line") {
        const int wA = measureTextWidth(font.get(), "AAA");
        const int wB = measureTextWidth(font.get(), "BBBB");
        const int widest = std::max(wA, wB);
        const int wrap = widest + 1;
        REQUIRE(measureTextWidth(font.get(), "AAA BBBB") > wrap);

        Label label(manager, 0, 0, "AAA BBBB", 16);
        label.setWrapWidth(wrap);
        REQUIRE(label.getWidth() == widest);
        REQUIRE(label.getHeight() == 2 * lineHeight);
    }

    SECTION("Long word is hard-broken on UTF-8 char boundaries") {
        const std::string longWord(60, 'W');
        Label label(manager, 0, 0, longWord, 16);
        label.setWrapWidth(100);
        REQUIRE(label.getWidth() > 0);
        REQUIRE(label.getWidth() <= 100);
        REQUIRE(label.getHeight() > lineHeight);
        REQUIRE(label.getHeight() % lineHeight == 0);
        REQUIRE(label.getHeight() / lineHeight >= 3);

        LayoutSize pref = label.getPreferredSize();
        REQUIRE(pref.width == label.getWidth());
        REQUIRE(pref.height == label.getHeight());
    }

    SECTION("UTF-8 text wraps safely") {
        std::string text;
        for (int i = 0; i < 24; ++i) {
            text += "ą中";
        }
        auto label = std::make_unique<Label>(manager, 0, 0, text, 16);
        Label* ptr = label.get();
        manager.addElement(std::move(label));
        ptr->setWrapWidth(60);
        REQUIRE(ptr->getWidth() > 0);
        REQUIRE(ptr->getWidth() <= 60);
        REQUIRE(ptr->getHeight() > lineHeight);
        REQUIRE(ptr->getHeight() % lineHeight == 0);
        REQUIRE(ptr->getText() == text);

        LayoutSize pref = ptr->getPreferredSize();
        REQUIRE(pref.width == ptr->getWidth());
        REQUIRE(pref.height == ptr->getHeight());
        manager.render();
    }

    SECTION("Explicit paragraphs and empty lines are preserved when wrapped") {
        Label label(manager, 0, 0, "AA\n\nB", 16);
        label.setWrapWidth(500);
        REQUIRE(label.getHeight() == 3 * lineHeight);
        REQUIRE(label.getWidth() == measureTextWidth(font.get(), "AA"));

        Label trailing(manager, 0, 0, "AA\n", 16);
        trailing.setWrapWidth(500);
        REQUIRE(trailing.getHeight() == 2 * lineHeight);

        Label leading(manager, 0, 0, "\nAA", 16);
        leading.setWrapWidth(500);
        REQUIRE(leading.getHeight() == 2 * lineHeight);
    }

    SECTION("Each explicit paragraph wraps independently") {
        const int wWord = std::max({
            measureTextWidth(font.get(), "AAAA"),
            measureTextWidth(font.get(), "BBBB"),
            measureTextWidth(font.get(), "CCCC"),
            measureTextWidth(font.get(), "DDDD")
        });
        const int wrap = wWord + 1;
        REQUIRE(measureTextWidth(font.get(), "AAAA BBBB") > wrap);
        REQUIRE(measureTextWidth(font.get(), "CCCC DDDD") > wrap);

        Label label(manager, 0, 0, "AAAA BBBB\nCCCC DDDD", 16);
        label.setWrapWidth(wrap);
        REQUIRE(label.getWidth() == wWord);
        REQUIRE(label.getHeight() == 4 * lineHeight);
    }

    SECTION("Empty text with wrap active stays 0x0") {
        Label label(manager, 0, 0, "", 16);
        label.setWrapWidth(100);
        REQUIRE(label.getWidth() == 0);
        REQUIRE(label.getHeight() == 0);
        LayoutSize pref = label.getPreferredSize();
        REQUIRE(pref.width == 0);
        REQUIRE(pref.height == 0);

        label.setText("Some long text that can wrap around");
        REQUIRE(label.getWidth() > 0);
        REQUIRE(label.getWidth() <= 100);
        REQUIRE(label.getHeight() > lineHeight);

        label.setText("");
        REQUIRE(label.getWidth() == 0);
        REQUIRE(label.getHeight() == 0);
    }

    SECTION("Disabling wrap restores the previous unwrapped layout") {
        const std::string longText = "The quick brown fox jumps over the lazy dog again and again";
        Label label(manager, 0, 0, longText, 16);
        const int width0 = label.getWidth();
        const int height0 = label.getHeight();
        const uint64_t key0 = label.getRenderCacheKeySuffix();

        label.setWrapWidth(100);
        REQUIRE(label.getWidth() <= 100);
        REQUIRE(label.getHeight() > height0);
        REQUIRE(label.getRenderCacheKeySuffix() != key0);

        label.setWrapWidth(0);
        REQUIRE(label.getWidth() == width0);
        REQUIRE(label.getHeight() == height0);
        REQUIRE(label.getRenderCacheKeySuffix() == key0);

        label.setWrapWidth(100);
        label.setWrapWidth(-1);
        REQUIRE(label.getWrapWidth() == -1);
        REQUIRE(label.getWidth() == width0);
        REQUIRE(label.getHeight() == height0);
    }
}

TEST_CASE("Label auto-height", "[label][wrap]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    auto font = manager.getFontManager().loadFont(constants::kDefaultFontPath, 16);
    REQUIRE(font != nullptr);
    const int lineHeight = TTF_GetFontHeight(font.get());
    const std::string longText = "one two three four five six seven eight nine ten eleven twelve";

    SECTION("Auto-height is enabled by default") {
        Label label(manager, 0, 0, longText, 16);
        REQUIRE(label.isAutoHeight());
        label.setWrapWidth(100);
        REQUIRE(label.getHeight() >= 2 * lineHeight);
        REQUIRE(label.getHeight() % lineHeight == 0);
        REQUIRE(label.getPreferredSize().height == label.getHeight());
    }

    SECTION("Disabling auto-height leaves manual height untouched") {
        Label label(manager, 0, 0, longText, 16);
        label.setWrapWidth(100);
        const int autoHeight = label.getHeight();
        REQUIRE(autoHeight > lineHeight);

        label.setAutoHeight(false);
        REQUIRE_FALSE(label.isAutoHeight());
        REQUIRE(label.getHeight() == autoHeight);

        label.setSize(100, 37);
        REQUIRE(label.getHeight() == 37);

        label.setText("a different long text that also wraps over several lines here");
        REQUIRE(label.getHeight() == 37);
        REQUIRE(label.getWidth() <= 100);

        LayoutSize pref = label.getPreferredSize();
        REQUIRE(pref.height > 37);
        REQUIRE(pref.height % lineHeight == 0);

        label.setAutoHeight(true);
        REQUIRE(label.isAutoHeight());
        REQUIRE(label.getHeight() == pref.height);
    }

    SECTION("Auto-height toggle affects only wrapped labels") {
        Label label(manager, 0, 0, "Short", 16);
        const int w0 = label.getWidth();
        const int h0 = label.getHeight();
        label.setAutoHeight(false);
        REQUIRE(label.getWidth() == w0);
        REQUIRE(label.getHeight() == h0);
        label.setText("A longer unwrapped single line of text");
        REQUIRE(label.getWidth() > w0);
        REQUIRE(label.getHeight() == h0);
    }
}

TEST_CASE("Label preferred size measurement", "[label][wrap]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    auto font = manager.getFontManager().loadFont(constants::kDefaultFontPath, 16);
    REQUIRE(font != nullptr);
    const int lineHeight = TTF_GetFontHeight(font.get());

    SECTION("Unwrapped single and multi-line preferred size matches label size") {
        Label single(manager, 0, 0, "Hello World", 16);
        LayoutSize pSingle = single.getPreferredSize();
        REQUIRE(pSingle.width == single.getWidth());
        REQUIRE(pSingle.height == single.getHeight());

        Label multi(manager, 0, 0, "Short\nTheLongestLine\nTiny", 16);
        LayoutSize pMulti = multi.getPreferredSize();
        REQUIRE(pMulti.width == multi.getWidth());
        REQUIRE(pMulti.height == multi.getHeight());
        REQUIRE(pMulti.height == 3 * lineHeight);
    }

    SECTION("maxWidth constrains measurement without mutating label state") {
        Label label(manager, 0, 0, "one two three four five six seven eight nine ten", 16);
        const int widthBefore = label.getWidth();
        const int heightBefore = label.getHeight();
        const uint64_t keyBefore = label.getRenderCacheKeySuffix();

        LayoutSize natural = label.getPreferredSize();
        REQUIRE(natural.width == widthBefore);
        REQUIRE(natural.height == heightBefore);

        LayoutSize constrained = label.getPreferredSize(90);
        REQUIRE(constrained.width > 0);
        REQUIRE(constrained.width <= 90);
        REQUIRE(constrained.height > natural.height);
        REQUIRE(constrained.height % lineHeight == 0);

        const Label& constLabel = label;
        LayoutSize constrainedConst = constLabel.getPreferredSize(90);
        REQUIRE(constrainedConst.width == constrained.width);
        REQUIRE(constrainedConst.height == constrained.height);

        REQUIRE(label.getWidth() == widthBefore);
        REQUIRE(label.getHeight() == heightBefore);
        REQUIRE(label.getRenderCacheKeySuffix() == keyBefore);
    }

    SECTION("Own wrap width and maxWidth use the tighter constraint") {
        Label label(manager, 0, 0, "one two three four five six seven eight nine ten", 16);
        label.setWrapWidth(120);
        LayoutSize own = label.getPreferredSize();
        REQUIRE(own.width == label.getWidth());
        REQUIRE(own.height == label.getHeight());
        REQUIRE(own.width <= 120);

        LayoutSize tighter = label.getPreferredSize(80);
        REQUIRE(tighter.width <= 80);
        REQUIRE(tighter.height >= own.height);

        LayoutSize looser = label.getPreferredSize(300);
        REQUIRE(looser.width <= 120);
        REQUIRE(looser.height == own.height);
    }

    SECTION("Empty text preferred size is zero") {
        Label label(manager, 0, 0, "", 16);
        LayoutSize pref = label.getPreferredSize();
        REQUIRE(pref.width == 0);
        REQUIRE(pref.height == 0);
        LayoutSize constrained = label.getPreferredSize(50);
        REQUIRE(constrained.width == 0);
        REQUIRE(constrained.height == 0);
    }
}

TEST_CASE("Label render cache key invalidation", "[label][wrap]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    Label label(manager, 0, 0, "wrap me please", 16);
    uint64_t last = label.getRenderCacheKeySuffix();

    auto expectChanged = [&]() {
        uint64_t current = label.getRenderCacheKeySuffix();
        REQUIRE(current != last);
        last = current;
    };

    label.setWrapWidth(80);
    expectChanged();

    label.setAutoHeight(false);
    expectChanged();

    label.setText("changed text");
    expectChanged();

    label.setFontSize(22);
    expectChanged();

    label.setHAlign(TextHAlign::Center);
    expectChanged();

    label.setVAlign(TextVAlign::Bottom);
    expectChanged();
}

TEST_CASE("Label wrapped block alignment", "[label][wrap][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    SDL_Renderer* renderer = helper.getRenderer();
    auto font = manager.getFontManager().loadFont(constants::kDefaultFontPath, 16);
    REQUIRE(font != nullptr);
    const int lineHeight = TTF_GetFontHeight(font.get());

    const int w4 = measureTextWidth(font.get(), "WWWW");
    const int total = measureTextWidth(font.get(), "WWWW W");
    REQUIRE(total > w4);
    const int wrapWidth = w4 + std::max(1, (total - w4) / 2);
    REQUIRE(wrapWidth > w4);
    REQUIRE(wrapWidth < total);

    const int labelX = 20;
    const int labelY = 20;
    const int boxW = 240;
    const int boxH = 8 * lineHeight;

    auto addWrappedLabel = [&]() {
        auto owned = std::make_unique<Label>(manager, labelX, labelY, "WWWW W", 16);
        Label* label = owned.get();
        label->setTextColor(ElementState::Normal, SDL_Color{255, 255, 255, 255});
        label->setWrapWidth(wrapWidth);
        REQUIRE(label->getHeight() == 2 * lineHeight);
        label->setSize(boxW, boxH);
        manager.addElement(std::move(owned));
        return label;
    };

    SECTION("Horizontal alignment applies per visual line") {
        Label* label = addWrappedLabel();
        SDL_Rect line1Region{labelX, labelY, boxW, lineHeight};
        SDL_Rect line2Region{labelX, labelY + lineHeight, boxW, lineHeight};

        label->setAlignment(TextHAlign::Left, TextVAlign::Top);
        renderOnBlack(manager, renderer);
        TextPixelBounds left1 = scanTextPixels(renderer, line1Region);
        TextPixelBounds left2 = scanTextPixels(renderer, line2Region);
        REQUIRE(left1.any);
        REQUIRE(left2.any);
        REQUIRE(left1.minX <= 2);
        REQUIRE(left2.minX <= 2);

        label->setAlignment(TextHAlign::Center, TextVAlign::Top);
        renderOnBlack(manager, renderer);
        TextPixelBounds center1 = scanTextPixels(renderer, line1Region);
        TextPixelBounds center2 = scanTextPixels(renderer, line2Region);
        REQUIRE(center1.any);
        REQUIRE(center2.any);
        REQUIRE(center1.minX > left1.minX + 5);
        REQUIRE(center2.minX > left2.minX + 5);
        REQUIRE(center2.minX > center1.minX + 5);

        label->setAlignment(TextHAlign::Right, TextVAlign::Top);
        renderOnBlack(manager, renderer);
        TextPixelBounds right1 = scanTextPixels(renderer, line1Region);
        TextPixelBounds right2 = scanTextPixels(renderer, line2Region);
        REQUIRE(right1.any);
        REQUIRE(right2.any);
        REQUIRE(right1.minX > center1.minX + 5);
        REQUIRE(right2.minX > center2.minX + 5);
        REQUIRE(right1.maxX <= boxW - 1);
        REQUIRE(right2.maxX <= boxW - 1);
        REQUIRE(right1.maxX >= boxW - 4);
        REQUIRE(right2.maxX >= boxW - 4);
    }

    SECTION("Vertical alignment applies to the whole wrapped block") {
        Label* label = addWrappedLabel();
        SDL_Rect boxRegion{labelX, labelY, boxW, boxH};
        const int blockHeight = 2 * lineHeight;

        label->setAlignment(TextHAlign::Left, TextVAlign::Top);
        renderOnBlack(manager, renderer);
        TextPixelBounds top = scanTextPixels(renderer, boxRegion);
        REQUIRE(top.any);

        label->setAlignment(TextHAlign::Left, TextVAlign::Middle);
        renderOnBlack(manager, renderer);
        TextPixelBounds middle = scanTextPixels(renderer, boxRegion);
        REQUIRE(middle.any);

        label->setAlignment(TextHAlign::Left, TextVAlign::Bottom);
        renderOnBlack(manager, renderer);
        TextPixelBounds bottom = scanTextPixels(renderer, boxRegion);
        REQUIRE(bottom.any);

        REQUIRE(middle.minY == top.minY + (boxH - blockHeight) / 2);
        REQUIRE(bottom.minY == top.minY + (boxH - blockHeight));
        REQUIRE(bottom.maxY < boxH);
    }
}
