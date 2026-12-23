#pragma once


#include <SDL3/SDL.h>
#include "gui.hpp"
#include "font_manager.hpp"
#include "texture_manager.hpp"
#include "timer_manager.hpp"
#include "theme.hpp"
#include "style_registry.hpp"
#include "animation_manager.hpp"
#include "cursor.hpp"
#include "element_handle.hpp"
#include "overlay_stack.hpp"
#include "event_dispatcher.hpp"
#include "focus_manager.hpp"
#include <SDL3/SDL_gpu.h>

#include "std.hpp"

class TimerManager;
class AnimationManager;
class GUIElement;
class Theme;
class Panel;
class Label;
class ContextMenu;
class MenuBar;
class ModalDialog;
struct ContextMenuItem;

template<typename T>
class ElementRef;

/**
 * @brief Callback type for window resize events
 * Parameters: new window width, new window height
 */
using ResizeCallback = std::function<void(int, int)>;

class GUIManager {
public:
    /**
     * @brief Viewport (rozmiar okna) wstrzykiwany w konstruktorze — nigdy 0x0.
     * Niezmiennik NonZero: getWindowSize() zawsze zwraca wymiary > 0, więc
     * żaden widget nie potrzebuje fallbacku rozmiaru.
     */
    explicit GUIManager(SDL_Renderer* renderer, Viewport viewport);
    ~GUIManager();

    GUIElement* addElement(std::unique_ptr<GUIElement> element);

    template<typename T, typename... Args>
    T* create(Args&&... args) {
        auto widget = std::make_unique<T>(*this, std::forward<Args>(args)...);
        T* raw = widget.get();
        addElement(std::move(widget));
        return raw;
    }

    template<typename T, typename... Args>
    T* create(GUIElement* parent, Args&&... args) {
        auto widget = std::make_unique<T>(*this, std::forward<Args>(args)...);
        T* raw = widget.get();
        parent->addChild(std::move(widget));
        return raw;
    }

    /*
     * Detach a top-level element without deleting it.
     * Returns the unique_ptr, or nullptr if the element is not a top-level element.
     * The element keeps its lifetime slot (handle stays valid).
     */
    std::unique_ptr<GUIElement> detachElement(GUIElement* element);

    bool processEvent(const SDL_Event& e);
    void update();
    void render();
    void cleanup();
    
    // === Resize handling ===
    
    /**
     * @brief Handle window resize - updates all anchored elements
     * Call this when window size changes (SDL_EVENT_WINDOW_RESIZED)
     * @param width New window width
     * @param height New window height
     */
    void handleResize(int width, int height);

    // === Automatic relayout (Pillar 4) ===
    /** Run layout passes for dirty top-levels (bounded, re-entrancy safe). */
    void flushLayout();
    /** Force an immediate layout pass over all top-levels. */
    void relayoutNow();
    
    /**
     * @brief Set custom resize callback for additional handling
     * Callback is called after anchored elements are updated
     */
    void setResizeCallback(ResizeCallback callback);
    
    /**
     * @brief Get current stored window size (always > 0, see Viewport).
     */
    void getWindowSize(int& width, int& height) const;
    [[nodiscard]] Viewport getViewport() const { return Viewport{m_windowWidth, m_windowHeight}; }

    SDL_Renderer* getRenderer() const { return m_renderer; }
    SDL_GPUDevice* getGPUDevice() const { return SDL_GetGPURendererDevice(m_renderer); }
    FontManager& getFontManager() { return m_fontManager; }
    const FontManager& getFontManager() const { return m_fontManager; }
    TextureManager& getTextureManager() { return m_textureManager; }
    const TextureManager& getTextureManager() const { return m_textureManager; }
    TimerManager* getTimerManager();
    AnimationManager* getAnimationManager();

    // Fire-and-forget timers with a simplified signature (no GUIElement*
    // target). Fired from update(), like all TimerManager timers.
    // NOTE: unlike addTimer(target, ...), these are NOT tied to any widget
    // lifetime — capture ElementRef (not raw pointers) for widget access.
    uint32_t after(uint32_t delayMs, std::function<void()> callback);
    uint32_t every(uint32_t intervalMs, std::function<void()> callback);
    void cancelTimer(uint32_t timerId);
    
    void showTooltip(GUIElement* target, const std::string& text);
    void hideTooltip();
    [[nodiscard]] GUIElement* getActiveTooltip() const { return tooltipElement; }

    // Shared right-click context menu (one instance, reused; items rebuilt on each show).
    // Used for the default Cut/Copy/Paste/Select All menu in text fields and for custom menus.
    // Item actions no longer need isElementAlive guards when they capture an
    // ElementRef (handle-based, auto-null after destroy).
    void showContextMenu(const std::vector<ContextMenuItem>& items, float x, float y);
    void closeContextMenu();
    [[nodiscard]] bool isContextMenuVisible() const;
    [[nodiscard]] ContextMenu* getContextMenu();

    void setTheme(Theme theme);
    Theme& getTheme();

    // Global interned style registry (see style_registry.hpp). Declared
    // after m_theme (holds a reference to it) and kept alive across
    // ~GUIManager's m_elements.clear() so ~GUIElement can release deltas.
    StyleRegistry& getStyleRegistry() { return m_styleRegistry; }
    const StyleRegistry& getStyleRegistry() const { return m_styleRegistry; }

    // Global menu bar: receives Alt/F10/mnemonics/shortcuts before focused
    // widgets (standard Win32 accelerator order). The first MenuBar added to
    // the manager registers itself; nullptr clears (resolves dead bars).
    void setMenuBar(MenuBar* menuBar);
    [[nodiscard]] MenuBar* getMenuBar() const;

    GUIElement* findElementAt(int x, int y);

    void captureMouse(GUIElement* element);
    // PointerCapture options: moveOutside keeps onDragMove() beyond bounds;
    // autoReleaseOnUp ends the gesture on the left-button release.
    void captureMouse(GUIElement* element, bool moveOutside, bool autoReleaseOnUp = true);
    void releaseMouse();
    [[nodiscard]] GUIElement* getMouseCapture() const;
    // MousePositionService: one source of truth for the cursor and the
    // keyboard context-menu gesture. Fed by every mouse event in
    // processEvent(); Cursor::getPosition() reads it (no SDL_GetMouseState).
    void updateMousePosition(const SDL_Event& event);
    void getMousePosition(int& x, int& y) const;
    // Mechanical setter: assigns focus unconditionally (clears with nullptr).
    void setKeyboardFocus(GUIElement* element);
    /**
     * @brief Focus policy (point 1b): the only way for widgets to TAKE focus.
     * Grants focus only to registered, focusable, enabled, visible elements;
     * nullptr always clears. Returns true when focus was assigned.
     */
    bool requestFocus(GUIElement* element);
    [[nodiscard]] GUIElement* getKeyboardFocus() const;
    // True when the focused element is this element or one of its descendants.
    // Used by overlays (e.g. ContextMenu::hide) instead of walking parents
    // with raw pointers that may dangle.
    [[nodiscard]] bool isFocusInside(const GUIElement* element) const;
    void focusNextElement(bool forward);

    // FocusScope: saves the current focus so overlays (context menu/popups)
    // can restore it on close. popFocusScope(false) drops the saved handle
    // without restoring (focus moved elsewhere meanwhile).
    void pushFocusScope();
    void popFocusScope(bool restore = true);

    void setCursor(std::unique_ptr<Cursor> new_cursor);
    [[nodiscard]] Cursor* getCursor() const { return cursor.get(); }

    // Cursor shape resolved from the deepest hovered enabled element chain on
    // the last mouse movement. Queryable even while an overlay Cursor widget
    // owns the physical cursor (the dispatcher does not fight it).
    [[nodiscard]] CursorShape getHoveredCursorShape() const { return m_hoveredCursorShape; }
    [[nodiscard]] CursorShape getCursorShapeAt(int x, int y) const;

    // Dynamic overlay flip (StringGrid::start/stopEditing) — the element is
    // already in m_elements, only the cached overlay view needs a rebuild.
    void notifyOverlayChanged() { m_overlayStack.markDirty(); }
    // Topmost visible overlay (dialog / editor / menu popup), or nullptr.
    GUIElement* getActiveOverlay() const;
    // Topmost visible, non-deleting overlay with isModal() true. Menus,
    // context menus and the StringGrid editor are overlays but not modal.
    GUIElement* getActiveModal() const;

    // === Generational lifetime (point 5: SlotMap + ElementHandle) ===
    //
    // registerElement assigns (or reuses) a slot and stamps the element's
    // lifetime handle; unregisterElement bumps the generation so all existing
    // handle copies stop resolving. Safe against address reuse (ABA).
    bool isElementAlive(GUIElement* element) const;
    void registerElement(GUIElement* element);
    void unregisterElement(GUIElement* element);

    // Diagnostic: number of markForDeletion() calls not yet consumed by
    // cleanup(). 0 means the next cleanup() can skip the recursive pass.
    [[nodiscard]] size_t getPendingDeletionCount() const { return m_pendingDeletionCount; }

    // True while ~GUIManager tears down its elements (suppresses hover/capture
    // callbacks during teardown so user callbacks don't outlive app state).
    [[nodiscard]] bool isDestroying() const { return m_isDestroying; }

    // O(1) handle API — the preferred way to hold elements across frames.
    [[nodiscard]] ElementHandle getHandle(const GUIElement* element) const;
    [[nodiscard]] GUIElement* resolve(ElementHandle handle) const;
    [[nodiscard]] bool isHandleAlive(ElementHandle handle) const;
    
    template<typename T = GUIElement>
    ElementRef<T> makeRef(T* element);

private:
    // GUIElement::markForDeletion() bumps the counter; cleanup() early-returns
    // when it is 0 (the common per-frame case). An element destroyed inside a
    // marked subtree, or detached after being marked, may leave the counter
    // over-counted until the next real cleanup — cleanup() resets it to 0.
    friend class GUIElement;
    friend class EventDispatcher;
    friend class ModalDialog;
    void notifyDeletionPending() { ++m_pendingDeletionCount; }
    void registerPointerHoverElement(GUIElement* element);
    void unregisterPointerHoverElement(GUIElement* element);

    // Dirty top-level tracking uses generational handles: a destroyed or
    // reused element address simply resolves to null on the next flush.
    void notifyLayoutDirty(GUIElement* topLevel);
    std::vector<ElementHandle> m_dirtyLayoutTopLevels;
    int m_layoutFlushDepth = 0;

    // One slot per registered element. Generation bumps on unregister;
    // resolve() requires generation match + alive + ptr set.
    struct LifetimeSlot {
        GUIElement* ptr = nullptr;
        uint32_t generation = 1;
        bool alive = false;
    };
    mutable std::vector<LifetimeSlot> m_slots;
    mutable std::vector<uint32_t> m_freeSlots;
    mutable std::unordered_map<const GUIElement*, uint32_t> m_ptrToSlot;

    [[nodiscard]] ElementHandle registerSlot(GUIElement* element) const;
    [[nodiscard]] GUIElement* resolveSlot(ElementHandle handle) const;

    std::vector<std::unique_ptr<GUIElement>> m_elements;
    // Elements created from inside processEvent() (e.g. a MenuBar action
    // adding a submenu creates its popup) are registered immediately but
    // appended to m_elements only after the event-propagation loop ends.
    // Appending during that loop would invalidate its reverse iterators.
    int m_eventDepth = 0;
    std::vector<std::unique_ptr<GUIElement>> m_pendingElements;
    void drainPendingElements();

    size_t m_pendingDeletionCount = 0;

    // RAII event scope: tracks nesting and drains pending elements when the
    // outermost processEvent() returns (including early returns).
    struct EventScope {
        explicit EventScope(GUIManager& manager) : m_manager(manager) { ++m_manager.m_eventDepth; }
        ~EventScope() {
            if (--m_manager.m_eventDepth == 0) m_manager.drainPendingElements();
        }
        EventScope(const EventScope&) = delete;
        EventScope& operator=(const EventScope&) = delete;
    private:
        GUIManager& m_manager;
    };

    // Modal focus scopes: each active modal saves the previously focused
    // handle and moves focus into its subtree. Scopes are popped/restored on
    // close/hide/detach/destroy and pruned by cleanup. Handles keep stale
    // entries harmless (no dangling pointers).
    struct ModalScope {
        ElementHandle modal;
        ElementHandle savedFocus;
    };
    std::vector<ModalScope> m_modalScopes;
    void notifyModalActivated(GUIElement* modal);
    void notifyModalClosed(GUIElement* modal);
    void notifyModalDestroyed(GUIElement* modal);
    void removeModalScope(GUIElement* modal, bool restoreFocus);
    void restoreModalFocus(ElementHandle saved);
    void pruneModalScopes();
    [[nodiscard]] bool hasModalScope(const GUIElement* modal) const;
    [[nodiscard]] GUIElement* firstFocusableDescendant(GUIElement* root) const;
    void collectFocusableDescendants(GUIElement* root, std::vector<GUIElement*>& out) const;
    [[nodiscard]] static bool isInSubtree(const GUIElement* element, const GUIElement* root);

    // Overlay views (non-owning cache over m_elements, see overlay_stack.hpp).
    // Ownership and Z-order stay in m_elements; this only accelerates the
    // overlay-side paths (overlay render pass, getActiveOverlay, focus).
    mutable OverlayStack m_overlayStack;
    std::unique_ptr<Cursor> cursor;
    // Lazily created context menu, owned by m_elements. Accessed only via
    // m_contextMenuHandle (auto-null after destroy) — never a stale raw*.
    ElementHandle m_contextMenuHandle;
    ContextMenu* m_contextMenuCache = nullptr;
    // Global MenuBar (resolved through its handle; auto-null after destroy).
    ElementHandle m_menuBarHandle;

    // Elements that registered hover callbacks (generational handles; dead
    // entries resolve to null and are pruned lazily by the dispatcher).
    std::vector<ElementHandle> m_pointerHoverElements;
    CursorShape m_hoveredCursorShape = CursorShape::Default;

    // Tooltip: single persistent panel, toggled with setVisible().
    // (Old code ping-ponged ownership between two unique_ptrs via move().)
    std::unique_ptr<Panel> m_tooltipPanel;
    Label* m_tooltipLabel = nullptr;
    GUIElement* tooltipElement = nullptr;  // non-owning view of m_tooltipPanel

    // Point 1 core: central dispatcher (hit-test / capture / context gesture)
    // and the focus policy manager (handles + FocusScope). Both are declared
    // before the elements so they outlive them during teardown.
    EventDispatcher m_dispatcher;
    FocusManager m_focusManager;

    // MousePositionService storage (see updateMousePosition).
    int m_mouseX = 0;
    int m_mouseY = 0;

    SDL_Renderer* m_renderer;
    FontManager m_fontManager;
    TextureManager m_textureManager;
    std::unique_ptr<TimerManager> timerManager;
    std::unique_ptr<AnimationManager> animation_manager;

    Theme m_theme;
    // After m_theme: constructed with a Theme& to it. ~GUIManager clears
    // m_elements in its body, so every ~GUIElement still finds this alive.
    StyleRegistry m_styleRegistry;

    void collectFocusableElements(std::vector<GUIElement*>& out) const;
    // Rebuild overlay views when dirty (add/detach/cleanup/dynamic flip).
    void ensureOverlayCache() const;
    
    // === Resize handling ===
    int m_windowWidth = 0;
    int m_windowHeight = 0;
    ResizeCallback m_resizeCallback;
    bool m_isDestroying = false;
};

template<typename T>
class ElementRef {
public:
    ElementRef() = default;
    ElementRef(GUIManager& manager, T* ptr)
        : m_manager(&manager)
        , m_handle(manager.getHandle(ptr))
        , m_raw(ptr) {}

    // Resolves through the generational slot: null after destroy, even if
    // the address was reused by a different element (no ABA).
    T* get() const {
        if (!m_manager || !m_handle.valid()) return nullptr;
        GUIElement* live = m_manager->resolve(m_handle);
        if (live != m_raw) return nullptr;
        return static_cast<T*>(live);
    }

    T* operator->() const { return get(); }
    T& operator*() const { return *get(); }
    explicit operator bool() const { return get() != nullptr; }

    bool operator==(std::nullptr_t) const { return get() == nullptr; }

    [[nodiscard]] ElementHandle handle() const { return m_handle; }

private:
    GUIManager* m_manager = nullptr;
    ElementHandle m_handle;
    GUIElement* m_raw = nullptr;
};

template<typename T>
ElementRef<T> GUIManager::makeRef(T* element) {
    return ElementRef<T>(*this, element);
}
