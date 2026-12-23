#pragma once

#include <SDL3/SDL.h>

#include <cmath>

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

    [[nodiscard]] bool isIdentity() const noexcept {
        return sameValue(scale, 1.0f) && sameValue(offsetX, 0.0f) && sameValue(offsetY, 0.0f);
    }

    [[nodiscard]] bool operator==(const ViewTransform& other) const noexcept {
        return sameValue(scale, other.scale) && sameValue(offsetX, other.offsetX) &&
               sameValue(offsetY, other.offsetY);
    }

    [[nodiscard]] bool operator!=(const ViewTransform& other) const noexcept {
        return !(*this == other);
    }

    [[nodiscard]] SDL_FPoint worldToScreen(const SDL_FPoint& p) const noexcept {
        const float s = effectiveScale();
        return {p.x * s + offsetX, p.y * s + offsetY};
    }

    [[nodiscard]] SDL_FPoint screenToWorld(const SDL_FPoint& p) const noexcept {
        const float s = effectiveScale();
        return {(p.x - offsetX) / s, (p.y - offsetY) / s};
    }

    [[nodiscard]] SDL_FPoint apply(const SDL_FPoint& p) const noexcept {
        return worldToScreen(p);
    }

    [[nodiscard]] SDL_FPoint inverse(const SDL_FPoint& p) const noexcept {
        return screenToWorld(p);
    }

    // Compose with a local transform applied BEFORE this view transform
    // (result maps p -> this(child(p))), matching CanvasTransform::compose.
    [[nodiscard]] ViewTransform compose(const ViewTransform& child) const noexcept {
        const float s = effectiveScale();
        const float cs = child.effectiveScale();
        return {s * cs,
                offsetX + s * child.offsetX,
                offsetY + s * child.offsetY};
    }

    // Inverse of worldToScreen: returns the transform mapping screen -> world.
    [[nodiscard]] ViewTransform inverted() const noexcept {
        const float s = effectiveScale();
        return {1.0f / s, -offsetX / s, -offsetY / s};
    }
};
