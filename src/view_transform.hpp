#pragma once

#include <SDL3/SDL.h>

#include <cmath>

// Internal 2D affine transform (uniform or per-axis scale + translation):
// p' = p * scale + translate. Nested compose applies child first: this(child(p)).
struct CanvasTransform {
    float translateX = 0.0f;
    float translateY = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;

    [[nodiscard]] SDL_FPoint apply(const SDL_FPoint& p) const noexcept {
        return {p.x * scaleX + translateX, p.y * scaleY + translateY};
    }

    [[nodiscard]] SDL_FPoint applyInverse(const SDL_FPoint& p) const noexcept {
        const float sx = scaleX != 0.0f ? scaleX : 1.0f;
        const float sy = scaleY != 0.0f ? scaleY : 1.0f;
        return {(p.x - translateX) / sx, (p.y - translateY) / sy};
    }

    [[nodiscard]] CanvasTransform compose(const CanvasTransform& child) const noexcept {
        return {translateX + scaleX * child.translateX,
                translateY + scaleY * child.translateY,
                scaleX * child.scaleX,
                scaleY * child.scaleY};
    }
};

// View transform shared by WorldView (camera/zoom) and Canvas2D (base transform).
//
// Maps world/view coordinates to screen/canvas-local pixels:
//     screen = world * scale + {offsetX, offsetY}
// scale must be > 0 (non-positive values fall back to identity scale 1).
// For WorldView with camera top-left (camX, camY) and zoom z:
//     scale = z, offsetX = -camX * z, offsetY = -camY * z
// which reduces to screen = world - camera at zoom == 1.
struct ViewTransform {
    float scale = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;

    [[nodiscard]] float effectiveScale() const noexcept {
        return (scale > 0.0f && std::isfinite(scale)) ? scale : 1.0f;
    }

    [[nodiscard]] static bool sameValue(float a, float b) noexcept {
        return !(a < b) && !(b < a);
    }

    [[nodiscard]] bool operator==(const ViewTransform& other) const noexcept {
        return sameValue(scale, other.scale) && sameValue(offsetX, other.offsetX) &&
               sameValue(offsetY, other.offsetY);
    }

    [[nodiscard]] bool operator!=(const ViewTransform& other) const noexcept {
        return !(*this == other);
    }

    [[nodiscard]] CanvasTransform toCanvasTransform() const noexcept {
        const float s = effectiveScale();
        return CanvasTransform{offsetX, offsetY, s, s};
    }

    [[nodiscard]] SDL_FPoint worldToScreen(const SDL_FPoint& p) const noexcept {
        return toCanvasTransform().apply(p);
    }

    [[nodiscard]] SDL_FPoint screenToWorld(const SDL_FPoint& p) const noexcept {
        return toCanvasTransform().applyInverse(p);
    }
};
