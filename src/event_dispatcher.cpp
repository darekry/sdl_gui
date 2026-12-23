#include "event_dispatcher.hpp"

#include "gui_manager.hpp"
#include "menu_bar.hpp"
#include "cursor.hpp"
#include "composite/modal_dialog.hpp"

#include <algorithm>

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
        case SDL_EVENT_MOUSE_WHEEL: return static_cast<int>(e.wheel.mouse_x);
        default: return 0;
    }
}

int eventY(const SDL_Event& e) {
    switch (e.type) {
        case SDL_EVENT_MOUSE_MOTION: return static_cast<int>(e.motion.y);
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: return static_cast<int>(e.button.y);
        case SDL_EVENT_MOUSE_WHEEL: return static_cast<int>(e.wheel.mouse_y);
        default: return 0;
    }
}

PointerEvent makePointerEvent(const SDL_Event& e, int x, int y) {
    PointerEvent pe;
    pe.windowX = x;
    pe.windowY = y;
    pe.modifiers = static_cast<uint32_t>(SDL_GetModState());
    switch (e.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            pe.button = pointerButtonFromSDL(e.button.button);
            pe.clickCount = static_cast<int>(e.button.clicks);
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            pe.wheelX = e.wheel.x;
            pe.wheelY = e.wheel.y;
            break;
        default:
            break;
    }
    return pe;
}

PointerEvent localizedEvent(const GUIElement* target, PointerEvent pe) {
    const SDL_Point local = target->toLocalCoords(pe.windowX, pe.windowY);
    pe.localX = local.x;
    pe.localY = local.y;
    return pe;
}

SDL_SystemCursor systemCursorFor(CursorShape shape) {
    switch (shape) {
        case CursorShape::Pointer: return SDL_SYSTEM_CURSOR_POINTER;
        case CursorShape::Text: return SDL_SYSTEM_CURSOR_TEXT;
        case CursorShape::Move: return SDL_SYSTEM_CURSOR_MOVE;
        case CursorShape::ResizeHorizontal: return SDL_SYSTEM_CURSOR_EW_RESIZE;
        case CursorShape::ResizeVertical: return SDL_SYSTEM_CURSOR_NS_RESIZE;
        case CursorShape::Crosshair: return SDL_SYSTEM_CURSOR_CROSSHAIR;
        case CursorShape::Wait: return SDL_SYSTEM_CURSOR_WAIT;
        case CursorShape::Default:
        default: return SDL_SYSTEM_CURSOR_DEFAULT;
    }
}

} // namespace

const PointerCallback* EventDispatcher::pointerCallbackForEvent(const GUIElement* element,
                                                                 Uint32 type) {
    if (!element) return nullptr;
    switch (type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            return element->pointerCallback(GUIElement::PointerCallbackKind::Down);
        case SDL_EVENT_MOUSE_BUTTON_UP:
            return element->pointerCallback(GUIElement::PointerCallbackKind::Up);
        case SDL_EVENT_MOUSE_MOTION:
            return element->pointerCallback(GUIElement::PointerCallbackKind::Move);
        case SDL_EVENT_MOUSE_WHEEL:
            return element->pointerCallback(GUIElement::PointerCallbackKind::Wheel);
        default:
            return nullptr;
    }
}

EventDispatcher::~EventDispatcher() {
    if (m_systemCursor) {
        SDL_SetCursor(SDL_GetDefaultCursor());
        SDL_DestroyCursor(m_systemCursor);
        m_systemCursor = nullptr;
    }
}

bool EventDispatcher::dispatch(const SDL_Event& event) {
    GUIManager& m = m_manager;
    GUIElement* modal = m.getActiveModal();

    // Mouse position service: fed before any routing (propagation, capture,
    // unconsumed paths), so the cursor and the keyboard context gesture share
    // one source of truth. Wheel events carry their own pointer position and
    // feed the same hover/cursor resolution as motion/buttons.
    if (isMouseEvent(event) || event.type == SDL_EVENT_MOUSE_WHEEL) {
        if (event.type == SDL_EVENT_MOUSE_WHEEL) {
            // Synthetic wheel events may omit pointer coordinates; keep the
            // last known mouse position in that case.
            if (event.wheel.mouse_x != 0.0f || event.wheel.mouse_y != 0.0f) {
                m.m_mouseX = eventX(event);
                m.m_mouseY = eventY(event);
            }
        } else {
            m.updateMousePosition(event);
        }
        const int x = eventX(event);
        const int y = eventY(event);
        GUIElement* hit = targetElementAt(x, y, modal);
        updateHoverCallbacks(x, y, modal, hit);
        updateCursorShapeForPosition(x, y, modal, hit);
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

        if (modal) {
            // An active modal blocks everything outside its subtree: drop a
            // background capture, swallow presses/motion/wheel outside, and
            // never touch background hover/press/focus state.
            if (GUIElement* capture = captureOwner()) {
                if (!m.isInSubtree(capture, modal)) {
                    release();
                }
            }
            const int x = eventX(event);
            const int y = eventY(event);
            if (!captureOwner() && !targetElementAt(x, y, modal)) {
                return true;
            }
        }

        if (GUIElement* capture = captureOwner()) {
            const PointerEvent base = makePointerEvent(event, eventX(event), eventY(event));
            bool consumed = false;

            // Pointer callbacks on the capture owner: a true return skips the
            // normal handleEvent() call for this event. Capture moves/ups are
            // routed only to the owner (no bubbling while captured).
            if (const PointerCallback* cb = pointerCallbackForEvent(capture, event.type)) {
                if (*cb && (*cb)(capture, localizedEvent(capture, base))) {
                    consumed = true;
                }
            }
            const bool pointerConsumed = consumed;

            // Legacy handler runs before the drag virtual (unless a pointer
            // callback consumed the event), preserving the existing contract:
            // onDragMove() runs even if the handler consumed the event.
            if (!pointerConsumed) {
                if (capture->handleEvent(event)) consumed = true;
            }

            // PointerCapture drag hook: onDragMove() keeps firing outside the
            // owner when moveOutside is set.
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
                if (captureOwner() == capture) release();
            }
            return consumed;
        }

        // No capture: deepest-first pointer callback bubbling child -> parent.
        // The first callback returning true consumes the event and skips the
        // legacy handleEvent() propagation entirely.
        if (dispatchPointerBubbling(event, eventX(event), eventY(event), modal)) {
            return true;
        }
    }
    // 2. Keyboard events -----------------------------------------------------
    else if (isKeyboardEvent(event)) {
        // Semantic context-menu gesture before menu accelerators: Shift+F10
        // must not open the menu bar. Chosen by hit-test under the cursor,
        // never by focus (Win32-style). With an active modal the gesture is
        // restricted to its subtree (and blocked/consumed outside).
        if (isContextMenuKey(event)) {
            int x = 0, y = 0;
            m.getMousePosition(x, y);
            if (modal) {
                dispatchContextMenuAt(x, y);
                return true;
            }
            if (dispatchContextMenuAt(x, y)) return true;
        }

        // Global menu accelerators run before focus routing (Win32 order):
        // Alt/F10 and menu shortcuts work regardless of the focused widget.
        // An active modal owns the keyboard: background menu bars are blocked.
        if (!modal && event.type != SDL_EVENT_TEXT_INPUT) {
            if (MenuBar* menuBar = m.getMenuBar()) {
                if (menuBar->handleGlobalKey(event)) return true;
            }
        }
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_TAB) {
            m.focusNextElement(!(event.key.mod & SDL_KMOD_SHIFT));
            return true;
        }
        if (modal) {
            GUIElement* focus = m.getKeyboardFocus();
            if (focus && m.isInSubtree(focus, modal)) {
                if (focus->handleEvent(event)) return true;
                // Children first: only unhandled keys escalate to the modal's
                // own Enter/Esc path (focused Button/TextInput consume first).
                if (event.type == SDL_EVENT_KEY_DOWN) {
                    if (auto* dialog = dynamic_cast<ModalDialog*>(modal)) {
                        if (dialog->handleModalKey(event)) return true;
                    }
                }
                return false;
            }
            // Focus null or outside the top modal: route to the modal subtree
            // (propagates to children, then ModalDialog handles Enter/Esc).
            if (modal->handleEvent(event)) return true;
            return false;
        }
        if (GUIElement* focus = m.getKeyboardFocus()) {
            return focus->handleEvent(event);
        }
        return false;
    }
    // 2b. Wheel pointer callbacks (legacy wheel handling stays below) --------
    else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
        if (modal && !targetElementAt(eventX(event), eventY(event), modal)) {
            return true;
        }
        if (dispatchPointerBubbling(event, eventX(event), eventY(event), modal)) {
            return true;
        }
    }

    // 3. Standard propagation for unhandled events --------------------------
    bool handled = false;
    if (modal) {
        // Only the active modal's subtree receives unhandled events.
        handled = modal->handleEvent(event);
    } else {
        if (GUIElement* tooltip = m.getActiveTooltip();
            tooltip && tooltip->isVisible() && tooltip->handleEvent(event)) {
            return true;
        }

        for (auto it = m.m_elements.rbegin(); it != m.m_elements.rend(); ++it) {
            if ((*it)->handleEvent(event)) {
                return true;
            }
        }
    }
    if (handled) return true;

    // Focus policy: an LMB press on an inert area clears focus. A click whose
    // deep hit (or an ancestor) can take keyboard focus keeps the current
    // focus — pressing a Button/Checkbox no longer steals it.
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && m.getKeyboardFocus()) {
        const int x = eventX(event);
        const int y = eventY(event);
        GUIElement* hit = targetElementAt(x, y, modal);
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
    return m_manager.hitElementAt(x, y, nullptr);
}

GUIElement* EventDispatcher::targetElementAt(int x, int y, const GUIElement* modal) const {
    return m_manager.hitElementAt(x, y, modal);
}

void EventDispatcher::refreshHover() {
    GUIElement* modal = m_manager.getActiveModal();
    int x = 0;
    int y = 0;
    m_manager.getMousePosition(x, y);
    updateHoverCallbacks(x, y, modal, targetElementAt(x, y, modal));
}

void EventDispatcher::dropHoveredSubtree(GUIElement* root) {
    if (!root || m_hoveredElements.empty()) return;

    int x = 0;
    int y = 0;
    m_manager.getMousePosition(x, y);
    const uint32_t modifiers = static_cast<uint32_t>(SDL_GetModState());

    auto inSubtree = [root](const GUIElement* element) {
        for (const GUIElement* current = element; current; current = current->getParent()) {
            if (current == root) return true;
        }
        return false;
    };
    auto depthOf = [](const GUIElement* element) {
        int depth = 0;
        for (const GUIElement* current = element; current; current = current->getParent()) {
            ++depth;
        }
        return depth;
    };

    std::vector<ElementHandle> leaves;
    std::vector<ElementHandle> remaining;
    for (const ElementHandle& handle : m_hoveredElements) {
        GUIElement* element = m_manager.resolve(handle);
        if (element && inSubtree(element)) {
            leaves.push_back(handle);
        } else if (element) {
            remaining.push_back(handle);
        }
    }
    m_hoveredElements = std::move(remaining);
    std::stable_sort(leaves.begin(), leaves.end(), [&](const ElementHandle& a, const ElementHandle& b) {
        GUIElement* ea = m_manager.resolve(a);
        GUIElement* eb = m_manager.resolve(b);
        return depthOf(ea) > depthOf(eb);
    });

    for (const ElementHandle& handle : leaves) {
        GUIElement* element = m_manager.resolve(handle);
        if (!element) continue;
        const PointerCallback* cb = element->pointerCallback(GUIElement::PointerCallbackKind::HoverLeave);
        if (!cb || !*cb) continue;
        PointerEvent ev;
        ev.windowX = x;
        ev.windowY = y;
        const SDL_Point local = element->toLocalCoords(x, y);
        ev.localX = local.x;
        ev.localY = local.y;
        ev.modifiers = modifiers;
        (*cb)(element, ev);
    }
}

void EventDispatcher::clearHoveredElements() {
    m_hoveredElements.clear();
}

GUIElement* EventDispatcher::contextTargetAt(int x, int y) const {
    GUIElement* modal = m_manager.getActiveModal();
    GUIElement* hit = targetElementAt(x, y, modal);
    for (GUIElement* current = hit; current; current = current->getParent()) {
        if (current->isInteractive() && current->hasContextMenu()) {
            return current;
        }
        if (current == modal) break;
    }
    return nullptr;
}

bool EventDispatcher::dispatchContextMenuAt(int x, int y) {
    GUIElement* target = contextTargetAt(x, y);
    if (!target) return false;
    return target->requestContextMenu(x, y);
}

bool EventDispatcher::dispatchPointerBubbling(const SDL_Event& event, int x, int y,
                                               GUIElement* modal) {
    const PointerEvent base = makePointerEvent(event, x, y);
    GUIElement* hit = targetElementAt(x, y, modal);
    for (GUIElement* current = hit; current; current = current->getParent()) {
        if (current->isInteractive() && current->contains(x, y)) {
            const PointerCallback* cb = pointerCallbackForEvent(current, event.type);
            if (cb && *cb && (*cb)(current, localizedEvent(current, base))) {
                return true;
            }
        }
        if (current == modal) break;
    }
    return false;
}

void EventDispatcher::updateHoverCallbacks(int x, int y, GUIElement* modal, GUIElement* hit) {
    // Desired hover chain from the single hit test: deepest-first.
    std::vector<ElementHandle> desired;
    auto hasHoverCallback = [](const GUIElement* element) {
        return element->pointerCallback(GUIElement::PointerCallbackKind::HoverEnter) ||
               element->pointerCallback(GUIElement::PointerCallbackKind::HoverLeave);
    };
    for (GUIElement* current = hit; current; current = current->getParent()) {
        if (current->isInteractive() && current->contains(x, y) && hasHoverCallback(current)) {
            desired.push_back(m_manager.getHandle(current));
        }
        if (current == modal) break;
    }

    auto containsHandle = [](const std::vector<ElementHandle>& list, ElementHandle handle) {
        return std::find(list.begin(), list.end(), handle) != list.end();
    };

    const uint32_t modifiers = static_cast<uint32_t>(SDL_GetModState());
    auto fireHover = [&](GUIElement* element, GUIElement::PointerCallbackKind kind) {
        const PointerCallback* cb = element->pointerCallback(kind);
        if (!cb || !*cb) return;
        PointerEvent ev;
        ev.windowX = x;
        ev.windowY = y;
        const SDL_Point local = element->toLocalCoords(x, y);
        ev.localX = local.x;
        ev.localY = local.y;
        ev.modifiers = modifiers;
        (*cb)(element, ev);
    };

    std::vector<ElementHandle> previous = std::move(m_hoveredElements);
    m_hoveredElements.clear();

    // Leaves: previous order is deepest-first; never fire background leaves
    // while a modal owns input (modal activation already cleared them).
    for (const ElementHandle& handle : previous) {
        if (containsHandle(desired, handle)) continue;
        GUIElement* element = m_manager.resolve(handle);
        if (!element) continue;
        if (modal && !GUIManager::isInSubtree(element, modal)) continue;
        fireHover(element, GUIElement::PointerCallbackKind::HoverLeave);
    }

    // Enters: desired order is deepest-first; only fire for newly hovered.
    for (const ElementHandle& handle : desired) {
        GUIElement* element = m_manager.resolve(handle);
        if (!element) continue;
        const bool wasHovered = containsHandle(previous, handle);
        m_hoveredElements.push_back(handle);
        if (!wasHovered) {
            fireHover(element, GUIElement::PointerCallbackKind::HoverEnter);
        }
    }
}

void EventDispatcher::updateCursorShapeForPosition(int x, int y, GUIElement* modal,
                                                    GUIElement* hit) {
    const CursorShape shape = m_manager.cursorShapeForHit(hit, x, y, modal);
    m_manager.m_hoveredCursorShape = shape;

    Cursor* overlay = m_manager.getCursor();
    if (overlay && overlay->isVisible() && !overlay->isSystemCursor()) {
        // A custom overlay Cursor widget owns the physical cursor: do not
        // fight it. The resolved hovered shape is still queryable.
        if (m_systemCursor || m_appliedCursorShape != CursorShape::Default) {
            applySystemCursor(CursorShape::Default);
        }
        return;
    }
    applySystemCursor(shape);
}

void EventDispatcher::applySystemCursor(CursorShape shape) {
    if (m_appliedCursorShape == shape &&
        ((shape == CursorShape::Default) ? (m_systemCursor == nullptr) : (m_systemCursor != nullptr))) {
        return;
    }
    if (m_systemCursor) {
        SDL_SetCursor(SDL_GetDefaultCursor());
        SDL_DestroyCursor(m_systemCursor);
        m_systemCursor = nullptr;
    }
    m_appliedCursorShape = CursorShape::Default;
    if (shape == CursorShape::Default) {
        return;
    }
    SDL_Cursor* created = SDL_CreateSystemCursor(systemCursorFor(shape));
    if (!created) {
        return;
    }
    m_systemCursor = created;
    m_appliedCursorShape = shape;
    SDL_SetCursor(created);
}

void EventDispatcher::capture(GUIElement* owner, bool moveOutside, bool autoReleaseOnUp) {
    GUIElement* current = captureOwner();
    if (current == owner) {
        m_capture.moveOutside = moveOutside;
        m_capture.autoReleaseOnUp = autoReleaseOnUp;
        return;
    }
    if (current) {
        m_capture.owner = ElementHandle{};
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
        m_capture = PointerCapture{};
        current->onMouseCaptureLost();
    } else {
        m_capture = PointerCapture{};
    }
}

void EventDispatcher::releaseIfOwner(GUIElement* owner) {
    if (owner && captureOwner() == owner) {
        release();
    }
}

GUIElement* EventDispatcher::captureOwner() const {
    return m_manager.resolve(m_capture.owner);
}
