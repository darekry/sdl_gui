#pragma once

#include "std.hpp"

#include "texture_manager.hpp"
#include "font_manager.hpp"
#include "sdl_rect_helpers.hpp"
#include <SDL3/SDL.h>
#include "animation_manager.hpp"
#include "style.hpp"
#include "style_registry.hpp"
#include "anchor.hpp"
#include "constants.hpp"
#include "component_type.hpp"
#include "element_handle.hpp"

#include "logger.hpp"

class GUIManager;
class ILayoutManager;

// ---------------------------------------------------------------------------
// Custom draw / event hooks (C API: sdlgui_element_set_draw_hook / _event_hook).
//
// Draw hooks switch the element to the direct-render path so the callback
// receives a real SDL_Renderer*, its local rect {0,0,w,h} and the ancestors'
// clip translated to local coordinates. An element carrying a draw hook is
// never baked into the shared render cache, and rotation is ignored for it
// (hook + rotation is a documented limitation).
// ---------------------------------------------------------------------------
enum class DrawPhase : uint8_t { Before = 0, Replace = 1, After = 2 };

struct DrawHook {
    using Callback = std::function<void(SDL_Renderer*, const SDL_Rect& /*rect*/,
                                        const SDL_Rect& /*clip*/, void* /*userdata*/)>;
    Callback callback;
    void* userdata = nullptr;
    [[nodiscard]] bool set() const { return static_cast<bool>(callback); }
};

struct EventHook {
    using Callback = std::function<bool(const SDL_Event&, int /*local_x*/,
                                        int /*local_y*/, void* /*userdata*/)>;
    Callback callback;
    void* userdata = nullptr;
    [[nodiscard]] bool set() const { return static_cast<bool>(callback); }
};

// ---------------------------------------------------------------------------
// Pointer gesture callbacks / cursor shape (Pillar 3).
// ---------------------------------------------------------------------------
enum class PointerButton : uint8_t { None = 0, Left, Middle, Right, Other };

// Header-only pointer event value. Window coordinates are relative to the GUI
// window; local coordinates are relative to the receiving element (recomputed
// per bubbling recipient). wheelX/wheelY are 0 for non-wheel events.
struct PointerEvent {
    int windowX = 0;
    int windowY = 0;
    int localX = 0;
    int localY = 0;
    PointerButton button = PointerButton::None;
    int clickCount = 0;
    uint32_t modifiers = 0;  // SDL_Keymod bits
    float wheelX = 0.0f;
    float wheelY = 0.0f;
};

[[nodiscard]] inline PointerButton pointerButtonFromSDL(Uint8 button) {
    switch (button) {
        case SDL_BUTTON_LEFT: return PointerButton::Left;
        case SDL_BUTTON_MIDDLE: return PointerButton::Middle;
        case SDL_BUTTON_RIGHT: return PointerButton::Right;
        case 0: return PointerButton::None;
        default: return PointerButton::Other;
    }
}

[[nodiscard]] inline Uint8 pointerButtonToSDL(PointerButton button) {
    switch (button) {
        case PointerButton::Left: return SDL_BUTTON_LEFT;
        case PointerButton::Middle: return SDL_BUTTON_MIDDLE;
        case PointerButton::Right: return SDL_BUTTON_RIGHT;
        case PointerButton::Other: return 0;
        case PointerButton::None:
        default: return 0;
    }
}

enum class DialogButtonRole : uint8_t {
    None = 0,
    Default,
    Cancel
};

enum class CursorShape : uint8_t {
    Default = 0,
    Pointer,
    Text,
    Move,
    ResizeHorizontal,
    ResizeVertical,
    Crosshair,
    Wait
};

class GUIElement {
private:
    std::string tooltip;
    uint32_t tooltipTimerId = 0;
public:
    int m_x, m_y; // Public fields as requested
    int m_width, m_height;
    bool m_enabled = true;
    bool m_visible = true;

    GUIElement(GUIManager& manager, int x, int y, int width, int height);
    virtual ~GUIElement();
    void setTooltip(const std::string& text);
    void setID(std::string_view id);
    [[nodiscard]] std::string_view getID() const;
    // Dialog control id (Win16 control-id parity). -1 = unset. The C API
    // validates 0..0xffff; the C++ setter stores any value.
    void setControlId(int id) { m_control_id = id; }
    [[nodiscard]] int getControlId() const { return m_control_id; }
    // Dialog button role (Default/Cancel): consumed by ModalDialog's Enter/Esc
    // path. Generic so any dialog button widget can advertise the role.
    void setDialogButtonRole(DialogButtonRole role) { m_dialogButtonRole = role; }
    [[nodiscard]] DialogButtonRole getDialogButtonRole() const { return m_dialogButtonRole; }
    // First descendant (DFS, self included) whose id matches. nullptr when
    // none. Search is scoped to this element's subtree.
    [[nodiscard]] GUIElement* findById(std::string_view id) const;
    // First descendant (DFS, self included) with the given control id.
    [[nodiscard]] GUIElement* findByControlId(int control_id) const;
    [[nodiscard]] int getX() const { return m_x; }
    int getY() const { return m_y; }
    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    void getSize(int& width, int& height) const;

    void setPosition(int x, int y);
    void setSize(int width, int height);
    void setParent(GUIElement* parent);
    
    // === Layout pass (Measure/Arrange) ===

    /** Set anchor for responsive positioning (data for AnchorLayout) */
    void setAnchor(const Anchor& anchor);
    [[nodiscard]] const Anchor& getAnchor() const { return m_anchor; }
    [[nodiscard]] bool hasAnchor() const { return m_anchor.hasAnyAnchor(); }

    /** Set dock edge (data for DockLayout). Triggers parent re-layout. */
    void setDock(Dock dock);
    [[nodiscard]] Dock getDock() const { return m_dock; }

    /** Custom layout manager for this container (null = default AnchorLayout) */
    void setLayoutManager(std::unique_ptr<ILayoutManager> manager);
    [[nodiscard]] ILayoutManager* getLayoutManager() const { return m_layoutManager.get(); }

    /**
     * @brief Arrange this element's children (one LayoutPass step).
     * Default: AnchorLayout — each child placed per its own Anchor.
     * Widgets with internal geometry (Button label, Slider parts,
     * ScrollArea sliders, TabControl tabs, dialog button strips) override it.
     * Replaces the old onSizeChanged() hook.
     */
    virtual void layoutChildren();

    /** Recompute own rect from parent size, then layoutChildren() (call on resize) */
    void updateLayout(int parentWidth, int parentHeight);

    /**
     * @brief Mark this subtree for automatic relayout.
     * Propagates dirty state to ancestors; the top-level is queued in the
     * GUIManager and laid out on the next flush (update()/render()/flushLayout()).
     * Safe to call from widgets on text/font/wrap/auto-size changes.
     */
    void invalidateLayout();

    SDL_Point getAbsolutePosition() const;
    SDL_Point getRelativePosition() const { return {m_x, m_y}; }
    void invalidateAbsPosCache();
    
    virtual bool contains(int x, int y) const;
    bool contains(float x, float y) const;
    
    SDL_Point toLocalCoords(int globalX, int globalY) const;
    
    void setRotation(double angleDegrees);
    double getRotation() const { return m_rotation; }
    void setRotationCenter(int cx, int cy);
    SDL_Point getRotationCenter() const { return m_rotationCenter; }
    virtual bool handleEvent(const SDL_Event& e);
    /**
     * @brief Widget's own event handling (Template Method hook, point 1).
     *
     * handleEvent() runs the fixed pipeline: dispatchEventHook() →
     * (disabled? state=Disabled) → propagateToChildren() → handleSelf() →
     * processRightClick(). Widgets override handleSelf()/onDragMove(), NOT
     * handleEvent(): child-DFS, hover from the event position and RMB
     * consumption live in the base. EventDispatcher owns hit-testing,
     * PointerCapture and the keyboard context-menu gesture.
     * Default: hover update (all mouse events) + press-state update; consumes
     * nothing.
     */
    virtual bool handleSelf(const SDL_Event& e);
    /**
     * @brief Drag gesture hook (PointerCapture), called with window coords.
     *
     * While this element owns the mouse capture, EventDispatcher calls
     * onDragMove() for every motion event (including positions outside the
     * widget when the capture allows moveOutside). Widgets implement drag
     * semantics here instead of parsing SDL_EVENT_MOUSE_MOTION in
     * handleSelf()/handleEvent(). Return true when the move was consumed.
     */
    virtual bool onDragMove(int /*x*/, int /*y*/) { return false; }
    void processHoverTooltip(bool currentlyHovered);
    void processButtonEvent(const SDL_Event& e);

    // Semantic context-menu gesture (RMB-down and Menu / Shift+F10 share it).
    // hasContextMenu() advertises a target without firing anything; the
    // dispatcher uses it to pick the deepest hit under the cursor.
    // requestContextMenu() opens the menu and returns true when consumed.
    // Text fields and grids override both to provide their own menu.
    [[nodiscard]] virtual bool hasContextMenu() const {
        return static_cast<bool>(m_onRightClick);
    }
    virtual bool requestContextMenu(int x, int y);

    // Right mouse button (context menu trigger).
    // Called with the element and the click position in window coordinates.
    // The element consumes the RMB press, so ancestors do not fire their own callbacks.
    using OnRightClickCallback = std::function<void(GUIElement*, float x, float y)>;
    void setOnRightClickCallback(OnRightClickCallback callback) { m_onRightClick = std::move(callback); }
    [[nodiscard]] bool hasOnRightClickCallback() const { return static_cast<bool>(m_onRightClick); }

    // === Pointer gesture callbacks (Pillar 3) ===
    // Callback receives the element and a PointerEvent whose localX/localY are
    // relative to that element. Returning true consumes the event: further
    // bubbling to ancestors and the legacy handleEvent() propagation for that
    // event are skipped. Hover callbacks are notifications (return ignored).
    using PointerEvent = ::PointerEvent;
    using PointerButton = ::PointerButton;
    using CursorShape = ::CursorShape;
    using PointerEventType = ::PointerEvent;
    using CursorShapeType = ::CursorShape;
    using PointerCallback = std::function<bool(GUIElement*, const ::PointerEvent&)>;

    void setOnPointerDown(PointerCallback callback);
    void setOnPointerUp(PointerCallback callback);
    void setOnPointerMove(PointerCallback callback);
    void setOnWheel(PointerCallback callback);
    void setOnHoverEnter(PointerCallback callback);
    void setOnHoverLeave(PointerCallback callback);
    void setOnDragStart(PointerCallback callback);
    void setOnDragMove(PointerCallback callback);
    void setOnDragEnd(PointerCallback callback);

    [[nodiscard]] const PointerCallback& getOnPointerDown() const;
    [[nodiscard]] const PointerCallback& getOnPointerUp() const;
    [[nodiscard]] const PointerCallback& getOnPointerMove() const;
    [[nodiscard]] const PointerCallback& getOnWheel() const;
    [[nodiscard]] const PointerCallback& getOnHoverEnter() const;
    [[nodiscard]] const PointerCallback& getOnHoverLeave() const;
    [[nodiscard]] const PointerCallback& getOnDragStart() const;
    [[nodiscard]] const PointerCallback& getOnDragMove() const;
    [[nodiscard]] const PointerCallback& getOnDragEnd() const;

    [[nodiscard]] bool hasOnPointerDown() const { return static_cast<bool>(getOnPointerDown()); }
    [[nodiscard]] bool hasOnPointerUp() const { return static_cast<bool>(getOnPointerUp()); }
    [[nodiscard]] bool hasOnPointerMove() const { return static_cast<bool>(getOnPointerMove()); }
    [[nodiscard]] bool hasOnWheel() const { return static_cast<bool>(getOnWheel()); }
    [[nodiscard]] bool hasOnHoverEnter() const { return static_cast<bool>(getOnHoverEnter()); }
    [[nodiscard]] bool hasOnHoverLeave() const { return static_cast<bool>(getOnHoverLeave()); }
    [[nodiscard]] bool hasOnDragStart() const { return static_cast<bool>(getOnDragStart()); }
    [[nodiscard]] bool hasOnDragMove() const { return static_cast<bool>(getOnDragMove()); }
    [[nodiscard]] bool hasOnDragEnd() const { return static_cast<bool>(getOnDragEnd()); }
    [[nodiscard]] bool hasAnyDragCallback() const {
        return hasOnDragStart() || hasOnDragMove() || hasOnDragEnd();
    }
    [[nodiscard]] bool hasPointerCallbacks() const;

    // Cursor shape requested while the pointer hovers this element. The
    // deepest non-Default shape in the hovered enabled chain wins.
    void setCursorShape(CursorShape shape) { m_cursorShape = shape; }
    [[nodiscard]] CursorShape getCursorShape() const { return m_cursorShape; }

    void render(SDL_Renderer* renderer);
    
    virtual bool isOverlay() const {
        // ContextMenu is modeled in its own header without an override; keep
        // it in the overlay layer (never modal).
        return getComponentTypeId() == ComponentType::ContextMenu;
    }
    /// Input modality (separate from the render overlay layer). Menus and
    /// popups are overlays but not modal; ModalDialog is modal while open and
    /// visibly active. Only the topmost active modal blocks outside input.
    [[nodiscard]] virtual bool isModal() const { return false; }
    virtual void renderOverlay(SDL_Renderer* renderer);
    void setClipChildren(bool clip);

    
    // Out-of-line: hiding/disabling an element that owns the pointer capture
    // releases it immediately (onMouseCaptureLost once, no waiting for the
    // next mouse event).
    void setEnabled(bool enabled);
    [[nodiscard]] bool isEnabled() const { return m_enabled; }
    void setVisible(bool visible);
    [[nodiscard]] bool isVisible() const { return m_visible; }
    [[nodiscard]] bool isHovered() const { return m_isHovered; }
    // Transient per-element opacity (0 = invisible, 1 = opaque). Unlike Style
    // colors it is NOT themed/per-state: it is animation state, applied at
    // blit time (SDL_SetTextureAlphaMod around the cached-texture blit), so
    // changing it never rebuilds the render cache. Effective opacity is the
    // product over the parent chain, so fading a container fades its children.
    // NOTE: direct-render widgets (wantsDirectRender: Canvas, StringGrid,
    // ShaderPanel, ...) draw every frame outside the cache and do NOT pick
    // this up unless their drawDirect() consults getEffectiveOpacity().
    void setOpacity(float opacity);
    [[nodiscard]] float getOpacity() const { return m_opacity; }
    [[nodiscard]] float getEffectiveOpacity() const;
    // Fade own (+inherited, for children) opacity to 0 over durationMs, then
    // invoke onComplete. Driven by chained GUIManager::after() ticks holding
    // an ElementRef: safe when the element is deleted mid-fade (ticks become
    // no-ops). onComplete runs on the update() thread; calling
    // markForDeletion() there is safe (only flags; cleanup() erases later).
    void fadeOut(uint32_t durationMs, std::function<void()> onComplete = nullptr,
                 std::function<float(float)> easing = Easing::linear);
    // fadeOut() + markForDeletion() at the end. Disables input up front so
    // the fading element cannot be clicked again.
    void fadeOutAndDelete(uint32_t durationMs,
                          std::function<float(float)> easing = Easing::linear);
    void setState(ElementState newState);
    [[nodiscard]] ElementState getState() const { return m_state; }
    void setStyle(ElementState state, Style style);
    void setBackgroundColor(ElementState state, SDL_Color color);
    void setTextColor(ElementState state, SDL_Color color);
    void setTexture(ElementState state, SharedTexture texture);
    void setBorder(ElementState state, SDL_Color color, int width);
    void setBorderRadius(ElementState state, int radius);
    void setBevel(ElementState state, BevelType type);
    void setThumbColor(ElementState state, SDL_Color color);
    void setFillColor(ElementState state, SDL_Color color);
    Style getComposedStyle(ElementState state) const;
    // Hot path: the composed style by reference, no copy. The reference is
    // valid until the manager's next StyleRegistry::collectGarbage(), a
    // theme change, or this element's destruction — do not store it across
    // frames; copy the Style if it must outlive the current call.
    const Style& getComposedStyleRef(ElementState state) const;
    // Interned local-style delta held by this element (0 = theme only).
    [[nodiscard]] StyleDeltaId getStyleDeltaId() const { return m_styleDeltaId; }
    // Interned widget type ID. Each widget overrides it; the string name
    // exists only at the outer boundary (layout files, C-API) via
    // componentTypeFromString/componentTypeToString.
    virtual ComponentType getComponentTypeId() const = 0;
    // Whether the 3D bevel branch applies. Widgets without frames
    // (Label/Cursor/...) return false so bevel colors are ignored.
    virtual bool supportsBevel() const { return true; }
    // Keyboard-focus outline. Menus opt out: they own focus for key routing
    // (arrows/Enter/Esc) but draw their own highlight instead of an outline.
    virtual bool wantsFocusOutline() const { return true; }
    void markForDeletion();
    // Precyzyjny dirty (punkt 6, plaster 5): cached texture zależy tylko od
    // własnych inputów draw() — dzieci renderują się osobno na wierzch.
    // cascade brudzi self + wyłącznie rotowanych przodków (oni wpiekają
    // dzieci we własną teksturę). Nie-rotowani przodkowie nie są tykani.
    void markDirty(bool cascadeToParents = true);
    void markDirtyRecursively();
    bool isMarkedForDeletion() const;
    void cleanup();

    GUIElement* addChild(std::unique_ptr<GUIElement> child);
    void clearChildren();
    [[nodiscard]] GUIElement* getParent() const { return m_parent; }
    [[nodiscard]] GUIManager& getManager() const { return m_manager; }
    // Generational lifetime handle assigned by GUIManager::registerElement.
    // Stays with the element for life; any copy resolves to null after
    // unregister (no ABA on address reuse). Used by ElementRef, focus/capture
    // slots and editor maps instead of raw-pointer liveness sets.
    void setLifetimeHandle(ElementHandle h) { m_lifetimeHandle = h; }
    [[nodiscard]] ElementHandle lifetimeHandle() const { return m_lifetimeHandle; }
    [[nodiscard]] const std::vector<std::unique_ptr<GUIElement>>& getChildren() const { return m_children; }
    [[nodiscard]] size_t getChildCount() const { return m_children.size(); }
    [[nodiscard]] GUIElement* getChild(size_t index) const {
        return index < m_children.size() ? m_children[index].get() : nullptr;
    }
    size_t countDescendants() const;
    GUIElement* findElementAt(int x, int y);
    // m_visible AND every ancestor visible. Focus/eligibility use this so a
    // child of a hidden container is not treated as shown.
    [[nodiscard]] bool isEffectivelyVisible() const;

    // Focus and Capture API
    virtual void onFocusGained();
    virtual void onFocusLost();
    virtual void onMouseCaptureGained() {}
    virtual void onMouseCaptureLost() {}

    [[nodiscard]] bool canGetKeyboardFocus() const;
    void setCanGetKeyboardFocus(bool canFocus);
    [[nodiscard]] bool hasKeyboardFocus() const;

    // === Mouse capture contract ===
    // LMB down that starts a drag: captureMouse(). LMB up: handle the release
    // and releaseMouse() (GUIManager also auto-releases on LMB up). While
    // captured, mouse events go only to the owner; onMouseCaptureLost() must
    // reset the drag state (m_isDragging/m_activeThumb/...). Hover returns
    // with the next real motion event (no synthetic events).
    void captureMouse();
    // Explicit PointerCapture options: moveOutside keeps onDragMove() alive
    // beyond the widget bounds; autoReleaseOnUp ends the gesture on LMB up.
    void captureMouse(bool moveOutside, bool autoReleaseOnUp = true);
    // Releases only when this element is the current capture owner.
    void releaseMouse();
    [[nodiscard]] bool hasMouseCapture() const;

    // === Custom draw / event hooks ===
    // Install/replace one phase hook. Installing any hook forces direct
    // rendering (no cache). Pass a null callback to remove that phase.
    void setDrawHook(DrawPhase phase, DrawHook::Callback callback, void* userdata = nullptr);
    void clearDrawHooks();
    [[nodiscard]] bool hasDrawHooks() const;
    // Event hook: fires before child propagation in handleEvent(). Returning
    // true consumes the event. Mouse events get local x/y, others 0/0.
    void setEventHook(EventHook::Callback callback, void* userdata = nullptr);
    void clearEventHook();
    // Routes a command id to the nearest FormDialog ancestor (dynamic_cast).
    // No-op when the element is not inside a form.
    void notifyCommand(int command_id);

protected:
    // Fires the event hook (if any). Returns true when it consumed the event.
    // Every handleEvent() override must call this first so hooks work on
    // TextInput/TextArea/StringGrid/ListView/ModalDialog too.
    bool dispatchEventHook(const SDL_Event& e);

    // Pointer callback dispatch (EventDispatcher) and hover-state helpers.
    [[nodiscard]] bool isPointerInputEligible() const;
    void updatePointerHover(bool hovered, int windowX, int windowY, uint32_t modifiers);
    void clearPointerHoverRecursive();
    void clearHoverStateRecursive();
    // Modal activation: drop hover state without firing pointer callbacks.
    void clearHoverStateSilently();
    // Called by setVisible() when m_visible changes (ModalDialog hooks it to
    // release/acquire modality promptly).
    virtual void onVisibilityChanged(bool /*visible*/) {}
    [[nodiscard]] bool isPointerHovered() const { return m_pointerHovered; }
    // Render this element (and children) with the parent's clip. Does NOT
    // restore the clip at the end: every branch that changes it restores the
    // entry clip itself. GUIManager uses this directly for top-levels so a
    // steady-state frame performs no clip toggling at all; standalone callers
    // should use the public render(SDL_Renderer*), which restores the viewport.
    void render(SDL_Renderer* renderer, const SDL_Rect& parent_clip_rect);
    friend class GUIManager;
    friend class EventDispatcher;

    // Obrys fokusu klawiatury dla elementów nierotowanych (direct draw,
    // poza cache'em). Rotowane używają m_focusTexture (patrz render).
    // Nie mylić z renderOverlay() — tamto to warstwa overlay-stacka.
    void renderFocusOverlay(SDL_Renderer* renderer);
    // Odbudowa m_focusTexture (woła renderToCache; no-op dla nierotowanych).
    void rebuildFocusTexture(SDL_Renderer* renderer);

    // Brudzi wyłącznie rotowanych przodków (precyzyjny dirty, plaster 5).
    void markBakedAncestorsDirty();

    // Reverse child-DFS: first step of the handleEvent() pipeline.
    // Returns true when a child consumed the event.
    bool propagateToChildren(const SDL_Event& e);

    // Hover/tooltip update from event coordinates (MOTION only, one contains()).
    // Replaces hand-rolled hover blocks in widgets; never reads stale m_isHovered.
    void updateHoverState(const SDL_Event& e);

    // Fires m_onRightClick for an RMB press inside this element.
    // Returns true when the event was consumed (callback present and fired).
    bool processRightClick(const SDL_Event& e);
 
    uint32_t startTimer(uint32_t delay, bool singleShot, std::function<void(GUIElement*)> callback);
    void stopTimer(uint32_t timerId);
    
    std::string m_id;
    int m_control_id = -1;
    DialogButtonRole m_dialogButtonRole = DialogButtonRole::None;
    bool m_canGetKeyboardFocus = false;
    bool m_clip_children = true;
    std::array<DrawHook, 3> m_drawHooks{};
    EventHook m_eventHook;
    struct PointerCallbacks {
        PointerCallback onPointerDown;
        PointerCallback onPointerUp;
        PointerCallback onPointerMove;
        PointerCallback onWheel;
        PointerCallback onHoverEnter;
        PointerCallback onHoverLeave;
        PointerCallback onDragStart;
        PointerCallback onDragMove;
        PointerCallback onDragEnd;
    };
    std::unique_ptr<PointerCallbacks> m_pointerCallbacks;
    bool m_pointerHovered = false;
    CursorShape m_cursorShape = CursorShape::Default;
    [[nodiscard]] PointerCallbacks& ensurePointerCallbacks();
    
    // === Layout data ===
    Anchor m_anchor;  // Anchor for responsive positioning (consumed by AnchorLayout)
    Dock m_dock = Dock::None;  // Dock edge (consumed by DockLayout)
    std::unique_ptr<ILayoutManager> m_layoutManager;  // null = default AnchorLayout
    bool m_layoutDirty = false;
    bool m_inLayoutArrange = false;
    bool m_inSizeLayout = false;
    void clearLayoutDirtyRecursive();

    virtual void draw(SDL_Renderer* renderer) { drawBackgroundAndBorder(renderer); }

    // Shared render cache (TextureManager::renderCache).
    // Default true: draw() depends only on the composed style + state + size.
    // Widgets whose draw() reads internal state (checkbox, slider, text...),
    // must return false or include that state via getRenderCacheKeySuffix().
    virtual bool canShareRenderCache() const { return true; }
    virtual uint64_t getRenderCacheKeySuffix() const { return 0; }
    uint64_t buildRenderCacheKey() const;
    void renderToCache();
    // Drops the widget's strong ref and releases the render-cache key when it
    // points at a shared texture. No-op when m_cacheKey == 0 (private texture
    // or no cache): the own ref is still dropped.
    void releaseCachedRenderTexture();

    // Extension: direct drawing (without caching).
    // By default elements don't use drawDirect — they return false in wantsDirectRender().
    virtual bool wantsDirectRender() const { return false; }
    virtual void drawDirect([[maybe_unused]] SDL_Renderer* renderer) { /* no-op by default */ }
    void drawBackgroundAndBorder(SDL_Renderer* renderer);

    GUIManager& m_manager;
    ElementHandle m_lifetimeHandle;  // set by registerElement, see above
    bool m_isHovered = false;
    bool m_isMarkedForDeletion = false;
    OnRightClickCallback m_onRightClick;
    GUIElement* m_parent;
    // True while the element is owned by GUIManager as a top-level (m_elements
    // or the pending queue). setAnchor() uses it to re-place the element
    // against the manager viewport instead of assuming a parent.
    bool m_isTopLevel = false;
    mutable SDL_Point m_cachedAbsPos = {0, 0};
    mutable bool m_absPosValid = false;
    bool m_isDirty = true;
        SharedTexture m_cachedTexture;
        uint64_t m_cacheKey = 0;
        // Sam obrys fokusu (lokalne współrzędne), blitowany z tą samą rotacją
        // co treść. Istnieje tylko dla rotowanych; nierotowane rysują obrys
        // bezpośrednio (renderFocusOverlay). Odbudowa w renderToCache().
        SharedTexture m_focusTexture;
        // Local style overrides are interned in the manager's
        // StyleRegistry; the element keeps one 4-byte delta id
        // (kNoStyleDelta = theme only). This replaced the per-element
        // 4x optional<Style> + 4x resolved Style buffers (~1120 B/widget).
        StyleDeltaId m_styleDeltaId = kNoStyleDelta;
        static constexpr size_t stateIndex(ElementState state) {
            return static_cast<size_t>(state);
        }
        // COW edit of one state's local override: copy the current delta,
        // apply fn to the state's slot (creating it empty when absent),
        // re-intern, swap ids. Identical results re-intern to the same id,
        // so repeated identical setters allocate nothing new. The work
        // lives in editLocalStyleImpl (gui.cpp): GUIManager is incomplete
        // here, so a template body cannot call getStyleRegistry() directly.
        template <typename Fn>
        void editLocalStyle(ElementState state, Fn&& fn) {
            editLocalStyleImpl(state, [&fn](Style& s) { fn(s); });
        }
        void editLocalStyleImpl(ElementState state, const std::function<void(Style&)>& fn);
        ElementState m_state = ElementState::Normal;
    // Blit-time opacity multiplier, see setOpacity(). Not part of the render
    // cache key (never baked into pixels).
    float m_opacity = 1.0f;
    std::vector<std::unique_ptr<GUIElement>> m_children;
    
    double m_rotation = 0.0;
    SDL_Point m_rotationCenter = {-1, -1};
};

void drawRoundedFilledRect(SDL_Renderer* renderer, SDL_FRect rect, float radius, SDL_FColor color);
void drawRoundedRectBorder(SDL_Renderer* renderer, SDL_FRect rect, float radius, SDL_FColor color, float thickness);
void drawRoundedTexturedRect(SDL_Renderer* renderer, SDL_FRect rect, float radius, SDL_Texture* texture);

// One 1px bevel frame: topLeftColor on top and left, bottomRightColor on bottom and right.
// Bottom/right edges are drawn last — they overwrite the top-right and bottom-left corners (as in Win95).
void drawBevelFrame(SDL_Renderer* renderer, SDL_Rect rect, int thickness, SDL_Color topLeftColor, SDL_Color bottomRightColor);

// Draws the bevels stored in the style (outer and inner, 1px each).
// A plain border (borderColor/borderWidth) is then ignored.
void drawStyleBevel(SDL_Renderer* renderer, SDL_Rect rect, const Style& style);

// Single border renderer for all widgets: bevel (when the widget supports
// it and the style carries bevel colors) takes priority over the plain
// border, exactly as drawBackgroundAndBorder always did. Custom-draw widgets
// (e.g. RadioButton) must call this instead of duplicating the branch.
void drawResolvedBorder(SDL_Renderer* renderer, SDL_Rect rect, const Style& style, bool withBevel);

// Accent-color helpers with backwards-compat fallback to borderColor.
SDL_Color effectiveThumbColor(const Style& style, SDL_Color fallback = {100, 100, 100, 255});
SDL_Color effectiveFillColor(const Style& style, SDL_Color fallback = {100, 100, 100, 255});

// Fills the 4 edge colors in the style with the Windows 95/98 system palette.
// Used by GUIElement::setBevel and the layout parsers ("bevel" shorthand).
void applyBevelToStyle(Style& style, BevelType type);

inline void drawTitleBar(SDL_Renderer* renderer, int x, int y, int w, int h) {
    SetDrawColor(renderer, constants::kTitleBarColor);
    RenderFillRect(renderer, SDL_Rect{x, y, w, h});
    SetDrawColor(renderer, constants::kTitleBarLineColor);
    RenderLine(renderer, x, y + h, x + w, y + h);
}
