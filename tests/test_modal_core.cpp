#pragma clang diagnostic ignored "-Wcounter-extension"

#include "../lib/catch_amalgamated.hpp"

#include "test_helper.hpp"
#include "../src/button.hpp"
#include "../src/context_menu.hpp"
#include "../src/gui_manager.hpp"
#include "../src/panel.hpp"
#include "../src/string_grid.hpp"
#include "../src/text_input.hpp"
#include "../src/theme.hpp"
#include "../src/composite/dialog_box.hpp"
#include "../src/composite/form_dialog.hpp"
#include "../src/composite/message_box.hpp"
#include "../src/composite/modal_dialog.hpp"

#include "std.hpp"

namespace {

class ModalProbe : public ModalDialog {
public:
    ModalProbe(GUIManager& manager, int x, int y, int w, int h)
        : ModalDialog(manager, x, y, w, h) {}

    int cancelCalls = 0;
    int confirmCalls = 0;
    void onCancel() override { ++cancelCalls; }
    void onConfirm() override { ++confirmCalls; }
    ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
};

class NonModalOverlay : public Panel {
public:
    using Panel::Panel;
    bool isOverlay() const override { return true; }
    ComponentType getComponentTypeId() const override { return ComponentType::Unknown; }
};

Button* addButton(ModalDialog& modal, GUIManager& manager, int x, int y, int w, int h,
                  std::string_view label, DialogButtonRole role = DialogButtonRole::None) {
    auto owned = std::make_unique<Button>(manager, x, y, w, h, label);
    Button* raw = owned.get();
    raw->setDialogButtonRole(role);
    modal.addChild(std::move(owned));
    return raw;
}

void collectButtons(GUIElement* root, std::vector<Button*>& out) {
    if (!root) return;
    for (const auto& child : root->getChildren()) {
        if (auto* button = dynamic_cast<Button*>(child.get())) {
            out.push_back(button);
        }
        collectButtons(child.get(), out);
    }
}

std::vector<Button*> buttonsOf(GUIElement* root) {
    std::vector<Button*> out;
    collectButtons(root, out);
    return out;
}

void clickAt(GUIManager& manager, TestHelper& helper, int x, int y) {
    manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, x, y));
    manager.processEvent(helper.createMouseButton(SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, x, y));
}

SDL_Event wheelAt(TestHelper& helper, int x, int y, Sint32 dy = 1) {
    SDL_Event e = helper.createMouseWheel(dy);
    e.wheel.mouse_x = static_cast<float>(x);
    e.wheel.mouse_y = static_cast<float>(y);
    return e;
}

} // namespace

TEST_CASE("Modal core - isOverlay/isModal separation and active modal query",
          "[modal_core][modal]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("open modal is overlay + modal; hidden/closed is inactive") {
        auto owned = std::make_unique<ModalProbe>(manager, 200, 150, 300, 180);
        ModalProbe* modal = owned.get();
        REQUIRE(modal->isOverlay());
        REQUIRE(modal->isModal());
        manager.addElement(std::move(owned));

        REQUIRE(manager.getActiveOverlay() == modal);
        REQUIRE(manager.getActiveModal() == modal);

        modal->setVisible(false);
        REQUIRE_FALSE(modal->isModal());
        REQUIRE(manager.getActiveModal() == nullptr);
        modal->setVisible(true);
        REQUIRE(modal->isModal());
        REQUIRE(manager.getActiveModal() == modal);

        modal->close();
        REQUIRE_FALSE(modal->isModal());
        REQUIRE(modal->isOverlay());
        REQUIRE(manager.getActiveModal() == nullptr);
        manager.cleanup();
    }

    SECTION("non-modal overlays stay overlays but do not block background or focus") {
        auto overlayOwned = std::make_unique<NonModalOverlay>(manager, 400, 300, 120, 80);
        NonModalOverlay* overlay = overlayOwned.get();
        manager.addElement(std::move(overlayOwned));
        REQUIRE(overlay->isOverlay());
        REQUIRE_FALSE(overlay->isModal());
        REQUIRE(manager.getActiveOverlay() == overlay);
        REQUIRE(manager.getActiveModal() == nullptr);

        int clicks = 0;
        int downs = 0;
        auto bgOwned = std::make_unique<Button>(manager, 10, 10, 120, 40, "BG");
        Button* bg = bgOwned.get();
        bg->setOnClickCallback([&](GUIElement*) { ++clicks; });
        bg->setOnPointerDown([&](GUIElement*, const PointerEvent&) { ++downs; return false; });
        manager.addElement(std::move(bgOwned));

        clickAt(manager, helper, 50, 30);
        REQUIRE(clicks == 1);
        REQUIRE(downs == 1);

        // Tab focus stays on background focusables (overlay is not a trap).
        REQUIRE(manager.requestFocus(bg));
        manager.focusNextElement(true);
        REQUIRE(manager.getKeyboardFocus() == bg);
    }

    SECTION("context menu and StringGrid editor are overlays, not modal") {
        auto ctxOwned = std::make_unique<ContextMenu>(manager);
        ContextMenu* ctx = ctxOwned.get();
        manager.addElement(std::move(ctxOwned));
        ctx->addItem("Item");
        ctx->showAt(400, 300);
        REQUIRE(ctx->isOverlay());
        REQUIRE(ctx->isModal() == false);
        REQUIRE(manager.getActiveModal() == nullptr);
        manager.closeContextMenu();

        auto gridOwned = std::make_unique<StringGrid>(manager, 10, 10, 220, 120, 3, 3);
        StringGrid* grid = gridOwned.get();
        manager.addElement(std::move(gridOwned));
        grid->startEditing(0, 0);
        REQUIRE(grid->isOverlay());
        REQUIRE_FALSE(grid->isModal());
        REQUIRE(manager.getActiveModal() == nullptr);
        grid->stopEditing();
    }
}

TEST_CASE("Modal core - active modal blocks background pointer/wheel/hover/cursor",
          "[modal_core][blocking]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    int bgDown = 0, bgUp = 0, bgMove = 0, bgWheel = 0;
    int bgEnter = 0, bgLeave = 0, bgClick = 0;
    auto bgOwned = std::make_unique<Button>(manager, 10, 10, 150, 80, "BG");
    Button* bg = bgOwned.get();
    bg->setCursorShape(CursorShape::Pointer);
    bg->setOnClickCallback([&](GUIElement*) { ++bgClick; });
    bg->setOnPointerDown([&](GUIElement*, const PointerEvent&) { ++bgDown; return false; });
    bg->setOnPointerUp([&](GUIElement*, const PointerEvent&) { ++bgUp; return false; });
    bg->setOnPointerMove([&](GUIElement*, const PointerEvent&) { ++bgMove; return false; });
    bg->setOnWheel([&](GUIElement*, const PointerEvent&) { ++bgWheel; return false; });
    bg->setOnHoverEnter([&](GUIElement*, const PointerEvent&) { ++bgEnter; return false; });
    bg->setOnHoverLeave([&](GUIElement*, const PointerEvent&) { ++bgLeave; return false; });
    manager.addElement(std::move(bgOwned));

    manager.processEvent(helper.createMouseMotion(50, 50));
    REQUIRE(bgEnter == 1);
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Pointer);
    REQUIRE(manager.getCursorShapeAt(50, 50) == CursorShape::Pointer);

    int modalDown = 0, modalUp = 0, modalMove = 0, modalWheel = 0, modalEnter = 0;
    int modalButtonClicks = 0;

    auto modalOwned = std::make_unique<ModalProbe>(manager, 300, 200, 320, 180);
    ModalProbe* modal = modalOwned.get();
    auto probeOwned = std::make_unique<Panel>(manager, 20, 20, 150, 80);
    Panel* probe = probeOwned.get();
    probe->setCursorShape(CursorShape::Text);
    probe->setOnPointerDown([&](GUIElement*, const PointerEvent&) { ++modalDown; return false; });
    probe->setOnPointerUp([&](GUIElement*, const PointerEvent&) { ++modalUp; return false; });
    probe->setOnPointerMove([&](GUIElement*, const PointerEvent&) { ++modalMove; return false; });
    probe->setOnWheel([&](GUIElement*, const PointerEvent&) { ++modalWheel; return false; });
    probe->setOnHoverEnter([&](GUIElement*, const PointerEvent&) { ++modalEnter; return false; });
    modal->addChild(std::move(probeOwned));
    Button* modalButton = addButton(*modal, manager, 20, 110, 100, 30, "OK",
                                    DialogButtonRole::Default);
    modalButton->setOnClickCallback([&](GUIElement*) { ++modalButtonClicks; });
    manager.addElement(std::move(modalOwned));

    REQUIRE(manager.getActiveModal() == modal);
    REQUIRE(manager.isFocusInside(modal));
    GUIElement* focusedBefore = manager.getKeyboardFocus();
    const ElementState bgStateBefore = bg->getState();
    const int bgDownBefore = bgDown;
    const int bgUpBefore = bgUp;
    const int bgMoveBefore = bgMove;
    const int bgWheelBefore = bgWheel;
    const int bgEnterBefore = bgEnter;
    const int bgLeaveBefore = bgLeave;

    // Outside motion/buttons/wheel are consumed and never touch the background.
    REQUIRE(manager.processEvent(helper.createMouseMotion(50, 50)));
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Default);
    REQUIRE(manager.getCursorShapeAt(50, 50) == CursorShape::Default);
    REQUIRE(manager.processEvent(helper.createMouseButton(
        SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 50, 50)));
    REQUIRE(manager.processEvent(helper.createMouseButton(
        SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 50, 50)));
    REQUIRE(manager.processEvent(wheelAt(helper, 50, 50)));

    REQUIRE(bgDown == bgDownBefore);
    REQUIRE(bgUp == bgUpBefore);
    REQUIRE(bgMove == bgMoveBefore);
    REQUIRE(bgWheel == bgWheelBefore);
    REQUIRE(bgEnter == bgEnterBefore);
    REQUIRE(bgLeave == bgLeaveBefore);
    REQUIRE(bgClick == 0);
    REQUIRE(bg->getState() == bgStateBefore);
    REQUIRE(manager.getKeyboardFocus() == focusedBefore);
    REQUIRE(manager.getActiveModal() == modal);

    // Inside the modal subtree pointer callbacks, hover and cursor work.
    // Probe absolute rect: (320,220)..(470,300).
    manager.processEvent(helper.createMouseMotion(350, 240));
    REQUIRE(modalEnter == 1);
    REQUIRE(manager.getHoveredCursorShape() == CursorShape::Text);
    REQUIRE(manager.getCursorShapeAt(350, 240) == CursorShape::Text);
    manager.processEvent(helper.createMouseButton(
        SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_BUTTON_LEFT, 350, 240));
    manager.processEvent(helper.createMouseButton(
        SDL_EVENT_MOUSE_BUTTON_UP, SDL_BUTTON_LEFT, 350, 240));
    manager.processEvent(wheelAt(helper, 350, 240));
    REQUIRE(modalDown == 1);
    REQUIRE(modalUp == 1);
    REQUIRE(modalWheel == 1);

    // Inside click on the dialog button works normally.
    clickAt(manager, helper, 370, 325);
    REQUIRE(modalButtonClicks == 1);
    REQUIRE(bgClick == 0);
    REQUIRE(bgDown == bgDownBefore);
}

TEST_CASE("Modal core - focus save/restore, nesting, hidden, cleanup and destruction",
          "[modal_core][focus]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("close restores previously focused TextInput and is idempotent") {
        auto inputOwned = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* input = inputOwned.get();
        manager.addElement(std::move(inputOwned));
        REQUIRE(manager.requestFocus(input));
        REQUIRE(manager.getKeyboardFocus() == input);

        auto modalOwned = std::make_unique<ModalProbe>(manager, 250, 150, 300, 180);
        ModalProbe* modal = modalOwned.get();
        Button* first = addButton(*modal, manager, 10, 10, 80, 28, "One",
                                  DialogButtonRole::Default);
        addButton(*modal, manager, 100, 10, 80, 28, "Two");
        manager.addElement(std::move(modalOwned));

        REQUIRE(manager.getActiveModal() == modal);
        REQUIRE(manager.getKeyboardFocus() == first);
        REQUIRE(manager.isFocusInside(modal));

        modal->close();
        REQUIRE(manager.getKeyboardFocus() == input);
        REQUIRE(manager.getActiveModal() == nullptr);
        modal->close();
        REQUIRE(manager.getKeyboardFocus() == input);
    }

    SECTION("closeWithResult restores previously focused Button") {
        auto buttonOwned = std::make_unique<Button>(manager, 10, 10, 100, 36, "BG");
        Button* button = buttonOwned.get();
        manager.addElement(std::move(buttonOwned));
        REQUIRE(manager.requestFocus(button));

        auto modalOwned = std::make_unique<ModalProbe>(manager, 250, 150, 300, 180);
        ModalProbe* modal = modalOwned.get();
        addButton(*modal, manager, 10, 10, 80, 28, "OK");
        manager.addElement(std::move(modalOwned));
        REQUIRE(manager.isFocusInside(modal));

        modal->closeWithResult(7);
        REQUIRE(modal->getResult() == 7);
        REQUIRE(manager.getKeyboardFocus() == button);
        REQUIRE_FALSE(modal->isOpen());
    }

    SECTION("nested modals restore inside previous modal; double close does not pop twice") {
        auto inputOwned = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* input = inputOwned.get();
        manager.addElement(std::move(inputOwned));
        REQUIRE(manager.requestFocus(input));

        auto m1Owned = std::make_unique<ModalProbe>(manager, 150, 100, 320, 200);
        ModalProbe* m1 = m1Owned.get();
        Button* b1 = addButton(*m1, manager, 10, 10, 80, 28, "M1");
        manager.addElement(std::move(m1Owned));
        REQUIRE(manager.getActiveModal() == m1);
        REQUIRE(manager.getKeyboardFocus() == b1);

        auto m2Owned = std::make_unique<ModalProbe>(manager, 200, 150, 320, 200);
        ModalProbe* m2 = m2Owned.get();
        Button* b2 = addButton(*m2, manager, 10, 10, 80, 28, "M2");
        manager.addElement(std::move(m2Owned));
        REQUIRE(manager.getActiveModal() == m2);
        REQUIRE(manager.getKeyboardFocus() == b2);

        m2->close();
        REQUIRE(manager.getActiveModal() == m1);
        REQUIRE(manager.getKeyboardFocus() == b1);
        REQUIRE(manager.isFocusInside(m1));

        m2->close();
        REQUIRE(manager.getKeyboardFocus() == b1);

        m1->close();
        REQUIRE(manager.getKeyboardFocus() == input);
        REQUIRE(manager.getActiveModal() == nullptr);

        m1->close();
        REQUIRE(manager.getKeyboardFocus() == input);
    }

    SECTION("hidden modal stops blocking and restores focus; show re-activates") {
        auto inputOwned = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* input = inputOwned.get();
        manager.addElement(std::move(inputOwned));
        REQUIRE(manager.requestFocus(input));

        auto modalOwned = std::make_unique<ModalProbe>(manager, 300, 200, 300, 180);
        ModalProbe* modal = modalOwned.get();
        Button* button = addButton(*modal, manager, 10, 10, 80, 28, "OK");
        manager.addElement(std::move(modalOwned));
        REQUIRE(manager.isFocusInside(modal));

        modal->setVisible(false);
        REQUIRE_FALSE(modal->isModal());
        REQUIRE(manager.getActiveModal() == nullptr);
        REQUIRE(manager.getKeyboardFocus() == input);

        // Background input works again while hidden.
        manager.processEvent(helper.createTextInputEvent("a"));
        REQUIRE(input->getText() == "a");

        modal->setVisible(true);
        REQUIRE(modal->isModal());
        REQUIRE(manager.getActiveModal() == modal);
        REQUIRE(manager.getKeyboardFocus() == button);
        REQUIRE(manager.isFocusInside(modal));

        manager.processEvent(helper.createTextInputEvent("b"));
        REQUIRE(input->getText() == "a");

        modal->close();
        REQUIRE(manager.getKeyboardFocus() == input);
    }

    SECTION("markForDeletion + cleanup cleans the scope safely") {
        auto inputOwned = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* input = inputOwned.get();
        manager.addElement(std::move(inputOwned));
        REQUIRE(manager.requestFocus(input));

        auto modalOwned = std::make_unique<ModalProbe>(manager, 300, 200, 300, 180);
        ModalProbe* modal = modalOwned.get();
        addButton(*modal, manager, 10, 10, 80, 28, "OK");
        manager.addElement(std::move(modalOwned));
        REQUIRE(manager.isFocusInside(modal));

        modal->markForDeletion();
        REQUIRE_FALSE(modal->isModal());
        REQUIRE(manager.getActiveModal() == nullptr);

        manager.cleanup();
        REQUIRE(manager.getKeyboardFocus() == input);
        REQUIRE_FALSE(manager.isElementAlive(modal));
    }

    SECTION("detach + destruction removes the scope without dangling pointers") {
        auto buttonOwned = std::make_unique<Button>(manager, 10, 10, 100, 36, "BG");
        Button* button = buttonOwned.get();
        manager.addElement(std::move(buttonOwned));
        REQUIRE(manager.requestFocus(button));

        auto modalOwned = std::make_unique<ModalProbe>(manager, 300, 200, 300, 180);
        ModalProbe* modal = modalOwned.get();
        addButton(*modal, manager, 10, 10, 80, 28, "OK");
        manager.addElement(std::move(modalOwned));
        REQUIRE(manager.isFocusInside(modal));

        auto detached = manager.detachElement(modal);
        REQUIRE(detached != nullptr);
        REQUIRE(manager.getKeyboardFocus() == button);
        REQUIRE(manager.getActiveModal() == nullptr);

        detached.reset();
        REQUIRE(manager.getKeyboardFocus() == button);
        REQUIRE_FALSE(manager.isElementAlive(modal));
    }
}

TEST_CASE("Modal core - keyboard routing, Tab trap, Enter/Esc role paths",
          "[modal_core][keyboard]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("background focused widget never receives keys while modal active") {
        auto inputOwned = std::make_unique<TextInput>(manager, 10, 10, 200, 30);
        TextInput* input = inputOwned.get();
        manager.addElement(std::move(inputOwned));
        REQUIRE(manager.requestFocus(input));

        int defaultClicks = 0;
        auto modalOwned = std::make_unique<ModalProbe>(manager, 250, 150, 300, 180);
        ModalProbe* modal = modalOwned.get();
        Button* def = addButton(*modal, manager, 10, 10, 80, 28, "OK",
                                DialogButtonRole::Default);
        def->setOnClickCallback([&](GUIElement*) { ++defaultClicks; });
        manager.addElement(std::move(modalOwned));
        REQUIRE(manager.isFocusInside(modal));

        // Force background focus: keys still route to the top modal.
        manager.setKeyboardFocus(input);
        manager.processEvent(helper.createTextInputEvent("z"));
        REQUIRE(input->getText().empty());

        bool handled = manager.processEvent(
            helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
        REQUIRE(handled);
        REQUIRE(defaultClicks == 1);
        REQUIRE(modal->confirmCalls == 0);

        handled = manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_ESCAPE));
        REQUIRE(handled);
        REQUIRE(modal->cancelCalls == 1);
    }

    SECTION("Tab/Shift+Tab cycle only inside top modal subtree") {
        auto bgOwned = std::make_unique<Button>(manager, 10, 10, 100, 40, "BG");
        Button* bg = bgOwned.get();
        manager.addElement(std::move(bgOwned));
        REQUIRE(manager.requestFocus(bg));

        auto modalOwned = std::make_unique<ModalProbe>(manager, 250, 150, 300, 180);
        ModalProbe* modal = modalOwned.get();
        Button* b1 = addButton(*modal, manager, 10, 10, 80, 28, "One");
        Button* b2 = addButton(*modal, manager, 100, 10, 80, 28, "Two");
        manager.addElement(std::move(modalOwned));
        REQUIRE(manager.getKeyboardFocus() == b1);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_TAB));
        REQUIRE(manager.getKeyboardFocus() == b2);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_TAB));
        REQUIRE(manager.getKeyboardFocus() == b1);
        REQUIRE(manager.getKeyboardFocus() != bg);

        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_TAB, SDL_KMOD_SHIFT));
        REQUIRE(manager.getKeyboardFocus() == b2);
        REQUIRE(manager.getKeyboardFocus() != bg);

        // Focus outside is pulled back into the modal on Tab.
        manager.setKeyboardFocus(bg);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_TAB));
        REQUIRE(manager.getKeyboardFocus() == b1);
        manager.setKeyboardFocus(bg);
        manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_TAB, SDL_KMOD_SHIFT));
        REQUIRE(manager.getKeyboardFocus() == b2);
    }

    SECTION("focused Button Enter fires once; TextInput consuming Enter blocks default") {
        {
            TestHelper local;
            GUIManager& m = local.getManager();
            int clicks = 0;
            auto owned = std::make_unique<ModalProbe>(m, 250, 150, 300, 180);
            ModalProbe* modal = owned.get();
            Button* def = addButton(*modal, m, 10, 10, 80, 28, "OK",
                                    DialogButtonRole::Default);
            def->setOnClickCallback([&](GUIElement*) { ++clicks; });
            m.addElement(std::move(owned));
            REQUIRE(m.getKeyboardFocus() == def);

            m.processEvent(local.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
            m.processEvent(local.createKeyEvent(SDL_EVENT_KEY_UP, SDLK_RETURN));
            REQUIRE(clicks == 1);
            REQUIRE(modal->confirmCalls == 0);
        }
        {
            TestHelper local;
            GUIManager& m = local.getManager();
            int enterCalls = 0;
            int defaultClicks = 0;
            auto owned = std::make_unique<ModalProbe>(m, 250, 150, 300, 180);
            ModalProbe* modal = owned.get();
            auto inputOwned = std::make_unique<TextInput>(m, 10, 10, 160, 28);
            TextInput* input = inputOwned.get();
            input->setOnEnterPressed([&](TextInput*) { ++enterCalls; });
            modal->addChild(std::move(inputOwned));
            Button* def = addButton(*modal, m, 10, 50, 80, 28, "OK",
                                    DialogButtonRole::Default);
            def->setOnClickCallback([&](GUIElement*) { ++defaultClicks; });
            m.addElement(std::move(owned));
            REQUIRE(m.getKeyboardFocus() == input);

            m.processEvent(local.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
            REQUIRE(enterCalls == 1);
            REQUIRE(defaultClicks == 0);

            m.setKeyboardFocus(modal);
            m.processEvent(local.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
            REQUIRE(defaultClicks == 1);
            REQUIRE(modal->confirmCalls == 0);
        }
    }

    SECTION("Esc activates Cancel-role button, otherwise onCancel") {
        {
            TestHelper local;
            GUIManager& m = local.getManager();
            int cancelClicks = 0;
            int defaultClicks = 0;
            auto owned = std::make_unique<ModalProbe>(m, 250, 150, 300, 180);
            ModalProbe* modal = owned.get();
            Button* cancel = addButton(*modal, m, 10, 10, 80, 28, "Cancel",
                                       DialogButtonRole::Cancel);
            cancel->setOnClickCallback([&](GUIElement*) { ++cancelClicks; });
            Button* def = addButton(*modal, m, 100, 10, 80, 28, "OK",
                                    DialogButtonRole::Default);
            def->setOnClickCallback([&](GUIElement*) { ++defaultClicks; });
            m.addElement(std::move(owned));
            m.setKeyboardFocus(modal);

            m.processEvent(local.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_ESCAPE));
            REQUIRE(cancelClicks == 1);
            REQUIRE(modal->cancelCalls == 0);
            m.processEvent(local.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
            REQUIRE(defaultClicks == 1);
            REQUIRE(modal->confirmCalls == 0);
        }
        {
            TestHelper local;
            GUIManager& m = local.getManager();
            auto owned = std::make_unique<ModalProbe>(m, 250, 150, 300, 180);
            ModalProbe* modal = owned.get();
            m.addElement(std::move(owned));
            m.setKeyboardFocus(modal);

            m.processEvent(local.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_ESCAPE));
            REQUIRE(modal->cancelCalls == 1);
            m.processEvent(local.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
            REQUIRE(modal->confirmCalls == 1);
        }
    }
}

TEST_CASE("Modal core - FormDialog Default/Cancel roles and command activation",
          "[modal_core][form]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto formOwned = std::make_unique<FormDialog>(manager, 50, 50, 320, 220, "Form");
    FormDialog* form = formOwned.get();
    form->setDefaultButton(1);
    form->setCancelButton(2);
    Button* ok = form->addButton(1, "OK", 10, 170, 80, 28);
    Button* cancel = form->addButton(2, "Cancel", 100, 170, 80, 28);
    Button* extra = form->addButton(3, "Extra", 190, 170, 80, 28);
    REQUIRE(ok != nullptr);
    REQUIRE(cancel != nullptr);
    REQUIRE(extra != nullptr);
    REQUIRE(ok->getDialogButtonRole() == DialogButtonRole::Default);
    REQUIRE(cancel->getDialogButtonRole() == DialogButtonRole::Cancel);
    REQUIRE(extra->getDialogButtonRole() == DialogButtonRole::None);
    REQUIRE(form->getDefaultButtonId() == 1);
    REQUIRE(form->getCancelButtonId() == 2);

    std::vector<int> commands;
    form->setOnCommand([&](int id) { commands.push_back(id); });
    manager.addElement(std::move(formOwned));
    REQUIRE(manager.getActiveModal() == form);

    manager.setKeyboardFocus(form);
    manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
    REQUIRE(commands == std::vector<int>{1});
    manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_ESCAPE));
    REQUIRE(commands == std::vector<int>{1, 2});

    // Changing roles clears the previous role on the old button.
    form->setDefaultButton(3);
    form->setCancelButton(1);
    REQUIRE(form->getDefaultButtonId() == 3);
    REQUIRE(form->getCancelButtonId() == 1);
    REQUIRE(ok->getDialogButtonRole() == DialogButtonRole::Cancel);
    REQUIRE(cancel->getDialogButtonRole() == DialogButtonRole::None);
    REQUIRE(extra->getDialogButtonRole() == DialogButtonRole::Default);

    manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
    REQUIRE(commands == std::vector<int>{1, 2, 3});
    manager.processEvent(helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_ESCAPE));
    REQUIRE(commands == std::vector<int>{1, 2, 3, 1});
}

TEST_CASE("Modal core - DialogBox and MessageBox role wiring", "[modal_core][dialog]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    SECTION("Confirm: yes=Default, no=Cancel") {
        auto owned = DialogBox::createConfirm(manager, "Sure?", "Yes", "No");
        DialogBox* dialog = owned.get();
        auto buttons = buttonsOf(dialog);
        REQUIRE(buttons.size() == 2);
        REQUIRE(buttons[0]->getDialogButtonRole() == DialogButtonRole::Default);
        REQUIRE(buttons[1]->getDialogButtonRole() == DialogButtonRole::Cancel);
    }

    SECTION("Alert: single OK=Default") {
        auto owned = DialogBox::createAlert(manager, "Hi!", "OK");
        DialogBox* dialog = owned.get();
        auto buttons = buttonsOf(dialog);
        REQUIRE(buttons.size() == 1);
        REQUIRE(buttons[0]->getDialogButtonRole() == DialogButtonRole::Default);
    }

    SECTION("Custom/WithTitle: first Default, last Cancel") {
        auto custom = DialogBox::createCustom(manager, "Pick", {"A", "B", "C"});
        auto customButtons = buttonsOf(custom.get());
        REQUIRE(customButtons.size() == 3);
        REQUIRE(customButtons[0]->getDialogButtonRole() == DialogButtonRole::Default);
        REQUIRE(customButtons[1]->getDialogButtonRole() == DialogButtonRole::None);
        REQUIRE(customButtons[2]->getDialogButtonRole() == DialogButtonRole::Cancel);

        auto titled = DialogBox::createWithTitle(manager, "Title", "Body", {"OK", "Cancel"});
        auto titledButtons = buttonsOf(titled.get());
        REQUIRE(titledButtons.size() == 2);
        REQUIRE(titledButtons[0]->getDialogButtonRole() == DialogButtonRole::Default);
        REQUIRE(titledButtons[1]->getDialogButtonRole() == DialogButtonRole::Cancel);
    }

    SECTION("Confirm Enter activates Default yes button once") {
        bool confirmed = false;
        int calls = 0;
        auto owned = DialogBox::createConfirm(manager, "Sure?", "Yes", "No",
            [&](bool value) { confirmed = value; ++calls; });
        DialogBox* dialog = owned.get();
        manager.addElement(std::move(owned));
        manager.setKeyboardFocus(dialog);

        bool handled = manager.processEvent(
            helper.createKeyEvent(SDL_EVENT_KEY_DOWN, SDLK_RETURN));
        REQUIRE(handled);
        REQUIRE(calls == 1);
        REQUIRE(confirmed);
        REQUIRE(dialog->getLastClickedButton() == 0);
        REQUIRE_FALSE(dialog->isOpen());
    }

    SECTION("MessageBox inherits DialogBox roles") {
        GUIElement* info = MessageBox::showInfo(manager, "Hello");
        REQUIRE(info != nullptr);
        auto infoButtons = buttonsOf(info);
        REQUIRE(infoButtons.size() == 1);
        REQUIRE(infoButtons[0]->getDialogButtonRole() == DialogButtonRole::Default);
        static_cast<DialogBox*>(info)->close();
        manager.cleanup();

        GUIElement* question = MessageBox::showQuestion(manager, "Really?",
            []() {}, []() {});
        REQUIRE(question != nullptr);
        auto questionButtons = buttonsOf(question);
        REQUIRE(questionButtons.size() == 2);
        REQUIRE(questionButtons[0]->getDialogButtonRole() == DialogButtonRole::Default);
        REQUIRE(questionButtons[1]->getDialogButtonRole() == DialogButtonRole::Cancel);
        static_cast<DialogBox*>(question)->close();
        manager.cleanup();
    }
}

TEST_CASE("Modal core - Button performClick eligibility", "[modal_core][button]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();

    auto owned = std::make_unique<Button>(manager, 10, 10, 100, 40, "B");
    Button* button = owned.get();
    int clicks = 0;
    button->setOnClickCallback([&](GUIElement*) { ++clicks; });
    manager.addElement(std::move(owned));

    REQUIRE(button->performClick());
    REQUIRE(clicks == 1);
    REQUIRE(button->click());
    REQUIRE(clicks == 2);

    button->setEnabled(false);
    REQUIRE_FALSE(button->performClick());
    REQUIRE(clicks == 2);

    button->setEnabled(true);
    button->setVisible(false);
    REQUIRE_FALSE(button->performClick());
    REQUIRE(clicks == 2);

    button->setVisible(true);
    button->setDialogButtonRole(DialogButtonRole::Default);
    REQUIRE(button->getDialogButtonRole() == DialogButtonRole::Default);
}

TEST_CASE("Modal core - optional scrim", "[modal_core][modal][pixel]") {
    TestHelper helper;
    GUIManager& manager = helper.getManager();
    manager.setTheme(Theme::createDefaultTheme());
    SDL_Renderer* renderer = helper.getRenderer();

    auto owned = DialogBox::createAlert(manager, "Hi!", "OK", nullptr, 400, 150);
    DialogBox* dialog = owned.get();
    REQUIRE_FALSE(dialog->isScrimEnabled());
    manager.addElement(std::move(owned));

    auto readPixel = [&](int x, int y) {
        SDL_Rect r{x, y, 1, 1};
        SDL_Surface* surf = SDL_RenderReadPixels(renderer, &r);
        REQUIRE(surf != nullptr);
        auto px = readbackPixel(surf);
        SDL_DestroySurface(surf);
        return px;
    };

    auto clearBackground = [&]() {
        SDL_SetRenderDrawColor(renderer, 10, 20, 30, 255);
        SDL_RenderClear(renderer);
    };

    manager.update();
    manager.cleanup();

    clearBackground();
    manager.render();
    auto withoutScrim = readPixel(5, 5);
    REQUIRE(withoutScrim[0] == 10);
    REQUIRE(withoutScrim[1] == 20);
    REQUIRE(withoutScrim[2] == 30);
    REQUIRE(withoutScrim[3] == 255);

    dialog->setScrimEnabled(true);
    dialog->setScrimColor(SDL_Color{255, 0, 0, 128});
    REQUIRE(dialog->isScrimEnabled());
    REQUIRE(dialog->getScrimColor().r == 255);
    REQUIRE(dialog->getScrimColor().a == 128);

    clearBackground();
    manager.render();
    auto scrimmed = readPixel(5, 5);
    REQUIRE(scrimmed[0] > 100);  // red blended over background
    REQUIRE(scrimmed[1] < 40);
    REQUIRE(scrimmed[2] < 40);
    REQUIRE(scrimmed[3] == 255);

    // Dialog face is drawn on top of the scrim (center of 400x150 at 200,225).
    auto face = readPixel(210, 235);
    REQUIRE(face[0] == 192);
    REQUIRE(face[1] == 192);
    REQUIRE(face[2] == 192);
}
