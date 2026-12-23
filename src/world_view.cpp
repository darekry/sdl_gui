#include "world_view.hpp"
#include "canvas2d.hpp"
#include "gui_manager.hpp"

#include <cmath>

namespace {

constexpr float kMinAllowedZoom = 0.01f;

} // namespace

WorldView::WorldView(GUIManager& manager, int x, int y, int width, int height)
    : Panel(manager, x, y, width, height)
    , m_worldWidth(width)
    , m_worldHeight(height) {
    // The world layer is drawn raw (SDL) underneath; all three panels stay
    // fully transparent so they never cover it — an opaque Panel background
    // here hid the whole map in the game.
    makeTransparent(this);
    auto viewport = std::make_unique<Panel>(manager, 0, 0, width, height);
    viewport->setClipChildren(true);
    makeTransparent(viewport.get());
    m_viewport = viewport.get();

    auto content = std::make_unique<Panel>(manager, 0, 0, width, height);
    makeTransparent(content.get());
    m_content = content.get();
    viewport->addChild(std::move(content));

    Panel::addChild(std::move(viewport));

    // Pointer gestures: pan by dragging the background, wheel zoom at cursor.
    setOnPointerDown([this](GUIElement*, const PointerEvent& e) {
        if (!m_panByDragEnabled) {
            return false;
        }
        if (e.button != PointerButton::Left && e.button != PointerButton::Middle) {
            return false;
        }
        if (m_dragging) {
            return true;
        }
        if (!isBackgroundTargetAt(e.windowX, e.windowY)) {
            return false; // child widget owns the click
        }
        m_dragging = true;
        m_dragButton = e.button;
        m_dragLastX = e.windowX;
        m_dragLastY = e.windowY;
        captureMouse(true, true);
        return true;
    });

    setOnPointerMove([this](GUIElement*, const PointerEvent& e) {
        if (!m_dragging) {
            return false;
        }
        if (!m_panByDragEnabled) {
            m_dragging = false;
            m_dragButton = PointerButton::None;
            if (hasMouseCapture()) {
                releaseMouse();
            }
            return false;
        }
        const int dx = e.windowX - m_dragLastX;
        const int dy = e.windowY - m_dragLastY;
        if (dx == 0 && dy == 0) {
            return true;
        }
        m_dragLastX = e.windowX;
        m_dragLastY = e.windowY;
        // Content follows the pointer: camera moves by -delta / zoom.
        panByScreen(-dx, -dy);
        return true;
    });

    setOnPointerUp([this](GUIElement*, const PointerEvent& e) {
        if (!m_dragging) {
            return false;
        }
        if (m_dragButton != PointerButton::None && e.button != m_dragButton) {
            return false;
        }
        m_dragging = false;
        m_dragButton = PointerButton::None;
        if (hasMouseCapture()) {
            releaseMouse();
        }
        return true;
    });

    setOnWheel([this](GUIElement*, const PointerEvent& e) {
        if (!m_wheelZoomEnabled || e.wheelY == 0.0f || !std::isfinite(e.wheelY)) {
            return false;
        }
        const float factor = std::pow(m_wheelZoomFactor, e.wheelY);
        zoomAt(e.localX, e.localY, factor);
        return true;
    });

    layoutChildren();
}

void WorldView::setWorldSize(int width, int height) {
    const float oldCamX = m_camX;
    const float oldCamY = m_camY;
    const float oldZoom = m_zoom;
    m_worldWidth = std::max(0, width);
    m_worldHeight = std::max(0, height);
    m_content->setSize(std::max(1, m_worldWidth), std::max(1, m_worldHeight));
    applyViewChange(oldCamX, oldCamY, oldZoom);
    markDirty();
}

void WorldView::setCamera(int x, int y) {
    const float oldCamX = m_camX;
    const float oldCamY = m_camY;
    const float oldZoom = m_zoom;
    m_camX = static_cast<float>(x);
    m_camY = static_cast<float>(y);
    applyViewChange(oldCamX, oldCamY, oldZoom);
}

void WorldView::panBy(int dx, int dy) {
    const float oldCamX = m_camX;
    const float oldCamY = m_camY;
    const float oldZoom = m_zoom;
    m_camX += static_cast<float>(dx);
    m_camY += static_cast<float>(dy);
    applyViewChange(oldCamX, oldCamY, oldZoom);
}

void WorldView::panByScreen(int dx, int dy) {
    const float zoom = m_zoom > 0.0f ? m_zoom : 1.0f;
    const float oldCamX = m_camX;
    const float oldCamY = m_camY;
    const float oldZoom = m_zoom;
    m_camX += static_cast<float>(dx) / zoom;
    m_camY += static_cast<float>(dy) / zoom;
    applyViewChange(oldCamX, oldCamY, oldZoom);
}

void WorldView::centerOn(int worldX, int worldY) {
    const float oldCamX = m_camX;
    const float oldCamY = m_camY;
    const float oldZoom = m_zoom;
    const bool unitZoom = ViewTransform::sameValue(m_zoom, 1.0f);
    const float halfW = unitZoom
        ? static_cast<float>(m_width / 2)
        : static_cast<float>(m_width) * 0.5f / m_zoom;
    const float halfH = unitZoom
        ? static_cast<float>(m_height / 2)
        : static_cast<float>(m_height) * 0.5f / m_zoom;
    m_camX = static_cast<float>(worldX) - halfW;
    m_camY = static_cast<float>(worldY) - halfH;
    applyViewChange(oldCamX, oldCamY, oldZoom);
}

int WorldView::getCamX() const {
    return static_cast<int>(std::lround(m_camX));
}

int WorldView::getCamY() const {
    return static_cast<int>(std::lround(m_camY));
}

void WorldView::setZoom(float zoom) {
    if (!std::isfinite(zoom)) {
        return;
    }
    const float oldCamX = m_camX;
    const float oldCamY = m_camY;
    const float oldZoom = m_zoom;
    m_zoom = clampZoom(zoom);
    applyViewChange(oldCamX, oldCamY, oldZoom);
}

void WorldView::setZoomLimits(float minZoom, float maxZoom) {
    if (!std::isfinite(minZoom) || minZoom <= 0.0f) {
        minZoom = kMinAllowedZoom;
    }
    if (!std::isfinite(maxZoom)) {
        maxZoom = std::max(minZoom, m_maxZoom);
    }
    if (maxZoom < minZoom) {
        maxZoom = minZoom;
    }
    const float oldCamX = m_camX;
    const float oldCamY = m_camY;
    const float oldZoom = m_zoom;
    m_minZoom = minZoom;
    m_maxZoom = maxZoom;
    m_zoom = clampZoom(m_zoom);
    applyViewChange(oldCamX, oldCamY, oldZoom);
}

void WorldView::zoomBy(float factor) {
    zoomAt(m_width / 2, m_height / 2, factor);
}

void WorldView::zoomAt(int viewportX, int viewportY, float factor) {
    if (!std::isfinite(factor) || factor <= 0.0f) {
        return;
    }
    const float oldCamX = m_camX;
    const float oldCamY = m_camY;
    const float oldZoom = m_zoom;
    const float newZoom = clampZoom(oldZoom * factor);
    if (ViewTransform::sameValue(newZoom, oldZoom)) {
        return;
    }
    const float sx = static_cast<float>(viewportX);
    const float sy = static_cast<float>(viewportY);
    const float worldX = sx / oldZoom + m_camX;
    const float worldY = sy / oldZoom + m_camY;
    m_zoom = newZoom;
    m_camX = worldX - sx / newZoom;
    m_camY = worldY - sy / newZoom;
    applyViewChange(oldCamX, oldCamY, oldZoom);
}

ViewTransform WorldView::getViewTransform() const {
    const float zoom = clampZoom(m_zoom);
    const float scale = zoom > 0.0f ? zoom : 1.0f;
    return ViewTransform{scale, -m_camX * scale, -m_camY * scale};
}

void WorldView::setOnCameraChanged(CameraChangedCallback callback) {
    m_onCameraChanged = std::move(callback);
}

void WorldView::setPanByDragEnabled(bool enabled) {
    if (m_panByDragEnabled == enabled) {
        return;
    }
    m_panByDragEnabled = enabled;
    if (!enabled && m_dragging) {
        m_dragging = false;
        m_dragButton = PointerButton::None;
        if (hasMouseCapture()) {
            releaseMouse();
        }
    }
}

void WorldView::setWheelZoomEnabled(bool enabled) {
    m_wheelZoomEnabled = enabled;
}

void WorldView::setWheelZoomFactor(float factor) {
    if (!std::isfinite(factor) || factor <= 0.0f) {
        return;
    }
    m_wheelZoomFactor = factor;
}

void WorldView::onMouseCaptureLost() {
    m_dragging = false;
    m_dragButton = PointerButton::None;
}

GUIElement* WorldView::addWorldChild(std::unique_ptr<GUIElement> child) {
    return m_content->addChild(std::move(child));
}

Canvas2D* WorldView::configureCanvasContent(Canvas2D* canvas) {
    if (!canvas) {
        return nullptr;
    }
    makeCanvasTransparent(canvas);
    canvas->setPosition(0, 0);
    canvas->setSize(m_width, m_height);
    canvas->setViewTransform(getViewTransform());
    return canvas;
}

Canvas2D* WorldView::addCanvasContent(std::unique_ptr<Canvas2D> canvas) {
    if (!canvas) {
        return m_canvasContent;
    }
    if (m_canvasContent) {
        return m_canvasContent;
    }
    Canvas2D* raw = canvas.get();
    m_viewport->addChild(std::move(canvas));
    m_canvasContent = raw;
    configureCanvasContent(raw);
    syncCanvasContent();
    return raw;
}

Canvas2D* WorldView::createCanvasContent() {
    if (m_canvasContent) {
        return m_canvasContent;
    }
    auto canvas = std::make_unique<Canvas2D>(getManager(), 0, 0, m_width, m_height);
    return addCanvasContent(std::move(canvas));
}

void WorldView::syncCanvasContent() {
    if (m_canvasContent) {
        m_canvasContent->setViewTransform(getViewTransform());
    }
}

bool WorldView::isBackgroundTargetAt(int windowX, int windowY) const {
    GUIElement* hit = getManager().findElementAt(windowX, windowY);
    if (!hit) {
        return false;
    }
    return hit == this || hit == m_viewport || hit == m_content ||
           (m_canvasContent && hit == m_canvasContent);
}

SDL_Point WorldView::worldToScreen(int worldX, int worldY) const {
    const ViewTransform view = getViewTransform();
    const SDL_FPoint p = view.worldToScreen(
        SDL_FPoint{static_cast<float>(worldX), static_cast<float>(worldY)});
    return {static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y))};
}

SDL_Point WorldView::screenToWorld(int screenX, int screenY) const {
    const ViewTransform view = getViewTransform();
    const SDL_FPoint p = view.screenToWorld(
        SDL_FPoint{static_cast<float>(screenX), static_cast<float>(screenY)});
    return {static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y))};
}

void WorldView::layoutChildren() {
    const float oldCamX = m_camX;
    const float oldCamY = m_camY;
    const float oldZoom = m_zoom;

    // Viewport fills the whole widget (no sliders — camera is programmatic).
    m_viewport->setPosition(0, 0);
    m_viewport->setSize(m_width, m_height);
    if (m_canvasContent) {
        m_canvasContent->setPosition(0, 0);
        m_canvasContent->setSize(m_width, m_height);
    }
    clampCamera();
    applyCamera();
    if (!ViewTransform::sameValue(m_camX, oldCamX) ||
        !ViewTransform::sameValue(m_camY, oldCamY) ||
        !ViewTransform::sameValue(m_zoom, oldZoom)) {
        notifyCameraChanged();
    }
}

float WorldView::clampZoom(float zoom) const {
    if (!std::isfinite(zoom)) {
        return m_minZoom;
    }
    return std::clamp(zoom, m_minZoom, m_maxZoom);
}

void WorldView::clampCamera() {
    const float zoom = m_zoom > 0.0f ? m_zoom : 1.0f;
    const float maxX = std::max(0.0f,
        static_cast<float>(m_worldWidth) - static_cast<float>(m_width) / zoom);
    const float maxY = std::max(0.0f,
        static_cast<float>(m_worldHeight) - static_cast<float>(m_height) / zoom);
    m_camX = std::clamp(m_camX, 0.0f, maxX);
    m_camY = std::clamp(m_camY, 0.0f, maxY);
}

void WorldView::applyCamera() {
    // Legacy world children are not scaled: content stays a 1:1 shift.
    m_content->setPosition(-static_cast<int>(std::lround(m_camX)),
                           -static_cast<int>(std::lround(m_camY)));
    syncCanvasContent();
}

void WorldView::applyViewChange(float oldCamX, float oldCamY, float oldZoom) {
    clampCamera();
    applyCamera();
    if (!ViewTransform::sameValue(m_camX, oldCamX) ||
        !ViewTransform::sameValue(m_camY, oldCamY) ||
        !ViewTransform::sameValue(m_zoom, oldZoom)) {
        notifyCameraChanged();
    }
}

void WorldView::notifyCameraChanged() {
    if (!m_onCameraChanged) {
        return;
    }
    if (m_cameraNotifyDepth > 0) {
        m_cameraNotifyPending = true;
        return;
    }
    m_cameraNotifyDepth = 1;
    struct DepthReset {
        int& depth;
        ~DepthReset() { depth = 0; }
    } reset{m_cameraNotifyDepth};
    do {
        m_cameraNotifyPending = false;
        CameraChangedCallback callback = m_onCameraChanged;
        if (!callback) {
            break;
        }
        callback(this);
    } while (m_cameraNotifyPending && m_onCameraChanged);
}

void WorldView::makeTransparent(GUIElement* element) {
    static constexpr ElementState kStates[] = {
        ElementState::Normal, ElementState::Hover, ElementState::Pressed,
        ElementState::Disabled};
    static constexpr SDL_Color kTransparent{0, 0, 0, 0};
    for (ElementState state : kStates) {
        element->setBackgroundColor(state, kTransparent);
    }
}

void WorldView::makeCanvasTransparent(Canvas2D* canvas) {
    static constexpr ElementState kStates[] = {
        ElementState::Normal, ElementState::Hover, ElementState::Pressed,
        ElementState::Disabled};
    static constexpr SDL_Color kTransparent{0, 0, 0, 0};
    for (ElementState state : kStates) {
        Style s;
        s.backgroundColor = kTransparent;
        s.borderColor = kTransparent;
        s.borderWidth = 0;
        s.borderRadius = 0;
        s.borderColorOuterTopLeft = kTransparent;
        s.borderColorOuterBottomRight = kTransparent;
        s.borderColorInnerTopLeft = kTransparent;
        s.borderColorInnerBottomRight = kTransparent;
        canvas->setStyle(state, s);
    }
}
