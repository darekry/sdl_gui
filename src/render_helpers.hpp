#pragma once

#include "sdl_rect_helpers.hpp"
#include "style.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>

// Shared render-state helpers: opacity math, texture-alpha duck typing
// (modulate + restore), render clip save/restore and blend-mode save/restore.
// Used by GUIElement/Canvas2D chrome, StringGrid cell/hook clipping,
// TextArea scrollbar, ModalDialog scrim and Canvas2D command replay.

inline float clampOpacity(float opacity) {
    if (opacity <= 0.0f) {
        return 0.0f;
    }
    if (opacity >= 1.0f) {
        return 1.0f;
    }
    return opacity;
}

inline Uint8 scaledAlpha(Uint8 base, float opacity) {
    if (base == 0 || opacity <= 0.0f) {
        return 0;
    }
    if (opacity >= 1.0f) {
        return base;
    }
    const long value = std::lround(static_cast<double>(base) * static_cast<double>(opacity));
    return static_cast<Uint8>(std::clamp<long>(value, 0, 255));
}

inline SDL_Color withOpacity(SDL_Color color, float opacity) {
    color.a = scaledAlpha(color.a, opacity);
    return color;
}

inline Uint8 opacityToAlpha(float opacity) {
    if (opacity <= 0.0f) {
        return 0;
    }
    if (opacity >= 1.0f) {
        return 255;
    }
    return static_cast<Uint8>(std::lround(static_cast<double>(opacity) * 255.0));
}

inline Style styleWithOpacity(const Style& style, float opacity) {
    Style adjusted = style;
    if (adjusted.backgroundColor) {
        adjusted.backgroundColor = withOpacity(*adjusted.backgroundColor, opacity);
    }
    if (adjusted.textColor) {
        adjusted.textColor = withOpacity(*adjusted.textColor, opacity);
    }
    if (adjusted.borderColor) {
        adjusted.borderColor = withOpacity(*adjusted.borderColor, opacity);
    }
    if (adjusted.borderColorOuterTopLeft) {
        adjusted.borderColorOuterTopLeft = withOpacity(*adjusted.borderColorOuterTopLeft, opacity);
    }
    if (adjusted.borderColorOuterBottomRight) {
        adjusted.borderColorOuterBottomRight = withOpacity(*adjusted.borderColorOuterBottomRight, opacity);
    }
    if (adjusted.borderColorInnerTopLeft) {
        adjusted.borderColorInnerTopLeft = withOpacity(*adjusted.borderColorInnerTopLeft, opacity);
    }
    if (adjusted.borderColorInnerBottomRight) {
        adjusted.borderColorInnerBottomRight = withOpacity(*adjusted.borderColorInnerBottomRight, opacity);
    }
    return adjusted;
}

// Blit-time opacity: temporarily overrides a texture's alpha modulation,
// restores the previous value on scope exit. No-op (zero SDL calls) for full
// opacity.
struct ScopedTextureAlpha {
    SDL_Texture* texture = nullptr;
    Uint8 oldAlpha = 255;

    ScopedTextureAlpha(SDL_Texture* tex, Uint8 alpha) {
        if (!tex || alpha == 255) {
            return;
        }
        texture = tex;
        SDL_GetTextureAlphaMod(tex, &oldAlpha);
        SDL_SetTextureAlphaMod(tex, alpha);
    }
    ~ScopedTextureAlpha() {
        if (texture) {
            SDL_SetTextureAlphaMod(texture, oldAlpha);
        }
    }
    ScopedTextureAlpha(const ScopedTextureAlpha&) = delete;
    ScopedTextureAlpha& operator=(const ScopedTextureAlpha&) = delete;
};

// Saves the render clip state (enabled flag + rect) and restores it on
// scope exit. SDL_GetRenderClipRect returns success even when clipping is
// disabled, so the enabled flag must be sampled via SDL_RenderClipEnabled.
struct ScopedRenderClip {
    SDL_Renderer* renderer = nullptr;
    bool savedEnabled = false;
    SDL_Rect savedRect{};

    explicit ScopedRenderClip(SDL_Renderer* r) : renderer(r) {
        savedEnabled = SDL_RenderClipEnabled(r);
        if (savedEnabled) {
            SDL_GetRenderClipRect(r, &savedRect);
        }
    }
    ~ScopedRenderClip() {
        restore();
    }
    void restore() {
        SDL_SetRenderClipRect(renderer, savedEnabled ? &savedRect : nullptr);
    }
    [[nodiscard]] bool enabled() const { return savedEnabled; }
    [[nodiscard]] const SDL_Rect& rect() const { return savedRect; }

    ScopedRenderClip(const ScopedRenderClip&) = delete;
    ScopedRenderClip& operator=(const ScopedRenderClip&) = delete;
};

// Switches the draw blend mode to BLEND and restores the previous mode.
struct ScopedBlendMode {
    SDL_Renderer* renderer = nullptr;
    SDL_BlendMode previous = SDL_BLENDMODE_BLEND;
    bool restore = false;

    explicit ScopedBlendMode(SDL_Renderer* r) : renderer(r) {
        restore = SDL_GetRenderDrawBlendMode(r, &previous);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    }
    ~ScopedBlendMode() {
        if (restore) {
            SDL_SetRenderDrawBlendMode(renderer, previous);
        }
    }
    ScopedBlendMode(const ScopedBlendMode&) = delete;
    ScopedBlendMode& operator=(const ScopedBlendMode&) = delete;
};
