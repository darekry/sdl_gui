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

const GUIElement::PointerCallback* pointerCallbackForEvent(const GUIElement* element, Uint32 type) {
    switch (type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN: return &element->getOnPointerDown();
        case SDL_EVENT_MOUSE_BUTTON_UP: return &element->getOnPointerUp();
        case SDL_EVENT_MOUSE_MOTION: return &element->getOnPointerMove();
        case SDL_EVENT_MOUSE_WHEEL: return &element->getOnWheel();
        default: return nullptr;
    }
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

int elementDepth(const GUIElement* element) {
    int depth = 0;
    for (const GUIElement* cur = element; cur; cur = cur->getParent()) ++depth;
    return depth;
}

} // namespace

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
            m.m_mouseX = eventX(event);
            m.m_mouseY = eventY(event);
        } else {
            m.updateMousePosition(event);
        }
        const int x = eventX(event);
        const int y = eventY(event);
        updateHoverCallbacks(x, y, modal);
        updateCursorShapeForPosition(x, y);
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
            if (!captureOwner() && !modal->findElementAt(x, y)) {
                return true;
            }
        }

        if (GUIElement* capture = captureOwner()) {
            const PointerEvent base = makePointerEvent(event, eventX(event), eventY(event));
            bool consumed = false;

            // Pointer callbacks on the capture owner: a true return skips the
            // normal handleEvent() call for this event. Capture moves/ups are
            // routed only to the owner (no bubbling while captured).
            if (const GUIElement::PointerCallback* cb = pointerCallbackForEvent(capture, event.type)) {
                if (*cb && (*cb)(capture, localizedEvent(capture, base))) {
                    consumed = true;
                }
            }
            const bool pointerConsumed = consumed;

            if (event.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                event.button.button == SDL_BUTTON_LEFT && m_pointerDragOwner.valid()) {
                GUIElement* dragOwner = m_manager.resolve(m_pointerDragOwner);
                if (dragOwner == capture) {
                    if (finishPointerDrag(capture, localizedEvent(capture, base))) {
                        consumed = true;
                    }
                } else {
                    cancelPointerDrag();
                }
            }

            // Legacy handler runs before the drag hooks (unless a pointer
            // callback consumed the event), preserving the existing contract:
            // onDragMove() runs even if the handler consumed the event.
            if (!pointerConsumed) {
                if (capture->handleEvent(event)) consumed = true;
            }

            // PointerCapture drag gesture: move callbacks keep firing outside
            // the owner when moveOutside is set. Both the new callback and
            // the legacy onDragMove() virtual stay alive even when a generic
            // handler consumed the event (state/hover logic and drag
            // semantics are separate).
            if (event.type == SDL_EVENT_MOUSE_MOTION) {
                const int x = eventX(event);
                const int y = eventY(event);
                if (m_pointerDragOwner.valid()) {
                    GUIElement* dragOwner = m_manager.resolve(m_pointerDragOwner);
                    if (!dragOwner || dragOwner != capture) {
                        cancelPointerDrag();
                    } else if (m_capture.moveOutside || dragOwner->contains(x, y)) {
                        PointerEvent dragEvent = localizedEvent(dragOwner, base);
                        m_lastDragEvent = dragEvent;
                        const GUIElement::PointerCallback& cb = dragOwner->getOnDragMove();
                        if (cb && cb(dragOwner, dragEvent)) {
                            consumed = true;
                        }
                    }
                }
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

        if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
            event.button.button == SDL_BUTTON_LEFT) {
            if (GUIElement* dragTarget = findDragTarget(eventX(event), eventY(event), modal)) {
                const PointerEvent base = makePointerEvent(event, eventX(event), eventY(event));
                if (startPointerDrag(dragTarget, base, eventX(event), eventY(event))) {
                    return true;
                }
            }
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
        if (modal && !modal->findElementAt(eventX(event), eventY(event))) {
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
        GUIElement* hit = modal ? modal->findElementAt(x, y) : m.findElementAt(x, y);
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
    GUIElement* modal = m_manager.getActiveModal();
    GUIElement* hit = modal ? modal->findElementAt(x, y) : hitTest(x, y);
    for (GUIElement* current = hit; current; current = current->getParent()) {
        if (current->isEnabled() && current->isEffectivelyVisible() &&
            current->hasContextMenu()) {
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
    GUIElement* hit = modal ? modal->findElementAt(x, y) : hitTest(x, y);
    for (GUIElement* current = hit; current; current = current->getParent()) {
        if (current->isPointerInputEligible() && current->contains(x, y)) {
            const GUIElement::PointerCallback* cb = pointerCallbackForEvent(current, event.type);
            if (cb && *cb && (*cb)(current, localizedEvent(current, base))) {
                return true;
            }
        }
        if (current == modal) break;
    }
    return false;
}

void EventDispatcher::updateHoverCallbacks(int x, int y, GUIElement* modal) {
    if (m_manager.m_pointerHoverElements.empty()) return;

    // Deterministic ordering: leaves fire deepest-first, then enters fire
    // deepest-first (child before parent).
    std::vector<ElementHandle> handles = m_manager.m_pointerHoverElements;
    struct PendingHover {
        ElementHandle handle;
        int depth = 0;
        bool enter = false;
    };
    std::vector<PendingHover> leaves;
    std::vector<PendingHover> enters;

    for (const ElementHandle& handle : handles) {
        GUIElement* element = m_manager.resolve(handle);
        if (!element) continue;
        if (modal && !GUIManager::isInSubtree(element, modal)) {
            // Blocked background: drop hover state silently, never fire its
            // enter/leave callbacks while the modal is active.
            if (element->isPointerHovered()) {
                element->m_pointerHovered = false;
            }
            continue;
        }
        const bool shouldHover = element->isPointerInputEligible() && element->contains(x, y);
        if (element->isPointerHovered() == shouldHover) continue;
        PendingHover pending{handle, elementDepth(element), shouldHover};
        (shouldHover ? enters : leaves).push_back(pending);
    }

    auto byDepthDescending = [](const PendingHover& a, const PendingHover& b) {
        return a.depth > b.depth;
    };
    std::stable_sort(leaves.begin(), leaves.end(), byDepthDescending);
    std::stable_sort(enters.begin(), enters.end(), byDepthDescending);

    const uint32_t modifiers = static_cast<uint32_t>(SDL_GetModState());
    for (const PendingHover& pending : leaves) {
        if (GUIElement* element = m_manager.resolve(pending.handle)) {
            element->updatePointerHover(false, x, y, modifiers);
        }
    }
    for (const PendingHover& pending : enters) {
        if (GUIElement* element = m_manager.resolve(pending.handle)) {
            element->updatePointerHover(true, x, y, modifiers);
        }
    }
}

void EventDispatcher::updateCursorShapeForPosition(int x, int y) {
    const CursorShape shape = m_manager.getCursorShapeAt(x, y);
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

GUIElement* EventDispatcher::findDragTarget(int x, int y, GUIElement* modal) const {
    GUIElement* hit = modal ? modal->findElementAt(x, y) : hitTest(x, y);
    for (GUIElement* current = hit; current; current = current->getParent()) {
        if (current->isPointerInputEligible() && current->contains(x, y) &&
            current->hasAnyDragCallback()) {
            return current;
        }
        if (current == modal) break;
    }
    return nullptr;
}

bool EventDispatcher::startPointerDrag(GUIElement* owner, const PointerEvent& base,
                                       int /*x*/, int /*y*/) {
    if (!owner) return false;
    m_pointerDragOwner = m_manager.getHandle(owner);
    const PointerEvent dragEvent = localizedEvent(owner, base);
    m_lastDragEvent = dragEvent;

    bool consumed = false;
    const GUIElement::PointerCallback& startCb = owner->getOnDragStart();
    if (startCb && startCb(owner, dragEvent)) {
        consumed = true;
    }

    if (m_pointerDragOwner.valid() && m_manager.resolve(m_pointerDragOwner) == owner &&
        owner->isPointerInputEligible()) {
        capture(owner, true, true);
    } else {
        m_pointerDragOwner = ElementHandle{};
    }
    return consumed;
}

bool EventDispatcher::finishPointerDrag(GUIElement* owner, const PointerEvent& event) {
    if (!m_pointerDragOwner.valid()) return false;
    GUIElement* dragOwner = m_manager.resolve(m_pointerDragOwner);
    m_pointerDragOwner = ElementHandle{};
    GUIElement* target = dragOwner ? dragOwner : owner;
    if (!target) return false;
    const PointerEvent dragEvent = localizedEvent(target, event);
    m_lastDragEvent = dragEvent;
    const GUIElement::PointerCallback& cb = target->getOnDragEnd();
    if (cb && cb(target, dragEvent)) return true;
    return false;
}

void EventDispatcher::cancelPointerDrag() {
    if (!m_pointerDragOwner.valid()) return;
    GUIElement* owner = m_manager.resolve(m_pointerDragOwner);
    m_pointerDragOwner = ElementHandle{};
    if (!owner) return;
    PointerEvent event = m_lastDragEvent;
    event = localizedEvent(owner, event);
    event.button = PointerButton::None;
    event.clickCount = 0;
    event.wheelX = 0.0f;
    event.wheelY = 0.0f;
    const GUIElement::PointerCallback& cb = owner->getOnDragEnd();
    if (cb) {
        cb(owner, event);
    }
}

bool EventDispatcher::pointerDragActive() const {
    return m_pointerDragOwner.valid() && m_manager.resolve(m_pointerDragOwner) != nullptr;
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
        cancelPointerDrag();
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
        cancelPointerDrag();
    } else {
        m_capture = PointerCapture{};
        cancelPointerDrag();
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
