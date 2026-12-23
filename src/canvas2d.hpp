#pragma once

#include "panel.hpp"
#include "view_transform.hpp"

#include <SDL3/SDL.h>

// Local 2D transform for Canvas2D commands: p' = p * scale + translate.
// Nested pushes compose (parent transform applied after child transform).
struct CanvasTransform {
    float translateX = 0.0f;
    float translateY = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;

    [[nodiscard]] SDL_FPoint apply(const SDL_FPoint& p) const noexcept {
        return {p.x * scaleX + translateX, p.y * scaleY + translateY};
    }

    [[nodiscard]] CanvasTransform compose(const CanvasTransform& child) const noexcept {
        return {translateX + scaleX * child.translateX,
                translateY + scaleY * child.translateY,
                scaleX * child.scaleX,
                scaleY * child.scaleY};
    }
};

// Direct-render retaining 2D canvas widget.
//
// Background/border come from the Panel style (including bevel/radius). All
// drawing commands are retained in local element coordinates (origin = element
// top-left) and replayed every frame, so GUIElement's direct-render path repaints
// naturally without touching the shared render cache.
class Canvas2D : public Panel {
public:
    using PaintCallback = std::function<void(Canvas2D*)>;

    Canvas2D(GUIManager& manager, int x, int y, int width, int height);
    Canvas2D(GUIManager& manager, SDL_Rect rect);

    // Retained command list -------------------------------------------------

    void clear();
    [[nodiscard]] size_t getCommandCount() const { return m_commands.size(); }
    [[nodiscard]] bool hasCommands() const { return !m_commands.empty(); }

    void fillRect(float x, float y, float w, float h, SDL_Color color, float opacity = 1.0f);
    void strokeRect(float x, float y, float w, float h, SDL_Color color, float thickness = 1.0f, float opacity = 1.0f);
    void line(float x1, float y1, float x2, float y2, SDL_Color color, float thickness = 1.0f, float opacity = 1.0f);
    void polyline(std::span<const SDL_FPoint> points, SDL_Color color, float thickness = 1.0f, bool closed = false, float opacity = 1.0f);
    void text(float x, float y, std::string_view text, SDL_Color color, int fontSize = -1, std::string_view fontPath = {}, float opacity = 1.0f);
    void image(float x, float y, float w, float h, std::string_view path, float opacity = 1.0f);
    void image(float x, float y, float w, float h, SharedTexture texture, float opacity = 1.0f);

    // Clip stack (transform-aware; intersected with element and ancestor clip) -
    void pushClip(float x, float y, float w, float h);
    void popClip();

    // Transform stack (affects subsequent geometry, text and image dst rects) -
    void pushTransform(float translateX, float translateY, float scaleX = 1.0f, float scaleY = 1.0f);
    void popTransform();

    // Persistent base view transform (default identity). Applied after the
    // pushed transform stack: screen = ViewTransform(localTransform(p)).
    // Commands are interpreted in world/view coordinates and mapped to
    // canvas-local pixels; clip stack, geometry, text/image dst rects and
    // stroke thickness all compose with it like pushTransform.
    void setViewTransform(const ViewTransform& transform);
    [[nodiscard]] const ViewTransform& getViewTransform() const { return m_viewTransform; }
    void clearViewTransform() { setViewTransform(ViewTransform{}); }

    // Hybrid repaint hook: invoked from drawDirect() when the command list is
    // dirty (first paint, clear(), command additions, markCommandsDirty()).
    // The callback may rebuild commands; the list is drawn in the same frame.
    void setOnPaint(PaintCallback callback);
    void setOnRebuild(PaintCallback callback) { setOnPaint(std::move(callback)); }
    [[nodiscard]] bool hasOnPaintCallback() const { return static_cast<bool>(m_onPaint); }

    // Marks the command list dirty so the next paint invokes onPaint (if set).
    // Also marks the base element dirty for coherent GUIElement semantics.
    void markCommandsDirty();
    void invalidateCommands() { markCommandsDirty(); }
    [[nodiscard]] bool commandsDirty() const { return m_commandsDirty; }

    ComponentType getComponentTypeId() const override;

protected:
    bool wantsDirectRender() const override { return true; }
    void drawDirect(SDL_Renderer* renderer) override;

private:
    enum class CommandType : uint8_t {
        FillRect,
        StrokeRect,
        Line,
        Polyline,
        Text,
        Image,
        PushClip,
        PopClip,
        PushTransform,
        PopTransform
    };

    struct Command {
        CommandType type = CommandType::FillRect;
        float x = 0.0f;
        float y = 0.0f;
        float w = 0.0f;
        float h = 0.0f;
        float x1 = 0.0f;
        float y1 = 0.0f;
        float x2 = 0.0f;
        float y2 = 0.0f;
        float translateX = 0.0f;
        float translateY = 0.0f;
        float scaleX = 1.0f;
        float scaleY = 1.0f;
        SDL_Color color{255, 255, 255, 255};
        float thickness = 1.0f;
        float opacity = 1.0f;
        bool closed = false;

        std::vector<SDL_FPoint> points;

        std::string text;
        int fontSize = -1;
        std::string fontPath;

        std::string imagePath;
        SharedTexture texture;
        bool pathResolved = false;

        TextureManager::TextLease textLease;
        std::string cachedFontPath;
        int cachedFontSize = 0;
        SDL_Color cachedColor{0, 0, 0, 0};
    };

    Command& appendCommand(CommandType type);
    void drawChrome(SDL_Renderer* renderer, int absX, int absY, float opacity);

    std::vector<Command> m_commands;
    ViewTransform m_viewTransform{};
    PaintCallback m_onPaint;
    bool m_commandsDirty = true;
    bool m_inPaintCallback = false;

    // Reused scratch stacks for replay (no per-frame allocation once warmed).
    std::vector<SDL_Rect> m_drawClipStack;
    std::vector<CanvasTransform> m_drawTransformStack;
};
