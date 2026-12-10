#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/gui_manager.hpp"
#include "../src/button.hpp"
#include "../src/panel.hpp"
#include "../src/label.hpp"
#include "../src/text_input.hpp"
#include "../src/theme.hpp"
#include "../src/style.hpp"
#include "../src/constants.hpp"
#include "../src/composite/dialog_box.hpp"
#include "../src/string_grid.hpp"

TEST_CASE("GUIManager Element Management", "[gui_manager][elements]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("addElement adds elements and returns pointer") {
        auto button = std::make_unique<Button>(manager, 10, 10, 100, 40, "Test");
        Button* rawPtr = button.get();
        GUIElement* returnedPtr = manager.addElement(std::move(button));
        
        REQUIRE(returnedPtr == rawPtr);
        REQUIRE(returnedPtr != nullptr);
    }

    SECTION("Elements added to manager receive proper initialization") {
        auto button = std::make_unique<Button>(manager, 50, 50, 100, 40, "Init");
        Button* btnPtr = button.get();
        manager.addElement(std::move(button));
        
        REQUIRE(btnPtr->getX() == 50);
        REQUIRE(btnPtr->getY() == 50);
        REQUIRE(btnPtr->getWidth() == 100);
        REQUIRE(btnPtr->getHeight() == 40);
        REQUIRE(btnPtr->isEnabled());
        REQUIRE(btnPtr->isVisible());
    }

    SECTION("Multiple elements can be added") {
        auto btn1 = std::make_unique<Button>(manager, 10, 10, 80, 30, "Btn1");
        auto btn2 = std::make_unique<Button>(manager, 100, 10, 80, 30, "Btn2");
        auto panel = std::make_unique<Panel>(manager, 200, 10, 100, 50);
        
        Button* btn1Ptr = btn1.get();
        Button* btn2Ptr = btn2.get();
        Panel* panelPtr = panel.get();
        
        manager.addElement(std::move(btn1));
        manager.addElement(std::move(btn2));
        manager.addElement(std::move(panel));
        
        REQUIRE(btn1Ptr != nullptr);
        REQUIRE(btn2Ptr != nullptr);
        REQUIRE(panelPtr != nullptr);
        
        REQUIRE(manager.findElementAt(20, 20) == btn1Ptr);
        REQUIRE(manager.findElementAt(120, 20) == btn2Ptr);
        REQUIRE(manager.findElementAt(220, 30) == panelPtr);
    }

    SECTION("Elements can be added in different order") {
        auto btnA = std::make_unique<Button>(manager, 0, 0, 50, 50, "");
        auto btnB = std::make_unique<Button>(manager, 100, 0, 50, 50, "");
        auto btnC = std::make_unique<Button>(manager, 200, 0, 50, 50, "");
        
        Button* ptrA = btnA.get();
        Button* ptrB = btnB.get();
        Button* ptrC = btnC.get();
        
        manager.addElement(std::move(btnC));
        manager.addElement(std::move(btnA));
        manager.addElement(std::move(btnB));
        
        REQUIRE(manager.findElementAt(25, 25) == ptrA);
        REQUIRE(manager.findElementAt(125, 25) == ptrB);
        REQUIRE(manager.findElementAt(225, 25) == ptrC);
    }
}

TEST_CASE("GUIManager Event Processing - Mouse Motion", "[gui_manager][events][mouse]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("processEvent handles mouse motion events") {
        auto button = std::make_unique<Button>(manager, 10, 10, 100, 40, "Hover");
        Button* btn = button.get();
        manager.addElement(std::move(button));
        
        REQUIRE(btn->getState() == ElementState::Normal);
        
        manager.processEvent(helper.createMouseMotion(20, 20));
        REQUIRE(btn->getState() == ElementState::Hover);
        
        manager.processEvent(helper.createMouseMotion(400, 400));
        REQUIRE(btn->getState() == ElementState::Normal);
    }

    SECTION("Mouse motion events forwarded to appropriate elements based on position") {
        auto btn1 = std::make_unique<Button>(manager, 0, 0, 100, 50, "Btn1");
        auto btn2 = std::make_unique<Button>(manager, 150, 0, 100, 50, "Btn2");
        Button* ptr1 = btn1.get();
        Button* ptr2 = btn2.get();
        manager.addElement(std::move(btn1));
        manager.addElement(std::move(btn2));
        
        manager.processEvent(helper.createMouseMotion(50, 25));
        REQUIRE(ptr1->getState() == ElementState::Hover);
        REQUIRE(ptr2->getState() == ElementState::Normal);
        
        manager.processEvent(helper.createMouseMotion(200, 25));
        REQUIRE(ptr1->getState() == ElementState::Normal);
        REQUIRE(ptr2->getState() == ElementState::Hover);
    }
}

TEST_CASE("GUIManager Event Processing - Mouse Button", "[gui_manager][events][mouse]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("processEvent handles mouse button events") {
        auto button = std::make_unique<Button>(manager, 10, 10, 100, 40, "Click");
        Button* btn = button.get();
        int clicks = 0;
        button->setOnClickCallback([&](GUIElement*) { ++clicks; });
        manager.addElement(std::move(button));
        
        manager.processEvent(helper.createMouseMotion(20, 20));
        REQUIRE(btn->getState() == ElementState::Hover);
        
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 20, 20));
        REQUIRE(btn->getState() == ElementState::Pressed);
        
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 20, 20));
        REQUIRE(clicks == 1);
        REQUIRE(btn->getState() == ElementState::Hover);
    }

    SECTION("Mouse button events forwarded to element at position") {
        auto btn1 = std::make_unique<Button>(manager, 0, 0, 100, 50, "Btn1");
        auto btn2 = std::make_unique<Button>(manager, 150, 0, 100, 50, "Btn2");
        int clicks1 = 0;
        int clicks2 = 0;
        btn1->setOnClickCallback([&](GUIElement*) { ++clicks1; });
        btn2->setOnClickCallback([&](GUIElement*) { ++clicks2; });
        manager.addElement(std::move(btn1));
        manager.addElement(std::move(btn2));
        
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 50, 25));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 50, 25));
        REQUIRE(clicks1 == 1);
        REQUIRE(clicks2 == 0);
        
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 200, 25));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 200, 25));
        REQUIRE(clicks1 == 1);
        REQUIRE(clicks2 == 1);
    }
}

TEST_CASE("GUIManager Event Processing - Keyboard", "[gui_manager][events][keyboard]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("processEvent handles keyboard events when element has focus") {
        auto input = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* inputPtr = input.get();
        manager.addElement(std::move(input));
        
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 20, 20));
        REQUIRE(inputPtr->hasKeyboardFocus());
        
        manager.processEvent(helper.createTextInputEvent("H"));
        REQUIRE(inputPtr->getText() == "H");
        
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_BACKSPACE));
        REQUIRE(inputPtr->getText().empty());
    }

    SECTION("Keyboard events ignored when no element has focus") {
        auto input = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* inputPtr = input.get();
        manager.addElement(std::move(input));
        
        REQUIRE_FALSE(inputPtr->hasKeyboardFocus());
        
        manager.processEvent(helper.createTextInputEvent("A"));
        REQUIRE(inputPtr->getText().empty());
        
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_BACKSPACE));
        REQUIRE(inputPtr->getText().empty());
    }
}

TEST_CASE("GUIManager Event Processing - Mouse Wheel", "[gui_manager][events][wheel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("processEvent handles mouse wheel events") {
        auto panel = std::make_unique<Panel>(manager, 10, 10, 200, 150);
        Panel* panelPtr = panel.get();
        manager.addElement(std::move(panel));
        
        manager.processEvent(helper.createMouseWheel(1, 0));
        
        SDL_Event wheelDown = helper.createMouseWheel(-1, 0);
        manager.processEvent(wheelDown);
    }

    SECTION("Mouse wheel events are processed by event loop") {
        SDL_Event wheelEvent = helper.createMouseWheel(5, 0);
        bool processed = manager.processEvent(wheelEvent);
        REQUIRE_FALSE(processed);
    }
}

TEST_CASE("GUIManager Rendering", "[gui_manager][render]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("render renders all visible elements") {
        auto btn1 = std::make_unique<Button>(manager, 10, 10, 100, 40, "Btn1");
        auto btn2 = std::make_unique<Button>(manager, 150, 10, 100, 40, "Btn2");
        Button* ptr1 = btn1.get();
        Button* ptr2 = btn2.get();
        manager.addElement(std::move(btn1));
        manager.addElement(std::move(btn2));
        
        ptr1->setVisible(true);
        ptr2->setVisible(true);
        
        manager.render();
        
        REQUIRE(ptr1->isVisible());
        REQUIRE(ptr2->isVisible());
    }

    SECTION("render handles hidden elements correctly") {
        auto btn1 = std::make_unique<Button>(manager, 10, 10, 100, 40, "Visible");
        auto btn2 = std::make_unique<Button>(manager, 150, 10, 100, 40, "Hidden");
        Button* ptr1 = btn1.get();
        Button* ptr2 = btn2.get();
        manager.addElement(std::move(btn1));
        manager.addElement(std::move(btn2));
        
        ptr2->setVisible(false);
        
        manager.render();
        
        REQUIRE(ptr1->isVisible());
        REQUIRE_FALSE(ptr2->isVisible());
    }

    SECTION("update updates manager state") {
        auto btn = std::make_unique<Button>(manager, 10, 10, 100, 40, "Test");
        manager.addElement(std::move(btn));
        
        manager.update();
        
        REQUIRE(manager.getTimerManager() != nullptr);
        REQUIRE(manager.getAnimationManager() != nullptr);
    }
}

TEST_CASE("GUIManager Focus Management", "[gui_manager][focus]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setKeyboardFocus sets focused element") {
        auto input1 = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        auto input2 = std::make_unique<TextInput>(manager, 10, 50, 200, 30);
        TextInput* ptr1 = input1.get();
        TextInput* ptr2 = input2.get();
        manager.addElement(std::move(input1));
        manager.addElement(std::move(input2));
        
        manager.setKeyboardFocus(ptr1);
        REQUIRE(ptr1->hasKeyboardFocus());
        REQUIRE_FALSE(ptr2->hasKeyboardFocus());
        
        manager.setKeyboardFocus(ptr2);
        REQUIRE_FALSE(ptr1->hasKeyboardFocus());
        REQUIRE(ptr2->hasKeyboardFocus());
    }

    SECTION("getKeyboardFocus returns focused element") {
        auto input = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* ptr = input.get();
        manager.addElement(std::move(input));
        
        REQUIRE(manager.getKeyboardFocus() == nullptr);
        
        manager.setKeyboardFocus(ptr);
        REQUIRE(manager.getKeyboardFocus() == ptr);
        
        manager.setKeyboardFocus(nullptr);
        REQUIRE(manager.getKeyboardFocus() == nullptr);
    }

    SECTION("Keyboard focus affects which element receives key events") {
        auto input1 = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        auto input2 = std::make_unique<TextInput>(manager, 10, 50, 200, 30);
        TextInput* ptr1 = input1.get();
        TextInput* ptr2 = input2.get();
        manager.addElement(std::move(input1));
        manager.addElement(std::move(input2));
        
        manager.setKeyboardFocus(ptr1);
        manager.processEvent(helper.createTextInputEvent("A"));
        REQUIRE(ptr1->getText() == "A");
        REQUIRE(ptr2->getText().empty());
        
        manager.setKeyboardFocus(ptr2);
        manager.processEvent(helper.createTextInputEvent("B"));
        REQUIRE(ptr1->getText() == "A");
        REQUIRE(ptr2->getText() == "B");
    }

    SECTION("Click on focusable element gives it keyboard focus") {
        auto input = std::make_unique<TextInput>(manager, 50, 50, 200, 30);
        TextInput* ptr = input.get();
        manager.addElement(std::move(input));
        
        REQUIRE_FALSE(ptr->hasKeyboardFocus());
        
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 55, 55));
        
        REQUIRE(ptr->hasKeyboardFocus());
        REQUIRE(manager.getKeyboardFocus() == ptr);
    }

    SECTION("Focus lost and gained callbacks are invoked") {
        class FocusTestElement : public GUIElement {
        public:
            int focusGainedCount = 0;
            int focusLostCount = 0;
            
            FocusTestElement(GUIManager& m, int x, int y, int w, int h)
                : GUIElement(m, x, y, w, h) {
                setCanGetKeyboardFocus(true);
            }
            
            void onFocusGained() override { ++focusGainedCount; }
            void onFocusLost() override { ++focusLostCount; }
            
            ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
            void draw(SDL_Renderer*) override {}
        };
        
        auto elem = std::make_unique<FocusTestElement>(manager, 10, 10, 100, 30);
        FocusTestElement* ptr = elem.get();
        manager.addElement(std::move(elem));
        
        REQUIRE(ptr->focusGainedCount == 0);
        REQUIRE(ptr->focusLostCount == 0);
        
        manager.setKeyboardFocus(ptr);
        REQUIRE(ptr->focusGainedCount == 1);
        REQUIRE(ptr->focusLostCount == 0);
        
        manager.setKeyboardFocus(nullptr);
        REQUIRE(ptr->focusGainedCount == 1);
        REQUIRE(ptr->focusLostCount == 1);
        
        manager.setKeyboardFocus(ptr);
        REQUIRE(ptr->focusGainedCount == 2);
        REQUIRE(ptr->focusLostCount == 1);
    }
}

TEST_CASE("GUIManager Mouse Capture", "[gui_manager][capture]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("captureMouse captures mouse for element") {
        class CaptureTestElement : public GUIElement {
        public:
            int captureGainedCount = 0;
            int captureLostCount = 0;
            
            CaptureTestElement(GUIManager& m, int x, int y, int w, int h)
                : GUIElement(m, x, y, w, h) {}
            
            void onMouseCaptureGained() override { ++captureGainedCount; }
            void onMouseCaptureLost() override { ++captureLostCount; }
            
            ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
            void draw(SDL_Renderer*) override {}
        };
        
        auto elem = std::make_unique<CaptureTestElement>(manager, 10, 10, 100, 30);
        CaptureTestElement* ptr = elem.get();
        manager.addElement(std::move(elem));
        
        REQUIRE(ptr->captureGainedCount == 0);
        REQUIRE(ptr->captureLostCount == 0);
        
        manager.captureMouse(ptr);
        REQUIRE(ptr->captureGainedCount == 1);
        REQUIRE(ptr->captureLostCount == 0);
    }

    SECTION("releaseMouse releases mouse capture") {
        class CaptureTestElement : public GUIElement {
        public:
            int captureGainedCount = 0;
            int captureLostCount = 0;
            
            CaptureTestElement(GUIManager& m, int x, int y, int w, int h)
                : GUIElement(m, x, y, w, h) {}
            
            void onMouseCaptureGained() override { ++captureGainedCount; }
            void onMouseCaptureLost() override { ++captureLostCount; }
            
            ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
            void draw(SDL_Renderer*) override {}
        };
        
        auto elem = std::make_unique<CaptureTestElement>(manager, 10, 10, 100, 30);
        CaptureTestElement* ptr = elem.get();
        manager.addElement(std::move(elem));
        
        manager.captureMouse(ptr);
        REQUIRE(ptr->captureGainedCount == 1);
        
        manager.releaseMouse();
        REQUIRE(ptr->captureLostCount == 1);
    }

    SECTION("Mouse capture affects event routing") {
        class CaptureTestElement : public GUIElement {
        public:
            std::vector<Uint32> receivedEvents;
            
            CaptureTestElement(GUIManager& m, int x, int y, int w, int h)
                : GUIElement(m, x, y, w, h) {}
            
            bool handleEvent(const SDL_Event& e) override {
                receivedEvents.push_back(e.type);
                return true;
            }
            
            ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
            void draw(SDL_Renderer*) override {}
        };
        
        auto capturing = std::make_unique<CaptureTestElement>(manager, 10, 10, 100, 100);
        auto other = std::make_unique<CaptureTestElement>(manager, 150, 10, 100, 100);
        CaptureTestElement* capturePtr = capturing.get();
        CaptureTestElement* otherPtr = other.get();
        manager.addElement(std::move(capturing));
        manager.addElement(std::move(other));
        
        manager.captureMouse(capturePtr);
        
        manager.processEvent(helper.createMouseMotion(200, 50));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 200, 50));
        
        REQUIRE(capturePtr->receivedEvents.size() == 2);
        REQUIRE(otherPtr->receivedEvents.empty());
        
        manager.releaseMouse();
        
        manager.processEvent(helper.createMouseMotion(200, 50));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 200, 50));
        
        REQUIRE(otherPtr->receivedEvents.size() >= 1);
    }
}

TEST_CASE("GUIManager Theme", "[gui_manager][theme]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("setTheme sets custom theme") {
        Theme customTheme;
        Style btnStyle;
        btnStyle.backgroundColor = SDL_Color{100, 100, 100, 255};
        customTheme.setStyle(ComponentType::Button, btnStyle);
        
        manager.setTheme(customTheme);
        
        REQUIRE(manager.getTheme().getStyle(ComponentType::Button).backgroundColor.has_value());
        REQUIRE(manager.getTheme().getStyle(ComponentType::Button).backgroundColor->r == 100);
    }

    SECTION("getTheme returns current theme") {
        Theme& theme = manager.getTheme();
        REQUIRE_NOTHROW(theme.getStyle(ComponentType::Button));
        REQUIRE_NOTHROW(theme.getDefaultStyle());
    }

    SECTION("Setting theme marks all elements dirty") {
        auto btn1 = std::make_unique<Button>(manager, 10, 10, 100, 40, "Btn1");
        auto btn2 = std::make_unique<Button>(manager, 150, 10, 100, 40, "Btn2");
        manager.addElement(std::move(btn1));
        manager.addElement(std::move(btn2));
        
        Theme newTheme = Theme::createDefaultTheme();
        manager.setTheme(newTheme);
        
        manager.render();
    }
}

TEST_CASE("GUIManager Resource Managers", "[gui_manager][resources]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("getFontManager returns valid FontManager") {
        FontManager& fm = manager.getFontManager();
        REQUIRE(fm.isInitialized());
        REQUIRE(fm.getDefaultFont() != nullptr);
    }

    SECTION("getTextureManager returns valid TextureManager") {
        TextureManager& tm = manager.getTextureManager();
        REQUIRE(tm.getCacheSize() >= 0);
    }

    SECTION("getTimerManager returns valid TimerManager") {
        TimerManager* tm = manager.getTimerManager();
        REQUIRE(tm != nullptr);
    }

    SECTION("getAnimationManager returns valid AnimationManager") {
        AnimationManager* am = manager.getAnimationManager();
        REQUIRE(am != nullptr);
    }

    SECTION("getRenderer returns the SDL renderer") {
        SDL_Renderer* renderer = manager.getRenderer();
        REQUIRE(renderer != nullptr);
        REQUIRE(renderer == helper.getRenderer());
    }
}

TEST_CASE("GUIManager Tooltip", "[gui_manager][tooltip]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("showTooltip displays tooltip") {
        auto button = std::make_unique<Button>(manager, 10, 10, 100, 40, "Test");
        Button* btn = button.get();
        manager.addElement(std::move(button));
        
        manager.showTooltip(btn, "Tooltip text");
        
        manager.render();
    }

    SECTION("hideTooltip hides tooltip") {
        auto button = std::make_unique<Button>(manager, 10, 10, 100, 40, "Test");
        Button* btn = button.get();
        manager.addElement(std::move(button));
        
        manager.showTooltip(btn, "Tooltip text");
        manager.hideTooltip();
        
        manager.render();
    }

    SECTION("Tooltip can be shown multiple times") {
        auto btn1 = std::make_unique<Button>(manager, 10, 10, 100, 40, "Btn1");
        auto btn2 = std::make_unique<Button>(manager, 150, 10, 100, 40, "Btn2");
        Button* ptr1 = btn1.get();
        Button* ptr2 = btn2.get();
        manager.addElement(std::move(btn1));
        manager.addElement(std::move(btn2));
        
        manager.showTooltip(ptr1, "First tooltip");
        manager.hideTooltip();
        manager.showTooltip(ptr2, "Second tooltip");
        manager.hideTooltip();
    }

    SECTION("Multi-line tooltip panel fits all lines") {
        auto font = manager.getFontManager().loadFont(constants::kDefaultFontPath, constants::kTooltipFontSize);
        REQUIRE(font != nullptr);
        int lineHeight = TTF_GetFontHeight(font.get());

        auto button = std::make_unique<Button>(manager, 10, 10, 100, 40, "Test");
        Button* btn = button.get();
        manager.addElement(std::move(button));

        Label widestRef(manager, 0, 0, "Second much longer line", constants::kTooltipFontSize);
        manager.showTooltip(btn, "First\nSecond much longer line\nThird");

        GUIElement* tip = manager.getActiveTooltip();
        REQUIRE(tip != nullptr);
        REQUIRE(tip->getWidth() == widestRef.getWidth() + 2 * constants::kTooltipPadding);
        REQUIRE(tip->getHeight() == 3 * lineHeight + 2 * constants::kTooltipPadding);

        manager.render();

        SECTION("Single-line tooltip shrinks back") {
            Label singleRef(manager, 0, 0, "Short", constants::kTooltipFontSize);
            manager.showTooltip(btn, "Short");
            tip = manager.getActiveTooltip();
            REQUIRE(tip != nullptr);
            REQUIRE(tip->getWidth() == singleRef.getWidth() + 2 * constants::kTooltipPadding);
            REQUIRE(tip->getHeight() == singleRef.getHeight() + 2 * constants::kTooltipPadding);
        }
    }
}

TEST_CASE("GUIManager Element Finding", "[gui_manager][finding]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("findElementAt finds element at coordinates") {
        auto btn1 = std::make_unique<Button>(manager, 10, 10, 100, 40, "");
        auto btn2 = std::make_unique<Button>(manager, 150, 10, 100, 40, "");
        auto panel = std::make_unique<Panel>(manager, 10, 100, 200, 100);
        Button* ptr1 = btn1.get();
        Button* ptr2 = btn2.get();
        Panel* panelPtr = panel.get();
        manager.addElement(std::move(btn1));
        manager.addElement(std::move(btn2));
        manager.addElement(std::move(panel));
        
        REQUIRE(manager.findElementAt(50, 25) == ptr1);
        REQUIRE(manager.findElementAt(175, 25) == ptr2);
        REQUIRE(manager.findElementAt(50, 150) == panelPtr);
    }

    SECTION("findElementAt returns nullptr for empty areas") {
        auto btn = std::make_unique<Button>(manager, 10, 10, 100, 40, "");
        manager.addElement(std::move(btn));
        
        REQUIRE(manager.findElementAt(500, 500) == nullptr);
        REQUIRE(manager.findElementAt(200, 200) == nullptr);
        REQUIRE(manager.findElementAt(0, 0) == nullptr);
        REQUIRE(manager.findElementAt(150, 25) == nullptr);
    }

    SECTION("findElementAt finds child elements") {
        auto panel = std::make_unique<Panel>(manager, 50, 50, 200, 150);
        Panel* panelPtr = panel.get();
        
        auto childBtn = std::make_unique<Button>(manager, 10, 10, 80, 40, "");
        Button* childPtr = childBtn.get();
        panelPtr->addChild(std::move(childBtn));
        
        manager.addElement(std::move(panel));
        
        int childX = 50 + 10 + 40;
        int childY = 50 + 10 + 20;
        REQUIRE(manager.findElementAt(childX, childY) == childPtr);
        
        REQUIRE(manager.findElementAt(50 + 50, 50 + 100) == panelPtr);
    }

    SECTION("findElementAt returns nullptr when elements are hidden") {
        auto btn = std::make_unique<Button>(manager, 10, 10, 100, 40, "Hidden");
        Button* ptr = btn.get();
        manager.addElement(std::move(btn));
        
        ptr->setVisible(false);
        
        REQUIRE(manager.findElementAt(50, 25) == nullptr);
    }
}

TEST_CASE("GUIManager Cleanup", "[gui_manager][cleanup]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("cleanup removes elements marked for deletion") {
        auto btn1 = std::make_unique<Button>(manager, 10, 10, 100, 40, "");
        auto btn2 = std::make_unique<Button>(manager, 150, 10, 100, 40, "");
        Button* ptr1 = btn1.get();
        Button* ptr2 = btn2.get();
        manager.addElement(std::move(btn1));
        manager.addElement(std::move(btn2));
        
        ptr2->markForDeletion();
        
        manager.cleanup();
        
        REQUIRE(manager.findElementAt(50, 25) == ptr1);
        REQUIRE(manager.findElementAt(175, 25) == nullptr);
    }

    SECTION("cleanup clears focus when focused element is deleted") {
        auto input = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* ptr = input.get();
        manager.addElement(std::move(input));
        
        manager.setKeyboardFocus(ptr);
        REQUIRE(manager.getKeyboardFocus() == ptr);
        
        ptr->markForDeletion();
        manager.cleanup();
        
        REQUIRE(manager.getKeyboardFocus() == nullptr);
    }

    SECTION("cleanup releases mouse capture when captured element is deleted") {
        class CaptureTestElement : public GUIElement {
        public:
            CaptureTestElement(GUIManager& m, int x, int y, int w, int h)
                : GUIElement(m, x, y, w, h) {}
            ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
            void draw(SDL_Renderer*) override {}
        };
        
        auto elem = std::make_unique<CaptureTestElement>(manager, 10, 10, 100, 30);
        CaptureTestElement* ptr = elem.get();
        manager.addElement(std::move(elem));
        
        manager.captureMouse(ptr);
        
        ptr->markForDeletion();
        manager.cleanup();
    }
}

TEST_CASE("GUIManager Constructor", "[gui_manager][constructor]") {
    TestHelper helper;
    SDL_Renderer* renderer = helper.getRenderer();

    SECTION("GUIManager constructor accepts renderer + NonZero viewport") {
        GUIManager manager(renderer, Viewport{800, 600});
        REQUIRE(manager.getRenderer() == renderer);
        int w = 0, h = 0;
        manager.getWindowSize(w, h);
        REQUIRE(w == 800);
        REQUIRE(h == 600);
    }

    SECTION("GUIManager rejects a zero viewport") {
        REQUIRE_THROWS_AS(GUIManager(renderer, Viewport{0, 0}), std::invalid_argument);
        REQUIRE_THROWS_AS(GUIManager(renderer, Viewport{800, 0}), std::invalid_argument);
    }

    SECTION("GUIManager initializes resource managers") {
        GUIManager manager(renderer, Viewport{800, 600});
        REQUIRE(manager.getFontManager().isInitialized());
        REQUIRE(manager.getTimerManager() != nullptr);
        REQUIRE(manager.getAnimationManager() != nullptr);
    }

    SECTION("GUIManager initializes default theme") {
        GUIManager manager(renderer, Viewport{800, 600});
        Theme& theme = manager.getTheme();
        REQUIRE_NOTHROW(theme.getStyle(ComponentType::Button));
        REQUIRE_NOTHROW(theme.getDefaultStyle());
    }
}
TEST_CASE("GUIManager requestFocus policy (1b)", "[gui_manager][focus]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("grants focus to focusable enabled visible widget") {
        auto btn = std::make_unique<Button>(manager, 10, 10, 100, 40, "F");
        Button* raw = btn.get();
        manager.addElement(std::move(btn));
        REQUIRE(manager.requestFocus(raw));
        REQUIRE(manager.getKeyboardFocus() == raw);
    }

    SECTION("rejects disabled widget, focus unchanged") {
        auto btn = std::make_unique<Button>(manager, 10, 10, 100, 40, "D");
        Button* raw = btn.get();
        raw->setEnabled(false);
        manager.addElement(std::move(btn));
        REQUIRE_FALSE(manager.requestFocus(raw));
        REQUIRE(manager.getKeyboardFocus() == nullptr);
    }

    SECTION("rejects non-focusable widget and invisible widget") {
        auto panel = std::make_unique<Panel>(manager, 10, 10, 100, 40);
        Panel* praw = panel.get();
        manager.addElement(std::move(panel));
        REQUIRE_FALSE(manager.requestFocus(praw));

        auto btn = std::make_unique<Button>(manager, 200, 10, 100, 40, "H");
        Button* braw = btn.get();
        braw->setVisible(false);
        manager.addElement(std::move(btn));
        REQUIRE_FALSE(manager.requestFocus(braw));
        REQUIRE(manager.getKeyboardFocus() == nullptr);
    }

    SECTION("nullptr clears focus") {
        auto btn = std::make_unique<Button>(manager, 10, 10, 100, 40, "C");
        Button* raw = btn.get();
        manager.addElement(std::move(btn));
        REQUIRE(manager.requestFocus(raw));
        REQUIRE(manager.requestFocus(nullptr));
        REQUIRE(manager.getKeyboardFocus() == nullptr);
    }

    SECTION("click on inert panel clears text field focus (unified click-outside)") {
        auto input = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* iraw = input.get();
        manager.addElement(std::move(input));
        auto panel = std::make_unique<Panel>(manager, 10, 100, 200, 100);
        manager.addElement(std::move(panel));

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 20, 20));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 20, 20));
        REQUIRE(manager.getKeyboardFocus() == iraw);

        // Click on the inert panel: no focusable hit -> focus cleared.
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 20, 120));
        REQUIRE(manager.getKeyboardFocus() == nullptr);
    }

    SECTION("click on button does not steal focus from a text field") {
        auto input = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* iraw = input.get();
        manager.addElement(std::move(input));
        auto btn = std::make_unique<Button>(manager, 10, 100, 200, 40, "B");
        Button* braw = btn.get();
        manager.addElement(std::move(btn));

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 20, 20));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 20, 20));
        REQUIRE(manager.getKeyboardFocus() == iraw);

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 20, 110));
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 20, 110));
        // Point 1: focus is policy-driven; Button no longer steals it on press.
        REQUIRE(manager.getKeyboardFocus() == iraw);
    }
}

TEST_CASE("GUIManager OverlayStack", "[gui_manager][overlay]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("modal dialog captures Tab focus, release after close") {
        auto bg = std::make_unique<Button>(manager, 10, 10, 100, 40, "BG");
        Button* bgRaw = bg.get();
        manager.addElement(std::move(bg));

        // Bez overlaya Tab ląduje na tle.
        manager.focusNextElement(true);
        REQUIRE(manager.getKeyboardFocus() == bgRaw);

        auto dialog = DialogBox::createConfirm(manager, "Sure?", "Tak", "Nie");
        DialogBox* dlgRaw = dialog.get();
        manager.addElement(std::move(dialog));

        // Z modalem Tab krąży tylko w dialogu (OverlayStack, nie pełny skan).
        manager.setKeyboardFocus(nullptr);
        manager.focusNextElement(true);
        GUIElement* inDlg = manager.getKeyboardFocus();
        REQUIRE(inDlg != nullptr);
        REQUIRE(inDlg != bgRaw);
        REQUIRE(inDlg->getParent() != nullptr);

        // Render przechodzi przez overlay pass bez wywrotki.
        REQUIRE_NOTHROW(manager.render());

        dlgRaw->close();
        manager.cleanup();
        REQUIRE_NOTHROW(manager.render());

        // Po zamknięciu Tab wraca na tło.
        manager.setKeyboardFocus(nullptr);
        manager.focusNextElement(true);
        REQUIRE(manager.getKeyboardFocus() == bgRaw);
    }

    SECTION("two overlays: topmost wins, closing restores previous") {
        auto dlg1 = DialogBox::createAlert(manager, "First", "OK");
        DialogBox* raw1 = dlg1.get();
        manager.addElement(std::move(dlg1));
        auto dlg2 = DialogBox::createAlert(manager, "Second", "OK");
        DialogBox* raw2 = dlg2.get();
        manager.addElement(std::move(dlg2));

        manager.setKeyboardFocus(nullptr);
        manager.focusNextElement(true);
        GUIElement* top = manager.getKeyboardFocus();
        REQUIRE(top != nullptr);
        // Fokus musi pochodzić z górnego (ostatniego) dialogu.
        for (GUIElement* cur = top; cur; cur = cur->getParent()) {
            if (cur == raw1) FAIL("focus landed in bottom dialog instead of topmost");
            if (cur == raw2) break;
        }
        REQUIRE_NOTHROW(manager.render());

        raw2->close();
        manager.cleanup();
        manager.setKeyboardFocus(nullptr);
        manager.focusNextElement(true);
        GUIElement* back = manager.getKeyboardFocus();
        REQUIRE(back != nullptr);
        bool inside1 = false;
        for (GUIElement* cur = back; cur; cur = cur->getParent()) {
            if (cur == raw1) { inside1 = true; break; }
        }
        REQUIRE(inside1);
    }

    SECTION("StringGrid editing flips overlay membership without crash") {
        auto grid = std::make_unique<StringGrid>(manager, 10, 10, 400, 300, 5, 5);
        StringGrid* graw = grid.get();
        manager.addElement(std::move(grid));

        REQUIRE_FALSE(graw->isOverlay());
        REQUIRE_NOTHROW(manager.render());

        graw->startEditing(1, 1);
        REQUIRE(graw->isOverlay());
        REQUIRE_NOTHROW(manager.render());

        graw->stopEditing();
        REQUIRE_FALSE(graw->isOverlay());
        REQUIRE_NOTHROW(manager.render());
        manager.cleanup();
    }
}

// Pending-deletion counter: cleanup() early-returns when nothing was marked
// and resets the counter after the one full recursive pass.
TEST_CASE("GUIManager cleanup pending counter", "[gui_manager][cleanup]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("no marks -> cleanup is a no-op and the counter stays 0") {
        auto panel = std::make_unique<Panel>(manager, 10, 10, 100, 60);
        auto label = std::make_unique<Label>(manager, 5, 5, "keep", 14);
        Panel* panelPtr = panel.get();
        Label* labelPtr = label.get();
        panel->addChild(std::move(label));
        manager.addElement(std::move(panel));

        REQUIRE(manager.getPendingDeletionCount() == 0);
        manager.cleanup();
        REQUIRE(manager.getPendingDeletionCount() == 0);
        REQUIRE(manager.isElementAlive(panelPtr));
        REQUIRE(manager.isElementAlive(labelPtr));
    }

    SECTION("markForDeletion is idempotent") {
        auto panel = std::make_unique<Panel>(manager, 10, 10, 100, 60);
        Panel* ptr = panel.get();
        manager.addElement(std::move(panel));

        ptr->markForDeletion();
        ptr->markForDeletion();
        REQUIRE(manager.getPendingDeletionCount() == 1);

        manager.cleanup();
        REQUIRE(manager.getPendingDeletionCount() == 0);
        REQUIRE_FALSE(manager.isElementAlive(ptr));
    }

    SECTION("parent and children marked together are removed") {
        auto panel = std::make_unique<Panel>(manager, 10, 10, 100, 60);
        auto label = std::make_unique<Label>(manager, 5, 5, "gone", 14);
        Panel* panelPtr = panel.get();
        Label* labelPtr = label.get();
        panel->addChild(std::move(label));
        manager.addElement(std::move(panel));

        labelPtr->markForDeletion();
        panelPtr->markForDeletion();
        REQUIRE(manager.getPendingDeletionCount() == 2);

        manager.cleanup();
        REQUIRE(manager.getPendingDeletionCount() == 0);
        REQUIRE_FALSE(manager.isElementAlive(panelPtr));
        REQUIRE_FALSE(manager.isElementAlive(labelPtr));
    }

    SECTION("marked child is removed, parent survives") {
        auto panel = std::make_unique<Panel>(manager, 10, 10, 100, 60);
        auto keep = std::make_unique<Label>(manager, 5, 5, "keep", 14);
        auto gone = std::make_unique<Label>(manager, 5, 25, "gone", 14);
        Panel* panelPtr = panel.get();
        Label* keepPtr = keep.get();
        Label* gonePtr = gone.get();
        panel->addChild(std::move(keep));
        panel->addChild(std::move(gone));
        manager.addElement(std::move(panel));

        gonePtr->markForDeletion();
        manager.cleanup();
        REQUIRE(manager.getPendingDeletionCount() == 0);
        REQUIRE(manager.isElementAlive(panelPtr));
        REQUIRE(manager.isElementAlive(keepPtr));
        REQUIRE_FALSE(manager.isElementAlive(gonePtr));
    }

    SECTION("detached marked element clears its mark and the counter") {
        auto panel = std::make_unique<Panel>(manager, 10, 10, 100, 60);
        Panel* ptr = panel.get();
        manager.addElement(std::move(panel));

        ptr->markForDeletion();
        REQUIRE(manager.getPendingDeletionCount() == 1);

        auto detached = manager.detachElement(ptr);
        REQUIRE(detached);
        REQUIRE_FALSE(detached->isMarkedForDeletion());
        REQUIRE(manager.getPendingDeletionCount() == 0);

        // Re-add and cleanup: the element must survive (mark was cleared).
        manager.addElement(std::move(detached));
        manager.cleanup();
        REQUIRE(manager.getPendingDeletionCount() == 0);
        REQUIRE(manager.isElementAlive(ptr));
    }
}

TEST_CASE("GUIManager capture guard and lost callback contract", "[gui_manager][capture]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    class CaptureProbe : public GUIElement {
    public:
        int gained = 0;
        int lost = 0;
        CaptureProbe(GUIManager& m, int x, int y, int w, int h) : GUIElement(m, x, y, w, h) {}
        void onMouseCaptureGained() override { ++gained; }
        void onMouseCaptureLost() override { ++lost; }
        ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
        void draw(SDL_Renderer*) override {}
    };

    SECTION("hidden capture owner is released on the next mouse event") {
        auto probe = std::make_unique<CaptureProbe>(manager, 10, 10, 100, 30);
        CaptureProbe* ptr = probe.get();
        manager.addElement(std::move(probe));
        manager.captureMouse(ptr);
        REQUIRE(ptr->gained == 1);

        ptr->setVisible(false);
        manager.processEvent(helper.createMouseMotion(50, 20));
        REQUIRE(manager.getMouseCapture() == nullptr);
        REQUIRE(ptr->lost == 1);
    }

    SECTION("disabled capture owner is released on the next mouse event") {
        auto probe = std::make_unique<CaptureProbe>(manager, 10, 10, 100, 30);
        CaptureProbe* ptr = probe.get();
        manager.addElement(std::move(probe));
        manager.captureMouse(ptr);

        ptr->setEnabled(false);
        manager.processEvent(helper.createMouseMotion(50, 20));
        REQUIRE(manager.getMouseCapture() == nullptr);
        REQUIRE(ptr->lost == 1);
    }

    SECTION("auto-release on LMB up fires onMouseCaptureLost exactly once") {
        auto probe = std::make_unique<CaptureProbe>(manager, 10, 10, 100, 30);
        CaptureProbe* ptr = probe.get();
        manager.addElement(std::move(probe));
        manager.captureMouse(ptr);

        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 50, 20));
        REQUIRE(ptr->lost == 1);

        // A second up must not notify again (no dangling capture state).
        manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 50, 20));
        REQUIRE(ptr->lost == 1);
    }

    SECTION("element helper releases only its own capture") {
        auto a = std::make_unique<CaptureProbe>(manager, 10, 10, 100, 30);
        auto b = std::make_unique<CaptureProbe>(manager, 150, 10, 100, 30);
        CaptureProbe* aPtr = a.get();
        CaptureProbe* bPtr = b.get();
        manager.addElement(std::move(a));
        manager.addElement(std::move(b));

        aPtr->captureMouse();
        REQUIRE(aPtr->hasMouseCapture());
        bPtr->releaseMouse(); // not the owner: must not steal/release
        REQUIRE(aPtr->hasMouseCapture());
        REQUIRE(aPtr->lost == 0);

        aPtr->releaseMouse();
        REQUIRE_FALSE(aPtr->hasMouseCapture());
        REQUIRE(aPtr->lost == 1);
    }
}
