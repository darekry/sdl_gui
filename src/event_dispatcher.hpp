#pragma once

#include "element_handle.hpp"
#include "gui.hpp"
#include "std.hpp"

class GUIManager;

/**
 * @brief PointerCapture state (point 1d).
 *
 * The captured element receives every mouse event directly (no tree DFS),
 * which is what keeps a drag alive outside its bounds. `moveOutside` controls
 * whether onDragMove() is also invoked for positions outside the owner;
 * `autoReleaseOnUp` ends the capture on the left-button release even when the
 * owner forgot releaseMouse(). A generational handle makes a destroyed owner
 * resolve to null, so routing never calls a dangling pointer.
 */
struct PointerCapture {
    ElementHandle owner;
    bool autoReleaseOnUp = true;
    bool moveOutside = true;

    [[nodiscard]] bool active() const { return owner.valid(); }
};

/**
 * @brief Central event routing, hit-testing and context-menu gesture.
 *
 * GUIManager::processEvent() delegates here. This is the only place that
 * parses SDL_EVENT_MOUSE_* / keyboard routing; widgets implement
 * handleSelf()/onDragMove()/requestContextMenu() instead of their own
 * handleEvent() DFS. Hit-testing uses one GUIElement::contains() pass
 * (findElementAt) for focus policy and the keyboard context-menu gesture,
 * instead of inferring targets from hover flags or focus.
 */
class EventDispatcher {
public:
    explicit EventDispatcher(GUIManager& manager) : m_manager(manager) {}
    ~EventDispatcher();

    EventDispatcher(const EventDispatcher&) = delete;
    EventDispatcher& operator=(const EventDispatcher&) = delete;

    bool dispatch(const SDL_Event& event);

    // Topmost visible element at a window position (cursor overlay excluded).
    [[nodiscard]] GUIElement* hitTest(int x, int y) const;
    // Deepest hit and its ancestors that advertise a context menu.
    [[nodiscard]] GUIElement* contextTargetAt(int x, int y) const;
    // Semantic contextMenu(x, y) gesture: RMB-down and Menu / Shift+F10 share it.
    bool dispatchContextMenuAt(int x, int y);

    // Recompute hover enter/leave from the last mouse position (called when
    // an element hides/disables/deletes or a modal activates). Destructor
    // path drops the dying subtree directly without a tree hit-test.
    void refreshHover();
    void dropHoveredSubtree(GUIElement* root);
    void clearHoveredElements();

    // Pointer capture (delegated from GUIManager/GUIElement).
    void capture(GUIElement* owner, bool moveOutside = true, bool autoReleaseOnUp = true);
    void release();
    void releaseIfOwner(GUIElement* owner);
    [[nodiscard]] GUIElement* captureOwner() const;
    [[nodiscard]] const PointerCapture& pointerCapture() const { return m_capture; }

private:
    [[nodiscard]] GUIElement* targetElementAt(int x, int y, const GUIElement* modal) const;
    bool dispatchPointerBubbling(const SDL_Event& event, int x, int y,
                                 GUIElement* modal = nullptr);
    void updateHoverCallbacks(int x, int y, GUIElement* modal, GUIElement* hit);
    void updateCursorShapeForPosition(int x, int y, GUIElement* modal, GUIElement* hit);
    void applySystemCursor(CursorShape shape);
    [[nodiscard]] static const PointerCallback* pointerCallbackForEvent(const GUIElement* element,
                                                                        Uint32 type);

    GUIManager& m_manager;
    PointerCapture m_capture;
    std::vector<ElementHandle> m_hoveredElements;
    CursorShape m_appliedCursorShape = CursorShape::Default;
    SDL_Cursor* m_systemCursor = nullptr;
};
