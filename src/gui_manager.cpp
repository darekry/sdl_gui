#include <SDL3/SDL.h>
#include "gui_manager.hpp"
#include "gui.hpp"
#include "timer_manager.hpp"
#include "panel.hpp"
#include "label.hpp"
#include "context_menu.hpp"
#include "menu_bar.hpp"

#include "constants.hpp"
#include "std.hpp"

static constexpr int DEFAULT_FONT_SIZE = 24;
static const SDL_Color TOOLTIP_BG_COLOR = {.r=255, .g=255, .b=225, .a=255};

static bool isDescendantOf(GUIElement* descendant, GUIElement* ancestor) {
    GUIElement* current = descendant->getParent();
    while (current) {
        if (current == ancestor) return true;
        current = current->getParent();
    }
    return false;
}

GUIManager::GUIManager(SDL_Renderer* renderer, Viewport viewport)
    : m_dispatcher(*this),
      m_focusManager(*this),
      m_renderer(renderer),
      m_textureManager(renderer),
      m_theme(Theme::createDefaultTheme()),
      m_styleRegistry(m_theme) {
    if (!viewport.valid()) {
        throw std::invalid_argument("GUIManager requires a NonZero Viewport (width and height must be > 0)");
    }
    m_windowWidth = viewport.width;
    m_windowHeight = viewport.height;
    timerManager = std::make_unique<TimerManager>();
    animation_manager = std::make_unique<AnimationManager>();

    Uint64 t0 = SDL_GetTicks();
    m_fontManager.loadDefaultFont(constants::kDefaultFontPath, DEFAULT_FONT_SIZE);
    LOG_INFO("GUIManager", "loadDefaultFont: {}ms", SDL_GetTicks() - t0);

    t0 = SDL_GetTicks();
    m_textureManager.createDefaultTexture(m_renderer, m_fontManager, "No Texture");
    LOG_INFO("GUIManager", "createDefaultTexture: {}ms", SDL_GetTicks() - t0);
}

GUIManager::~GUIManager() {
    // Destroy elements while the manager services (timer/animation managers)
    // are still alive: widget destructors stop their timers/animation entries.
    // Without this, member destruction order (services live before m_elements
    // in declaration order, so they die first) would crash such destructors.
    // The persistent tooltip panel is NOT in m_elements and is declared before
    // the TextureManager: reset it here too, so ~GUIElement can still release
    // its render-cache key (2026-11-22 weak cache).
    m_isDestroying = true;
    m_tooltipPanel.reset();
    m_tooltipLabel = nullptr;
    tooltipElement = nullptr;
    m_pendingElements.clear();
    m_elements.clear();
    cursor.reset();
}


GUIElement* GUIManager::addElement(std::unique_ptr<GUIElement> element) {
    if (element) {
        auto* raw_ptr = element.get();
        raw_ptr->m_isTopLevel = true;
        registerElement(raw_ptr);
        if (m_eventDepth > 0) {
            // Created from an event callback: defer the append so the
            // propagation loop's reverse iterators stay valid.
            m_pendingElements.push_back(std::move(element));
        } else {
            m_elements.push_back(std::move(element));
            m_overlayStack.markDirty();
        }
        // Viewport jest zawsze NonZero — kotwice aplikowane od razu, bez
        // czekania na pierwszy resize (koniec elementów na (0,0) po dodaniu).
        raw_ptr->updateLayout(m_windowWidth, m_windowHeight);
        // First top-level MenuBar becomes the global accelerator handler.
        if (raw_ptr->getComponentTypeId() == ComponentType::MenuBar && !getMenuBar()) {
            m_menuBarHandle = getHandle(raw_ptr);
        }
        // Modality starts as soon as an open modal becomes a top-level.
        if (raw_ptr->isModal()) {
            notifyModalActivated(raw_ptr);
        }
        return raw_ptr;
    }
    return nullptr;
}

void GUIManager::drainPendingElements() {
    if (m_pendingElements.empty()) return;
    const size_t firstNew = m_elements.size();
    for (auto& element : m_pendingElements) {
        m_elements.push_back(std::move(element));
    }
    m_pendingElements.clear();
    m_overlayStack.markDirty();
    // Elements created from a callback are queued before the caller can
    // anchor/configure them, and handleResize() only walks m_elements. Apply
    // the layout pass now that the event batch is over, so a screen created
    // inside processEvent() never renders at its constructor coordinates.
    for (size_t i = firstNew; i < m_elements.size(); ++i) {
        m_elements[i]->updateLayout(m_windowWidth, m_windowHeight);
    }
}

std::unique_ptr<GUIElement> GUIManager::detachElement(GUIElement* element) {
    if (!element) return nullptr;
    for (auto it = m_elements.begin(); it != m_elements.end(); ++it) {
        if (it->get() == element) {
            // A detached element will not be erased by cleanup(): clear its
            // mark and stop accounting for it, otherwise the counter would
            // stay > 0 forever and force a full recursive pass every frame.
            if ((*it)->isMarkedForDeletion()) {
                (*it)->m_isMarkedForDeletion = false;
                if (m_pendingDeletionCount > 0) --m_pendingDeletionCount;
            }
            removeModalScope(element, true);
            (*it)->m_isTopLevel = false;
            auto detached = std::move(*it);
            m_elements.erase(it);
            m_overlayStack.markDirty();
            return detached;
        }
    }
    return nullptr;
}

bool GUIManager::processEvent(const SDL_Event& event) {
    // Nested-event scope: drains elements created by callbacks after the
    // outermost dispatch returns (point 1 delegates routing to the dispatcher).
    EventScope eventScope(*this);
    return m_dispatcher.dispatch(event);
}

void GUIManager::updateMousePosition(const SDL_Event& event) {
    switch (event.type) {
        case SDL_EVENT_MOUSE_MOTION:
            m_mouseX = static_cast<int>(event.motion.x);
            m_mouseY = static_cast<int>(event.motion.y);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            m_mouseX = static_cast<int>(event.button.x);
            m_mouseY = static_cast<int>(event.button.y);
            break;
        default:
            break;
    }
}

void GUIManager::getMousePosition(int& x, int& y) const {
    x = m_mouseX;
    y = m_mouseY;
}

void GUIManager::update() {
    // Update timers and animations. Caches are weak: expired entries are
    // released by their holders (GUIElement/TextLease), never swept here.
    timerManager->update();
    animation_manager->update();
    flushLayout();
}

void GUIManager::render() {
    flushLayout();
    // Top-levels are rendered with the viewport as the parent clip through the
    // protected two-arg path: it does NOT restore the clip after each element,
    // so a steady-state cached frame performs zero clip toggles (and zero SDL
    // draw-call flushes) after the last branch that actually needed one.
    SDL_Rect viewport;
    if (!SDL_GetRenderViewport(m_renderer, &viewport) || viewport.w <= 0 || viewport.h <= 0) {
        viewport = SDL_Rect{0, 0, m_windowWidth, m_windowHeight};
    }
    for (const auto& element : m_elements) {
        if (!element->isOverlay() && !element->isMarkedForDeletion()) {
            element->render(m_renderer, viewport);
        }
    }

    // Overlays/tooltip/context menu/menu popups are separate top-levels and
    // must not inherit the clip left by the last normal element: one reset
    // before the overlay passes (and again before the cursor).
    SDL_SetRenderClipRect(m_renderer, nullptr);

    if (tooltipElement && !tooltipElement->isMarkedForDeletion()) {
        tooltipElement->render(m_renderer);
    }

    // Overlay pass over the cached views (O(K) overlayi, nie O(N) skan).
    // Pierwszy pass celowo nadal filtruje isOverlay() per element: status
    // może być dynamiczny (StringGrid::m_isEditing), a cache odświeża się
    // tylko w punktach invalidacji + notifyOverlayChanged().
    ensureOverlayCache();
    for (GUIElement* overlay : m_overlayStack.overlays()) {
        if (overlay && !overlay->isMarkedForDeletion()) {
            overlay->renderOverlay(m_renderer);
        }
    }

    // Render overlay for keyboard focus element (e.g., TextInput cursor/selection)
    // Only render if element is not hidden behind a modal overlay.
    // getKeyboardFocus() resolves the handle — a destroyed target yields
    // null instead of a dangling pointer, so no isMarkedForDeletion dance.
    if (GUIElement* focus = getKeyboardFocus()) {
        if (!focus->isMarkedForDeletion()) {
            auto* overlay = getActiveOverlay();
            if (!overlay || isDescendantOf(focus, overlay)) {
                focus->renderOverlay(m_renderer);
            }
        }
    }

    // Cursor is a separate top-level overlay: never inherit a clip left by the
    // focused widget's renderOverlay (TextInput/TextArea set/release their own).
    SDL_SetRenderClipRect(m_renderer, nullptr);
    if (cursor) {
        cursor->render(m_renderer);
    }

    // Czysty stan dla kodu rysującego po GUI (świat gry) i dla RenderClear
    // w kolejnej klatce: elementy zostawiają clip rodzica (viewport), a nie
    // disabled. Bez tego klatka z fokusem zostawiała włączony clip.
    SDL_SetRenderClipRect(m_renderer, nullptr);
}

void GUIManager::cleanup() {
    // Deferred style-delta releases land here, between event handling and
    // rendering — the one point where no composed-style reference can be
    // held. Runs even when nothing is marked for deletion: style setters
    // queue releases without marking elements (per-frame restyles).
    m_styleRegistry.collectGarbage();

    // Modal scopes whose dialog was marked/hidden/destroyed without close()
    // are released here (the common close path already popped them promptly).
    pruneModalScopes();

    // Fast path: nothing was marked since the last cleanup. Focus/capture
    // handles are generational, so stale entries from clearChildren()/detach()
    // resolve to null without a full-tree walk.
    if (m_pendingDeletionCount == 0) {
        return;
    }

    auto subtreeDead = [](GUIElement* element) {
        for (GUIElement* current = element; current; current = current->getParent()) {
            if (current->isMarkedForDeletion()) return true;
        }
        return false;
    };

    // Focus/capture are handles: if the target (or any ancestor) is marked,
    // drop the handle after the standard lost-notification. The target object
    // itself is still alive here, so notifying is safe. If the target was
    // already destroyed, resolve() returns null and we just reset.
    m_focusManager.dropIfDead(subtreeDead);
    if (GUIElement* capture = m_dispatcher.captureOwner()) {
        for (GUIElement* current = capture; current; current = current->getParent()) {
            if (current->isMarkedForDeletion()) {
                m_dispatcher.release();
                break;
            }
        }
    } else if (m_dispatcher.pointerCapture().active()) {
        // Owner destroyed before cleanup: drop the stale handle silently.
        m_dispatcher.release();
    }

    if (tooltipElement && tooltipElement->isMarkedForDeletion()) {
        hideTooltip();
    }

    for (const auto& element : m_elements) {
        element->cleanup();
    }

    // Erasing destroys subtrees; each element's destructor unregisters its
    // slot (bumping the generation), so focus/capture/menu handles pointing
    // into removed subtrees go stale automatically.
    auto new_end = std::remove_if(m_elements.begin(), m_elements.end(),
                                  [](const std::unique_ptr<GUIElement>& element) {
        return element->isMarkedForDeletion();
    });

    std::size_t prefix_distance = static_cast<std::size_t>(std::distance(m_elements.begin(), new_end));
    if (prefix_distance < m_elements.size())
    {
        LOG_DEBUG("GUIManager::cleanup() - erasing {} elements from vector", m_elements.size() - prefix_distance);
        m_elements.erase(new_end, m_elements.end());
        m_overlayStack.markDirty();
    }

    // Post-erase: never notify — the object may be gone. Just reset stale
    // handles and refresh the context-menu cache.
    m_focusManager.prune();
    if (m_dispatcher.pointerCapture().active() && !m_dispatcher.captureOwner()) {
        m_dispatcher.release();
    }
    m_contextMenuCache = static_cast<ContextMenu*>(resolve(m_contextMenuHandle));
    if (!m_contextMenuCache) m_contextMenuHandle.reset();

    // Every pending mark was either erased above or belonged to a subtree
    // destroyed earlier (clearChildren / detached element). The one full pass
    // consumed them all, so the next frame takes the early return.
    m_pendingDeletionCount = 0;
}

void GUIManager::showTooltip(GUIElement* target, const std::string& text) {
    if (!target) return;

    const int fontSize = constants::kTooltipFontSize;
    const int padding = constants::kTooltipPadding;

    auto targetPos = target->getAbsolutePosition();
    int posX = targetPos.x;
    int posY = targetPos.y + target->getHeight();

    if (!m_tooltipPanel) {
        // Persistent panel: created once, toggled with setVisible().
        // Registration happens in the Label ctor + addChild; the panel
        // itself is registered explicitly (never reparented, never moved).
        m_tooltipPanel = std::make_unique<Panel>(*this, posX, posY, 0, 0);
        m_tooltipPanel->setBackgroundColor(ElementState::Normal, TOOLTIP_BG_COLOR);
        m_tooltipPanel->setBorder(ElementState::Normal, {0, 0, 0, 255}, 1);

        auto label = std::make_unique<Label>(*this, padding, padding, "", fontSize);
        m_tooltipLabel = label.get();
        m_tooltipPanel->addChild(std::move(label));
        tooltipElement = m_tooltipPanel.get();
    }

    m_tooltipLabel->setText(text);
    int panelWidth = m_tooltipLabel->getWidth() + (2 * padding);
    int panelHeight = m_tooltipLabel->getHeight() + (2 * padding);

    m_tooltipPanel->setPosition(posX, posY);
    m_tooltipPanel->setSize(panelWidth, panelHeight);

    m_tooltipPanel->setVisible(true);
}

void GUIManager::hideTooltip() {
    if (m_tooltipPanel) {
        m_tooltipPanel->setVisible(false);
    }
}

void GUIManager::showContextMenu(const std::vector<ContextMenuItem>& items, float x, float y) {
    ContextMenu* menu = getContextMenu();
    if (!menu) {
        auto fresh = std::make_unique<ContextMenu>(*this);
        menu = fresh.get();
        if (addElement(std::move(fresh)) == nullptr) return;
        m_contextMenuHandle = getHandle(menu);
        m_contextMenuCache = menu;
    }

    menu->clearItems();
    for (const auto& item : items) {
        if (item.separator) {
            menu->addSeparator();
        } else {
            menu->addItem(item.text, item.action, item.enabled);
        }
    }
    menu->showAt(static_cast<int>(x), static_cast<int>(y));
}

void GUIManager::closeContextMenu() {
    if (ContextMenu* menu = getContextMenu()) {
        menu->hide();
    }
}

bool GUIManager::isContextMenuVisible() const {
    if (const GUIElement* menu = resolveSlot(m_contextMenuHandle)) {
        return menu->isVisible();
    }
    return false;
}

ContextMenu* GUIManager::getContextMenu() {
    m_contextMenuCache = static_cast<ContextMenu*>(resolve(m_contextMenuHandle));
    if (!m_contextMenuCache) m_contextMenuHandle.reset();
    return m_contextMenuCache;
}


TimerManager* GUIManager::getTimerManager() {
    return timerManager.get();
}

uint32_t GUIManager::after(uint32_t delayMs, std::function<void()> callback) {
    return timerManager->addTimer(nullptr, delayMs, true,
                                  [cb = std::move(callback)](GUIElement*) { cb(); });
}

uint32_t GUIManager::every(uint32_t intervalMs, std::function<void()> callback) {
    return timerManager->addTimer(nullptr, intervalMs, false,
                                  [cb = std::move(callback)](GUIElement*) { cb(); });
}

void GUIManager::cancelTimer(uint32_t timerId) {
    timerManager->removeTimer(timerId);
}

void GUIManager::setTheme(Theme theme) {
    m_theme = std::move(theme);
    for (const auto& element : m_elements) {
        element->markDirtyRecursively();
    }
}

Theme& GUIManager::getTheme() {
    return m_theme;
}

void GUIManager::setMenuBar(MenuBar* menuBar) {
    m_menuBarHandle = menuBar ? getHandle(menuBar) : ElementHandle{};
}

MenuBar* GUIManager::getMenuBar() const {
    return static_cast<MenuBar*>(resolve(m_menuBarHandle));
}

void GUIManager::captureMouse(GUIElement* element) {
    m_dispatcher.capture(element);
}

void GUIManager::captureMouse(GUIElement* element, bool moveOutside, bool autoReleaseOnUp) {
    m_dispatcher.capture(element, moveOutside, autoReleaseOnUp);
}

void GUIManager::releaseMouse() {
    m_dispatcher.release();
}

GUIElement* GUIManager::getMouseCapture() const {
    return m_dispatcher.captureOwner();
}

void GUIManager::setKeyboardFocus(GUIElement* element) {
    m_focusManager.setMechanical(element);
}

bool GUIManager::requestFocus(GUIElement* element) {
    return m_focusManager.request(element);
}

GUIElement* GUIManager::getKeyboardFocus() const {
    return m_focusManager.get();
}

bool GUIManager::isFocusInside(const GUIElement* element) const {
    return m_focusManager.isInside(element);
}

void GUIManager::pushFocusScope() {
    m_focusManager.pushScope();
}

void GUIManager::popFocusScope(bool restore) {
    m_focusManager.popScope(restore);
}

AnimationManager* GUIManager::getAnimationManager() {
    return animation_manager.get();
}

void GUIManager::setCursor(std::unique_ptr<Cursor> new_cursor) {
    cursor = std::move(new_cursor);
    if (cursor) {
        registerElement(cursor.get());
    }
}

void GUIManager::registerPointerHoverElement(GUIElement* element) {
    if (!element) return;
    const ElementHandle handle = getHandle(element);
    if (!handle.valid()) return;
    for (const ElementHandle& existing : m_pointerHoverElements) {
        if (existing == handle) return;
    }
    m_pointerHoverElements.push_back(handle);
}

void GUIManager::unregisterPointerHoverElement(GUIElement* element) {
    if (!element) return;
    const ElementHandle handle = getHandle(element);
    if (!handle.valid()) return;
    auto it = std::remove(m_pointerHoverElements.begin(), m_pointerHoverElements.end(), handle);
    m_pointerHoverElements.erase(it, m_pointerHoverElements.end());
}

CursorShape GUIManager::getCursorShapeAt(int x, int y) const {
    GUIElement* hit = nullptr;
    GUIElement* modal = getActiveModal();
    if (modal) {
        hit = modal->findElementAt(x, y);
    } else {
        for (auto it = m_elements.rbegin(); it != m_elements.rend(); ++it) {
            if (auto* element = (*it)->findElementAt(x, y)) {
                hit = element;
                break;
            }
        }
    }
    for (GUIElement* current = hit; current; current = current->getParent()) {
        if (modal && !isInSubtree(current, modal)) break;
        if (!current->isPointerInputEligible() || !current->contains(x, y)) continue;
        const CursorShape shape = current->getCursorShape();
        if (shape != CursorShape::Default) return shape;
    }
    return CursorShape::Default;
}

GUIElement* GUIManager::findElementAt(int x, int y) {
    for (auto it = m_elements.rbegin(); it != m_elements.rend(); ++it) {
        if (auto* element = (*it)->findElementAt(x, y)) {
            return element;
        }
    }
    return nullptr;
}

bool GUIManager::isElementAlive(GUIElement* element) const {
    if (!element) return false;
    auto it = m_ptrToSlot.find(element);
    if (it == m_ptrToSlot.end()) return false;
    uint32_t idx = it->second;
    return idx < m_slots.size() && m_slots[idx].alive && m_slots[idx].ptr == element;
}

ElementHandle GUIManager::registerSlot(GUIElement* element) const {
    if (!element) return {};
    if (auto it = m_ptrToSlot.find(element); it != m_ptrToSlot.end()) {
        uint32_t idx = it->second;
        if (idx < m_slots.size() && m_slots[idx].alive && m_slots[idx].ptr == element) {
            return {idx, m_slots[idx].generation};
        }
    }
    uint32_t idx;
    if (!m_freeSlots.empty()) {
        idx = m_freeSlots.back();
        m_freeSlots.pop_back();
    } else {
        idx = static_cast<uint32_t>(m_slots.size());
        m_slots.push_back({});
    }
    m_slots[idx].ptr = element;
    m_slots[idx].alive = true;
    // Generation was bumped on unregister; first use keeps the initial 1.
    m_ptrToSlot[element] = idx;
    return {idx, m_slots[idx].generation};
}

GUIElement* GUIManager::resolveSlot(ElementHandle handle) const {
    if (!handle.valid() || handle.index >= m_slots.size()) return nullptr;
    const LifetimeSlot& slot = m_slots[handle.index];
    if (!slot.alive || slot.generation != handle.generation) return nullptr;
    return slot.ptr;
}

void GUIManager::registerElement(GUIElement* element) {
    if (!element) return;
    ElementHandle h = registerSlot(element);
    element->setLifetimeHandle(h);
    LOG_DEBUG("GUIManager::registerElement() - registered {}, total = {}", static_cast<const void*>(element), m_ptrToSlot.size());
}

void GUIManager::unregisterElement(GUIElement* element) {
    if (!element) return;
    auto it = m_ptrToSlot.find(element);
    if (it == m_ptrToSlot.end()) return;
    uint32_t idx = it->second;
    m_ptrToSlot.erase(it);
    if (idx < m_slots.size()) {
        m_slots[idx].ptr = nullptr;
        m_slots[idx].alive = false;
        if (++m_slots[idx].generation == 0) ++m_slots[idx].generation;
        if (m_slots[idx].generation == ElementHandle::kInvalidIndex) ++m_slots[idx].generation;
        m_freeSlots.push_back(idx);
    }
    LOG_DEBUG("GUIManager::unregisterElement() - unregistered {}, total = {}", static_cast<const void*>(element), m_ptrToSlot.size());
}

ElementHandle GUIManager::getHandle(const GUIElement* element) const {
    if (!element) return {};
    auto it = m_ptrToSlot.find(element);
    if (it == m_ptrToSlot.end()) return {};
    uint32_t idx = it->second;
    if (idx >= m_slots.size() || !m_slots[idx].alive) return {};
    return {idx, m_slots[idx].generation};
}

GUIElement* GUIManager::resolve(ElementHandle handle) const {
    return resolveSlot(handle);
}

bool GUIManager::isHandleAlive(ElementHandle handle) const {
    return resolveSlot(handle) != nullptr;
}

// === Resize handling ===

void GUIManager::handleResize(int width, int height) {
    // Zachowaj niezmiennik NonZero (0 przychodzi np. przy minimalizacji okna).
    if (width <= 0 || height <= 0) {
        return;
    }
    m_windowWidth = width;
    m_windowHeight = height;

    // Propagacja do WSZYSTKICH top-level (nie tylko z anchorami): rodzic bez
    // anchora też musi przekazać resize dzieciom z anchorami.
    for (const auto& element : m_elements) {
        element->updateLayout(width, height);
    }

    // Call custom resize callback if set
    if (m_resizeCallback) {
        m_resizeCallback(width, height);
    }
}

void GUIManager::setResizeCallback(ResizeCallback callback) {
    m_resizeCallback = callback;
}

void GUIManager::notifyLayoutDirty(GUIElement* topLevel) {
    if (!topLevel) return;
    const ElementHandle handle = topLevel->lifetimeHandle();
    if (!handle.valid()) return;
    for (const ElementHandle& pending : m_dirtyLayoutTopLevels) {
        if (pending == handle) return;
    }
    m_dirtyLayoutTopLevels.push_back(handle);
}

void GUIManager::flushLayout() {
    if (m_layoutFlushDepth > 0) {
        return;
    }
    if (m_dirtyLayoutTopLevels.empty()) {
        return;
    }
    constexpr int kMaxLayoutPasses = 8;
    m_layoutFlushDepth = 1;
    for (int pass = 0; pass < kMaxLayoutPasses && !m_dirtyLayoutTopLevels.empty(); ++pass) {
        std::vector<ElementHandle> batch;
        batch.swap(m_dirtyLayoutTopLevels);
        for (const ElementHandle& handle : batch) {
            GUIElement* top = resolveSlot(handle);
            if (!top || !top->m_isTopLevel || top->isMarkedForDeletion()) {
                continue;
            }
            top->clearLayoutDirtyRecursive();
            top->updateLayout(m_windowWidth, m_windowHeight);
        }
    }
    if (!m_dirtyLayoutTopLevels.empty()) {
        // Layout managers oscillated past the pass cap: drop pending flags so
        // update()/render() always terminate and the next frame starts clean.
        for (const ElementHandle& handle : m_dirtyLayoutTopLevels) {
            if (GUIElement* top = resolveSlot(handle)) {
                top->clearLayoutDirtyRecursive();
            }
        }
        m_dirtyLayoutTopLevels.clear();
    }
    m_layoutFlushDepth = 0;
}

void GUIManager::relayoutNow() {
    if (m_layoutFlushDepth > 0) {
        return;
    }
    m_layoutFlushDepth = 1;
    for (const auto& element : m_elements) {
        element->updateLayout(m_windowWidth, m_windowHeight);
    }
    for (const auto& element : m_pendingElements) {
        element->updateLayout(m_windowWidth, m_windowHeight);
    }
    for (const auto& element : m_elements) {
        element->clearLayoutDirtyRecursive();
    }
    for (const auto& element : m_pendingElements) {
        element->clearLayoutDirtyRecursive();
    }
    m_dirtyLayoutTopLevels.clear();
    m_layoutFlushDepth = 0;
}

void GUIManager::getWindowSize(int& width, int& height) const {
    width = m_windowWidth;
    height = m_windowHeight;
}

bool GUIManager::isInSubtree(const GUIElement* element, const GUIElement* root) {
    if (!element || !root) return false;
    for (const GUIElement* current = element; current; current = current->getParent()) {
        if (current == root) return true;
    }
    return false;
}

void GUIManager::collectFocusableElements(std::vector<GUIElement*>& out) const {
    if (GUIElement* activeModal = getActiveModal()) {
        // Non-modal overlays do not trap focus; an active modal traps Tab
        // inside its subtree (descendants only, so the dialog root is not an
        // extra stop between the last and first control).
        collectFocusableDescendants(activeModal, out);
        return;
    }

    std::function<void(GUIElement*)> collect = [&](GUIElement* element) {
        // Ancestors are checked too: a child of a hidden parent must not be
        // focusable (isVisible() only reports the element itself).
        if (!element->isEffectivelyVisible()) return;
        if (element->canGetKeyboardFocus()) {
            out.push_back(element);
        }
        for (const auto& child : element->getChildren()) {
            collect(child.get());
        }
    };

    for (const auto& element : m_elements) {
        if (!element->isOverlay()) {
            collect(element.get());
        }
    }
}

void GUIManager::collectFocusableDescendants(GUIElement* root,
                                             std::vector<GUIElement*>& out) const {
    if (!root) return;
    for (const auto& child : root->getChildren()) {
        GUIElement* element = child.get();
        if (!element->isEffectivelyVisible() || !element->isEnabled() ||
            element->isMarkedForDeletion()) {
            continue;
        }
        if (element->canGetKeyboardFocus()) {
            out.push_back(element);
        }
        collectFocusableDescendants(element, out);
    }
}

GUIElement* GUIManager::firstFocusableDescendant(GUIElement* root) const {
    if (!root) return nullptr;
    for (const auto& child : root->getChildren()) {
        GUIElement* element = child.get();
        if (!element->isEffectivelyVisible() || !element->isEnabled() ||
            element->isMarkedForDeletion()) {
            continue;
        }
        if (element->canGetKeyboardFocus()) {
            return element;
        }
        if (GUIElement* nested = firstFocusableDescendant(element)) {
            return nested;
        }
    }
    return nullptr;
}

bool GUIManager::hasModalScope(const GUIElement* modal) const {
    if (!modal) return false;
    for (const ModalScope& scope : m_modalScopes) {
        if (resolve(scope.modal) == modal) return true;
    }
    return false;
}

void GUIManager::restoreModalFocus(ElementHandle saved) {
    GUIElement* target = resolve(saved);
    if (target && !target->isMarkedForDeletion() &&
        target->isEnabled() && target->isEffectivelyVisible() &&
        target->canGetKeyboardFocus()) {
        m_focusManager.request(target);
    } else {
        m_focusManager.setMechanical(nullptr);
    }
}

void GUIManager::removeModalScope(GUIElement* modal, bool restoreFocus) {
    if (!modal) return;
    const ElementHandle handle = getHandle(modal);
    for (size_t i = m_modalScopes.size(); i-- > 0;) {
        const bool matches = (handle.valid() && m_modalScopes[i].modal == handle) ||
                             resolve(m_modalScopes[i].modal) == modal;
        if (!matches) continue;
        const ElementHandle saved = m_modalScopes[i].savedFocus;
        const bool wasTop = (i + 1 == m_modalScopes.size());
        m_modalScopes.erase(m_modalScopes.begin() + static_cast<std::ptrdiff_t>(i));
        if (restoreFocus && wasTop) {
            restoreModalFocus(saved);
        }
        return;
    }
}

void GUIManager::notifyModalActivated(GUIElement* modal) {
    if (!modal || !modal->m_isTopLevel || !modal->isModal()) return;
    if (hasModalScope(modal)) return;

    m_modalScopes.push_back(ModalScope{getHandle(modal), m_focusManager.handle()});
    m_hoveredCursorShape = CursorShape::Default;

    // A background capture must not keep receiving blocked input.
    if (GUIElement* capture = m_dispatcher.captureOwner()) {
        if (!isInSubtree(capture, modal)) {
            m_dispatcher.release();
        }
    }

    // Drop background hover state without firing pointer callbacks.
    for (const auto& element : m_elements) {
        GUIElement* top = element.get();
        if (top && top != modal && !isInSubtree(top, modal)) {
            top->clearHoverStateSilently();
        }
    }

    GUIElement* target = firstFocusableDescendant(modal);
    if (!target) {
        target = modal;
    }
    if (!m_focusManager.request(target)) {
        m_focusManager.setMechanical(nullptr);
    }
}

void GUIManager::notifyModalClosed(GUIElement* modal) {
    removeModalScope(modal, true);
}

void GUIManager::notifyModalDestroyed(GUIElement* modal) {
    if (m_isDestroying) return;
    removeModalScope(modal, true);
}

void GUIManager::pruneModalScopes() {
    if (m_modalScopes.empty()) return;
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t i = m_modalScopes.size(); i-- > 0;) {
            GUIElement* modal = resolve(m_modalScopes[i].modal);
            if (modal && modal->isModal()) continue;
            const ElementHandle saved = m_modalScopes[i].savedFocus;
            const bool wasTop = (i + 1 == m_modalScopes.size());
            m_modalScopes.erase(m_modalScopes.begin() + static_cast<std::ptrdiff_t>(i));
            if (wasTop) {
                restoreModalFocus(saved);
            }
            changed = true;
            break;
        }
    }
}

GUIElement* GUIManager::getActiveOverlay() const {
    ensureOverlayCache();
    return m_overlayStack.topActive();
}

GUIElement* GUIManager::getActiveModal() const {
    ensureOverlayCache();
    return m_overlayStack.topModal();
}

void GUIManager::ensureOverlayCache() const {
    if (m_overlayStack.isDirty()) {
        m_overlayStack.rebuild(m_elements);
    }
}

void GUIManager::focusNextElement(bool forward) {
    std::vector<GUIElement*> focusable;
    collectFocusableElements(focusable);
    if (focusable.empty()) {
        if (GUIElement* modal = getActiveModal()) {
            if (!isInSubtree(getKeyboardFocus(), modal)) {
                requestFocus(modal);
            }
        }
        return;
    }

    auto it = std::find(focusable.begin(), focusable.end(), getKeyboardFocus());
    size_t index;
    if (it == focusable.end()) {
        index = forward ? 0 : focusable.size() - 1;
    } else {
        size_t pos = static_cast<size_t>(std::distance(focusable.begin(), it));
        if (forward) {
            index = (pos + 1) % focusable.size();
        } else {
            index = (pos == 0) ? focusable.size() - 1 : pos - 1;
        }
    }
    requestFocus(focusable[index]);
}
