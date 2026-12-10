#include "event_dispatcher.hpp"

#include "gui_manager.hpp"
#include "menu_bar.hpp"

namespace {

bool isMouseEvent(const SDL_Event& e) {
    return e.type == SDL_EVENT_MOUSE_MOTION || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
           e.type == SDL_EVENT_MOUSE_BUTTON_UP;
}

bool isKeyboardEvent(const SDL_Event& e) {
    return e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP ||
           e.type == SDL_EVENT_TEXT_INPUT;
}

bool isContextMenuKey(const SDL_Event& e) {
    if (e.type != SDL_EVENT_KEY_DOWN || e.key.repeat) return false;
    if (e.key.key == SDLK_APPLICATION || e.key.scancode == SDL_SCANCODE_APPLICATION) return true;
    return e.key.key == SDLK_F10 && (e.key.mod & SDL_KMOD_SHIFT);
}

int eventX(const SDL_Event& e) {
    switch (e.type) {
        case SDL_EVENT_MOUSE_MOTION: return static_cast<int>(e.motion.x);
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: return static_cast<int>(e.button.x);
        default: return 0;
    }
}

int eventY(const SDL_Event& e) {
    switch (e.type) {
        case SDL_EVENT_MOUSE_MOTION: return static_cast<int>(e.motion.y);
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: return static_cast<int>(e.button.y);
        default: return 0;
    }
}

} // namespace

bool EventDispatcher::dispatch(const SDL_Event& event) {
    GUIManager& m = m_manager;

    // Mouse position service: fed before any routing (propagation, capture,
    // unconsumed paths), so the cursor and the keyboard context gesture share
    // one source of truth.
    if (isMouseEvent(event)) {
        m.updateMousePosition(event);
    }

    // 1. Mouse events --------------------------------------------------------
    if (isMouseEvent(event)) {
        // A hidden/disabled/deleted capture owner must not keep receiving the
        // drag. Release first (fires onMouseCaptureLost once) and fall through.
        if (GUIElement* owner = captureOwner()) {
            if (!owner->isVisible() || !owner->isEnabled() || owner->isMarkedForDeletion()) {
                release();
            }
        }

        if (GUIElement* capture = captureOwner()) {
            bool consumed = capture->handleEvent(event);

            // PointerCapture drag gesture: keep delivering moves outside the
            // owner when moveOutside is set. onDragMove runs even if the
            // owner's generic handler consumed the event (state/hover logic
            // and drag semantics are separate).
            if (event.type == SDL_EVENT_MOUSE_MOTION) {
                const int x = eventX(event);
                const int y = eventY(event);
                if (m_capture.moveOutside || capture->contains(x, y)) {
                    if (capture->onDragMove(x, y)) consumed = true;
                }
            }

            // autoReleaseOnUp: the owner's own release (if any) ran first and
            // notified; this second release only fires onMouseCaptureLost
            // when the owner never released (release is idempotent).
            if (event.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                event.button.button == SDL_BUTTON_LEFT && m_capture.autoReleaseOnUp) {
                release();
            }
            return consumed;
        }
    }
    // 2. Keyboard events -----------------------------------------------------
    else if (isKeyboardEvent(event)) {
        // Semantic context-menu gesture before menu accelerators: Shift+F10
        // must not open the menu bar. Chosen by hit-test under the cursor,
        // never by focus (Win32-style).
        if (isContextMenuKey(event)) {
            int x = 0, y = 0;
            m.getMousePosition(x, y);
            if (dispatchContextMenuAt(x, y)) return true;
        }

        // Global menu accelerators run before focus routing (Win32 order):
        // Alt/F10 and menu shortcuts work regardless of the focused widget.
        if (event.type != SDL_EVENT_TEXT_INPUT) {
            if (MenuBar* menuBar = m.getMenuBar()) {
                if (menuBar->handleGlobalKey(event)) return true;
            }
        }
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_TAB) {
            m.focusNextElement(!(event.key.mod & SDL_KMOD_SHIFT));
            return true;
        }
        if (GUIElement* focus = m.getKeyboardFocus()) {
            return focus->handleEvent(event);
        }
        return false;
    }

    // 3. Standard propagation for unhandled events --------------------------
    if (GUIElement* tooltip = m.getActiveTooltip();
        tooltip && tooltip->isVisible() && tooltip->handleEvent(event)) {
        return true;
    }

    for (auto it = m.m_elements.rbegin(); it != m.m_elements.rend(); ++it) {
        if ((*it)->handleEvent(event)) {
            return true;
        }
    }

    // Focus policy: an LMB press on an inert area clears focus. A click whose
    // deep hit (or an ancestor) can take keyboard focus keeps the current
    // focus — pressing a Button/Checkbox no longer steals it.
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && m.getKeyboardFocus()) {
        GUIElement* hit = m.findElementAt(eventX(event), eventY(event));
        bool click_on_focusable = false;
        for (GUIElement* cur = hit; cur; cur = cur->getParent()) {
            if (cur->canGetKeyboardFocus()) {
                click_on_focusable = true;
                break;
            }
        }
        if (!click_on_focusable) {
            m.setKeyboardFocus(nullptr);
        }
    }

    return false;
}

GUIElement* EventDispatcher::hitTest(int x, int y) const {
    return m_manager.findElementAt(x, y);
}

GUIElement* EventDispatcher::contextTargetAt(int x, int y) const {
    GUIElement* hit = hitTest(x, y);
    for (GUIElement* current = hit; current; current = current->getParent()) {
        if (current->isEnabled() && current->isEffectivelyVisible() &&
            current->hasContextMenu()) {
            return current;
        }
    }
    return nullptr;
}

bool EventDispatcher::dispatchContextMenuAt(int x, int y) {
    GUIElement* target = contextTargetAt(x, y);
    if (!target) return false;
    return target->requestContextMenu(x, y);
}

void EventDispatcher::capture(GUIElement* owner, bool moveOutside, bool autoReleaseOnUp) {
    GUIElement* current = captureOwner();
    if (current == owner) {
        m_capture.moveOutside = moveOutside;
        m_capture.autoReleaseOnUp = autoReleaseOnUp;
        return;
    }
    if (current) {
        current->onMouseCaptureLost();
    }
    m_capture.owner = owner ? m_manager.getHandle(owner) : ElementHandle{};
    m_capture.moveOutside = moveOutside;
    m_capture.autoReleaseOnUp = autoReleaseOnUp;
    if (GUIElement* next = captureOwner()) {
        next->onMouseCaptureGained();
    }
}

void EventDispatcher::release() {
    if (GUIElement* current = captureOwner()) {
        current->onMouseCaptureLost();
    }
    m_capture = PointerCapture{};
}

void EventDispatcher::releaseIfOwner(GUIElement* owner) {
    if (owner && captureOwner() == owner) {
        release();
    }
}

GUIElement* EventDispatcher::captureOwner() const {
    return m_manager.resolve(m_capture.owner);
}
