#pragma once
#include "panel.hpp"
#include "view_transform.hpp"

#include <functional>

class Canvas2D;

// WorldView — camera viewport for 2D world content (pan + zoom).
//
// Children live in WORLD coordinates: add them via addWorldChild() (or into
// getContent()). The view shows a window of size (m_width, m_height) into a
// world of size (m_worldWidth, m_worldHeight); the camera top-left is the
// world point mapped to viewport (0,0), and zoom scales world -> screen:
//
//     screen = (world - camera) * zoom
//
// `worldToScreen`/`screenToWorld` use zoom + camera (at zoom == 1 this is the
// historical screen = world - camera). Rendering is clipped to the viewport.
//
// Legacy addWorldChild() widgets remain 1:1 camera-shifted at zoom == 1 (the
// content panel is simply translated by -camera, like ScrollArea); at
// zoom != 1 they are NOT scaled. Use Canvas2D content (createCanvasContent /
// addCanvasContent) for full zoomed rendering: its ViewTransform maps world
// coordinates exactly like worldToScreen().
//
// Built-in gestures (pointer callbacks + capture):
//  - LMB or MMB drag on the world background pans 1:1 in screen space
//    (camera changes by -delta/zoom). Clicks on world children are left to
//    the child widget.
//  - Mouse wheel zooms around the local cursor position (wheelY notches,
//    factor = wheelZoomFactor ^ wheelY; positive wheel zooms in).
// Both gestures can be disabled with setPanByDragEnabled/setWheelZoomEnabled.
// Keyboard panning is intentionally not built in (callers drive panBy).
class WorldView : public Panel {
public:
    WorldView(GUIManager& manager, int x, int y, int width, int height);

    void setWorldSize(int width, int height);
    [[nodiscard]] int getWorldWidth() const { return m_worldWidth; }
    [[nodiscard]] int getWorldHeight() const { return m_worldHeight; }

    // Camera top-left in world units. Internally stored as float for exact
    // zoom-anchor preservation; integer getters round consistently.
    void setCamera(int x, int y);
    void panBy(int dx, int dy);
    // Camera shift in SCREEN pixels: camera += (dx / zoom, dy / zoom).
    void panByScreen(int dx, int dy);
    void centerOn(int worldX, int worldY);
    [[nodiscard]] int getCamX() const;
    [[nodiscard]] int getCamY() const;

    // Zoom (default limits 0.25 .. 8.0, always clamped).
    void setZoom(float zoom);
    [[nodiscard]] float getZoom() const { return m_zoom; }
    void setZoomLimits(float minZoom, float maxZoom);
    [[nodiscard]] float getMinZoom() const { return m_minZoom; }
    [[nodiscard]] float getMaxZoom() const { return m_maxZoom; }
    void zoomBy(float factor);
    void zoomAt(int viewportX, int viewportY, float factor);

    [[nodiscard]] ViewTransform getViewTransform() const;

    GUIElement* addWorldChild(std::unique_ptr<GUIElement> child);
    [[nodiscard]] GUIElement* getContent() const { return m_content; }

    // Canvas2D content convenience: adds a viewport-sized transparent canvas
    // (child of the clipped viewport, on top of legacy world children) whose
    // base ViewTransform mirrors this view's camera/zoom. Canvas commands are
    // then authored in world coordinates and map exactly like worldToScreen().
    Canvas2D* addCanvasContent(std::unique_ptr<Canvas2D> canvas);
    Canvas2D* createCanvasContent();
    [[nodiscard]] Canvas2D* getCanvasContent() const { return m_canvasContent; }

    [[nodiscard]] SDL_Point worldToScreen(int worldX, int worldY) const;
    [[nodiscard]] SDL_Point screenToWorld(int screenX, int screenY) const;

    // Fires when the effective camera or zoom changes (same-value calls and
    // clamped no-ops do not fire). Reentrant changes from the callback are
    // delivered as a follow-up notification.
    using CameraChangedCallback = std::function<void(WorldView*)>;
    void setOnCameraChanged(CameraChangedCallback callback);
    [[nodiscard]] bool hasOnCameraChanged() const { return static_cast<bool>(m_onCameraChanged); }

    // Gestures --------------------------------------------------------------
    void setPanByDragEnabled(bool enabled);
    [[nodiscard]] bool isPanByDragEnabled() const { return m_panByDragEnabled; }
    void setWheelZoomEnabled(bool enabled);
    [[nodiscard]] bool isWheelZoomEnabled() const { return m_wheelZoomEnabled; }
    void setWheelZoomFactor(float factor);
    [[nodiscard]] float getWheelZoomFactor() const { return m_wheelZoomFactor; }

    ComponentType getComponentTypeId() const override { return ComponentType::WorldView; }

protected:
    void layoutChildren() override;
    void onMouseCaptureLost() override;

private:
    void clampCamera();
    // Clamp, position content, sync Canvas2D transform and notify once if
    // the effective camera/zoom differs from the last applied state.
    void commitViewChange();
    [[nodiscard]] float clampZoom(float zoom) const;
    void syncCanvasContent();
    [[nodiscard]] bool isBackgroundTargetAt(int windowX, int windowY) const;
    void notifyCameraChanged();
    static void clearChrome(GUIElement* element);

    Panel* m_viewport = nullptr;
    GUIElement* m_content = nullptr;
    Canvas2D* m_canvasContent = nullptr;
    int m_worldWidth = 0;
    int m_worldHeight = 0;
    float m_camX = 0.0f;
    float m_camY = 0.0f;
    float m_zoom = 1.0f;
    float m_appliedCamX = 0.0f;
    float m_appliedCamY = 0.0f;
    float m_appliedZoom = 1.0f;
    float m_minZoom = 0.25f;
    float m_maxZoom = 8.0f;
    bool m_panByDragEnabled = true;
    bool m_wheelZoomEnabled = true;
    float m_wheelZoomFactor = 1.1f;
    bool m_dragging = false;
    int m_dragLastX = 0;
    int m_dragLastY = 0;
    PointerButton m_dragButton = PointerButton::None;
    CameraChangedCallback m_onCameraChanged;
    int m_cameraNotifyDepth = 0;
    bool m_cameraNotifyPending = false;
};
