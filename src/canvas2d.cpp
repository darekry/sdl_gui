#include "canvas2d.hpp"
#include "constants.hpp"
#include "gui_manager.hpp"
#include "theme.hpp"
#include "text_layout.hpp"
#include "render_helpers.hpp"

#include "std.hpp"

namespace canvas2d_detail {

using ::clampOpacity;
using ::scaledAlpha;
using ::withOpacity;
using ::opacityToAlpha;
using ::styleWithOpacity;

inline SDL_FRect transformedRect(const CanvasTransform& transform, int absX, int absY,
                                 float x, float y, float w, float h) {
    const SDL_FPoint p0 = transform.apply(SDL_FPoint{x, y});
    const SDL_FPoint p1 = transform.apply(SDL_FPoint{x + w, y + h});
    const float minX = std::min(p0.x, p1.x);
    const float minY = std::min(p0.y, p1.y);
    return SDL_FRect{minX + static_cast<float>(absX),
                     minY + static_cast<float>(absY),
                     std::abs(p1.x - p0.x),
                     std::abs(p1.y - p0.y)};
}

inline void fillTransformedRect(SDL_Renderer* renderer, const CanvasTransform& transform,
                                int absX, int absY, float x, float y, float w, float h,
                                const SDL_Color& color) {
    if (color.a == 0) {
        return;
    }
    SDL_FRect rect = transformedRect(transform, absX, absY, x, y, w, h);
    if (rect.w <= 0.0f || rect.h <= 0.0f) {
        return;
    }
    SetDrawColor(renderer, color);
    RenderFillRect(renderer, rect);
}

inline void drawLineSegment(SDL_Renderer* renderer, const CanvasTransform& transform,
                            int absX, int absY,
                            float x1, float y1, float x2, float y2,
                            const SDL_Color& color, float thickness) {
    if (color.a == 0 || thickness <= 0.0f) {
        return;
    }
    SDL_FPoint p1 = transform.apply(SDL_FPoint{x1, y1});
    SDL_FPoint p2 = transform.apply(SDL_FPoint{x2, y2});
    p1.x += static_cast<float>(absX);
    p1.y += static_cast<float>(absY);
    p2.x += static_cast<float>(absX);
    p2.y += static_cast<float>(absY);

    const float scale = 0.5f * (std::abs(transform.scaleX) + std::abs(transform.scaleY));
    const float scaledThickness = thickness * scale;
    if (scaledThickness <= 0.0f) {
        return;
    }

    if (scaledThickness <= 1.0f) {
        SetDrawColor(renderer, color);
        SDL_RenderLine(renderer, p1.x, p1.y, p2.x, p2.y);
        return;
    }

    const float dx = p2.x - p1.x;
    const float dy = p2.y - p1.y;
    if (dx == 0.0f && dy == 0.0f) {
        SetDrawColor(renderer, color);
        RenderFillRect(renderer, SDL_FRect{p1.x - scaledThickness * 0.5f,
                                           p1.y - scaledThickness * 0.5f,
                                           scaledThickness, scaledThickness});
        return;
    }

    if (dy == 0.0f || dx == 0.0f) {
        const float half = scaledThickness * 0.5f;
        SDL_FRect rect{};
        if (dy == 0.0f) {
            rect = SDL_FRect{std::min(p1.x, p2.x), p1.y - half,
                             std::abs(dx), scaledThickness};
        } else {
            rect = SDL_FRect{p1.x - half, std::min(p1.y, p2.y),
                             scaledThickness, std::abs(dy)};
        }
        SetDrawColor(renderer, color);
        RenderFillRect(renderer, rect);
        return;
    }

    const float length = std::sqrt(dx * dx + dy * dy);
    const float half = scaledThickness * 0.5f;
    const float nx = -dy / length * half;
    const float ny = dx / length * half;
    const SDL_FColor fcolor = ColorToFColor(color);
    const SDL_Vertex verts[4] = {
        {SDL_FPoint{p1.x + nx, p1.y + ny}, fcolor, SDL_FPoint{0.0f, 0.0f}},
        {SDL_FPoint{p2.x + nx, p2.y + ny}, fcolor, SDL_FPoint{0.0f, 0.0f}},
        {SDL_FPoint{p2.x - nx, p2.y - ny}, fcolor, SDL_FPoint{0.0f, 0.0f}},
        {SDL_FPoint{p1.x - nx, p1.y - ny}, fcolor, SDL_FPoint{0.0f, 0.0f}},
    };
    const int indices[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(renderer, nullptr, verts, 4, indices, 6);
}

inline void drawStrokeRect(SDL_Renderer* renderer, const CanvasTransform& transform,
                           int absX, int absY, float x, float y, float w, float h,
                           const SDL_Color& color, float thickness) {
    if (color.a == 0 || thickness <= 0.0f) {
        return;
    }
    if (w <= 0.0f || h <= 0.0f) {
        return;
    }
    if (thickness * 2.0f >= w || thickness * 2.0f >= h) {
        fillTransformedRect(renderer, transform, absX, absY, x, y, w, h, color);
        return;
    }
    fillTransformedRect(renderer, transform, absX, absY, x, y, w, thickness, color);
    fillTransformedRect(renderer, transform, absX, absY, x, y + h - thickness, w, thickness, color);
    fillTransformedRect(renderer, transform, absX, absY, x, y + thickness, thickness, h - thickness * 2.0f, color);
    fillTransformedRect(renderer, transform, absX, absY, x + w - thickness, y + thickness, thickness, h - thickness * 2.0f, color);
}

} // namespace canvas2d_detail

Canvas2D::Canvas2D(GUIManager& manager, int x, int y, int width, int height)
    : Panel(manager, x, y, width, height) {
}

Canvas2D::Canvas2D(GUIManager& manager, SDL_Rect rect)
    : Panel(manager, rect) {
}

Canvas2D::Command& Canvas2D::appendCommand(CommandType type) {
    m_commands.emplace_back();
    Command& command = m_commands.back();
    command.type = type;
    markCommandsDirty();
    return command;
}

void Canvas2D::clear() {
    m_commands.clear();
    markCommandsDirty();
}

void Canvas2D::markCommandsDirty() {
    m_commandsDirty = true;
    markDirty(false);
}

void Canvas2D::setOnPaint(PaintCallback callback) {
    m_onPaint = std::move(callback);
    if (m_onPaint) {
        m_commandsDirty = true;
    }
}

void Canvas2D::fillRect(float x, float y, float w, float h, SDL_Color color, float opacity) {
    Command& command = appendCommand(CommandType::FillRect);
    command.x = x;
    command.y = y;
    command.w = w;
    command.h = h;
    command.color = color;
    command.opacity = opacity;
}

void Canvas2D::strokeRect(float x, float y, float w, float h, SDL_Color color, float thickness, float opacity) {
    Command& command = appendCommand(CommandType::StrokeRect);
    command.x = x;
    command.y = y;
    command.w = w;
    command.h = h;
    command.color = color;
    command.thickness = thickness;
    command.opacity = opacity;
}

void Canvas2D::line(float x1, float y1, float x2, float y2, SDL_Color color, float thickness, float opacity) {
    Command& command = appendCommand(CommandType::Line);
    command.x1 = x1;
    command.y1 = y1;
    command.x2 = x2;
    command.y2 = y2;
    command.color = color;
    command.thickness = thickness;
    command.opacity = opacity;
}

void Canvas2D::polyline(std::span<const SDL_FPoint> points, SDL_Color color, float thickness, bool closed, float opacity) {
    Command& command = appendCommand(CommandType::Polyline);
    command.points.assign(points.begin(), points.end());
    command.color = color;
    command.thickness = thickness;
    command.closed = closed;
    command.opacity = opacity;
}

void Canvas2D::text(float x, float y, std::string_view textValue, SDL_Color color, int fontSize, std::string_view fontPath, float opacity) {
    Command& command = appendCommand(CommandType::Text);
    command.x = x;
    command.y = y;
    command.text = std::string(textValue);
    command.color = color;
    command.fontSize = fontSize;
    command.fontPath = std::string(fontPath);
    command.opacity = opacity;
}

void Canvas2D::image(float x, float y, float w, float h, std::string_view path, float opacity) {
    Command& command = appendCommand(CommandType::Image);
    command.x = x;
    command.y = y;
    command.w = w;
    command.h = h;
    command.imagePath = std::string(path);
    command.opacity = opacity;
}

void Canvas2D::image(float x, float y, float w, float h, SharedTexture texture, float opacity) {
    Command& command = appendCommand(CommandType::Image);
    command.x = x;
    command.y = y;
    command.w = w;
    command.h = h;
    command.texture = std::move(texture);
    command.pathResolved = true;
    command.opacity = opacity;
}

void Canvas2D::pushClip(float x, float y, float w, float h) {
    Command& command = appendCommand(CommandType::PushClip);
    command.x = x;
    command.y = y;
    command.w = w;
    command.h = h;
}

void Canvas2D::popClip() {
    appendCommand(CommandType::PopClip);
}

void Canvas2D::pushTransform(float translateX, float translateY, float scaleX, float scaleY) {
    Command& command = appendCommand(CommandType::PushTransform);
    command.translateX = translateX;
    command.translateY = translateY;
    command.scaleX = scaleX;
    command.scaleY = scaleY;
}

void Canvas2D::popTransform() {
    appendCommand(CommandType::PopTransform);
}

void Canvas2D::setViewTransform(const ViewTransform& transform) {
    if (m_viewTransform == transform) {
        return;
    }
    m_viewTransform = transform;
    markDirty(false);
}

ComponentType Canvas2D::getComponentTypeId() const {
    return ComponentType::Canvas2D;
}

void Canvas2D::drawDirect(SDL_Renderer* renderer) {
    if (!renderer) {
        return;
    }

    ScopedRenderClip clipGuard(renderer);

    if (!m_inPaintCallback && m_onPaint && m_commandsDirty) {
        struct PaintGuard {
            bool& flag;
            explicit PaintGuard(bool& f) : flag(f) { flag = true; }
            ~PaintGuard() { flag = false; }
        } paintGuard{m_inPaintCallback};
        m_commandsDirty = false;
        m_onPaint(this);
    }
    m_commandsDirty = false;

    if (m_width <= 0 || m_height <= 0) {
        return;
    }

    const SDL_Point abs = getAbsolutePosition();
    const SDL_Rect elementRect{abs.x, abs.y, m_width, m_height};
    SDL_Rect baseClip = elementRect;
    if (clipGuard.enabled()) {
        SDL_Rect intersection{};
        if (SDL_GetRectIntersection(&elementRect, &clipGuard.rect(), &intersection)) {
            baseClip = intersection;
        } else {
            baseClip = SDL_Rect{0, 0, 0, 0};
        }
    }

    ScopedBlendMode blendGuard(renderer);
    SDL_SetRenderClipRect(renderer, &baseClip);

    const float effectiveOpacity = canvas2d_detail::clampOpacity(getEffectiveOpacity());
    if (effectiveOpacity > 0.0f) {
        drawBackgroundAndBorder(renderer, abs.x, abs.y, effectiveOpacity, true);

        m_drawClipStack.clear();
        m_drawClipStack.push_back(baseClip);
        m_drawTransformStack.clear();
        m_drawTransformStack.push_back(m_viewTransform.toCanvasTransform());

        for (Command& command : m_commands) {
            const CanvasTransform transform = m_drawTransformStack.back();

            switch (command.type) {
                case CommandType::FillRect: {
                    const float opacity = effectiveOpacity * canvas2d_detail::clampOpacity(command.opacity);
                    const SDL_Color color = canvas2d_detail::withOpacity(command.color, opacity);
                    canvas2d_detail::fillTransformedRect(renderer, transform, abs.x, abs.y,
                                                         command.x, command.y, command.w, command.h, color);
                    break;
                }
                case CommandType::StrokeRect: {
                    const float opacity = effectiveOpacity * canvas2d_detail::clampOpacity(command.opacity);
                    const SDL_Color color = canvas2d_detail::withOpacity(command.color, opacity);
                    const float x0 = std::min(command.x, command.x + command.w);
                    const float y0 = std::min(command.y, command.y + command.h);
                    canvas2d_detail::drawStrokeRect(renderer, transform, abs.x, abs.y,
                                                    x0, y0, std::abs(command.w), std::abs(command.h),
                                                    color, command.thickness);
                    break;
                }
                case CommandType::Line: {
                    const float opacity = effectiveOpacity * canvas2d_detail::clampOpacity(command.opacity);
                    const SDL_Color color = canvas2d_detail::withOpacity(command.color, opacity);
                    canvas2d_detail::drawLineSegment(renderer, transform, abs.x, abs.y,
                                                     command.x1, command.y1, command.x2, command.y2,
                                                     color, command.thickness);
                    break;
                }
                case CommandType::Polyline: {
                    const float opacity = effectiveOpacity * canvas2d_detail::clampOpacity(command.opacity);
                    const SDL_Color color = canvas2d_detail::withOpacity(command.color, opacity);
                    const auto& points = command.points;
                    if (points.size() == 1) {
                        canvas2d_detail::drawLineSegment(renderer, transform, abs.x, abs.y,
                                                         points[0].x, points[0].y, points[0].x, points[0].y,
                                                         color, command.thickness);
                    }
                    for (size_t i = 1; i < points.size(); ++i) {
                        canvas2d_detail::drawLineSegment(renderer, transform, abs.x, abs.y,
                                                         points[i - 1].x, points[i - 1].y,
                                                         points[i].x, points[i].y,
                                                         color, command.thickness);
                    }
                    if (command.closed && points.size() >= 3) {
                        canvas2d_detail::drawLineSegment(renderer, transform, abs.x, abs.y,
                                                         points.back().x, points.back().y,
                                                         points.front().x, points.front().y,
                                                         color, command.thickness);
                    }
                    break;
                }
                case CommandType::Text: {
                    if (command.text.empty()) {
                        break;
                    }
                    const float opacity = effectiveOpacity * canvas2d_detail::clampOpacity(command.opacity);
                    const SDL_Color color = canvas2d_detail::withOpacity(command.color, opacity);
                    if (color.a == 0) {
                        break;
                    }

                    const Style& style = getComposedStyleRef(m_state);
                    const int defaultFontSize = m_manager.getTheme().getDefaultStyle().fontSize.value_or(16);
                    const int fontSize = command.fontSize > 0 ? command.fontSize : style.fontSize.value_or(defaultFontSize);
                    const std::string resolvedFontPath = command.fontPath.empty()
                        ? style.fontName.value_or(constants::kDefaultFontPath)
                        : command.fontPath;
                    if (fontSize <= 0) {
                        break;
                    }

                    SharedFont font = resolveStyleFont(m_manager, style, fontSize,
                                                       resolvedFontPath);
                    if (!font) {
                        break;
                    }

                    if (!command.textLease ||
                        command.cachedFontPath != resolvedFontPath ||
                        command.cachedFontSize != fontSize ||
                        !(command.cachedColor == command.color)) {
                        command.textLease = m_manager.getTextureManager().acquireTextTexture(command.text, font, command.color);
                        command.cachedFontPath = resolvedFontPath;
                        command.cachedFontSize = fontSize;
                        command.cachedColor = command.color;
                    }

                    SDL_Texture* texture = command.textLease.get();
                    if (!texture) {
                        break;
                    }

                    const float texW = static_cast<float>(TextureWidth(texture));
                    const float texH = static_cast<float>(TextureHeight(texture));
                    const SDL_FPoint origin = transform.apply(SDL_FPoint{command.x, command.y});
                    const SDL_FRect dst{origin.x + static_cast<float>(abs.x),
                                        origin.y + static_cast<float>(abs.y),
                                        texW * std::abs(transform.scaleX),
                                        texH * std::abs(transform.scaleY)};
                    if (dst.w <= 0.0f || dst.h <= 0.0f) {
                        break;
                    }
                    const float blitOpacity = effectiveOpacity * canvas2d_detail::clampOpacity(command.opacity);
                    ScopedTextureAlpha alphaGuard(texture, canvas2d_detail::opacityToAlpha(blitOpacity));
                    RenderTexture(renderer, texture, dst);
                    break;
                }
                case CommandType::Image: {
                    const float opacity = effectiveOpacity * canvas2d_detail::clampOpacity(command.opacity);
                    if (opacity <= 0.0f) {
                        break;
                    }
                    SDL_Texture* texture = command.texture.get();
                    if (!texture && !command.imagePath.empty() && !command.pathResolved) {
                        command.texture = m_manager.getTextureManager().loadTexture(command.imagePath);
                        command.pathResolved = true;
                        texture = command.texture.get();
                    }
                    if (!texture) {
                        break;
                    }
                    const SDL_FRect dst = canvas2d_detail::transformedRect(transform, abs.x, abs.y,
                                                                           command.x, command.y, command.w, command.h);
                    if (dst.w <= 0.0f || dst.h <= 0.0f) {
                        break;
                    }
                    ScopedTextureAlpha alphaGuard(texture, canvas2d_detail::opacityToAlpha(opacity));
                    RenderTexture(renderer, texture, dst);
                    break;
                }
                case CommandType::PushClip: {
                    const SDL_FPoint p0 = transform.apply(SDL_FPoint{command.x, command.y});
                    const SDL_FPoint p1 = transform.apply(SDL_FPoint{command.x + command.w, command.y + command.h});
                    const float minX = std::min(p0.x, p1.x) + static_cast<float>(abs.x);
                    const float minY = std::min(p0.y, p1.y) + static_cast<float>(abs.y);
                    const float maxX = std::max(p0.x, p1.x) + static_cast<float>(abs.x);
                    const float maxY = std::max(p0.y, p1.y) + static_cast<float>(abs.y);
                    SDL_Rect clip{static_cast<int>(std::floor(minX)),
                                  static_cast<int>(std::floor(minY)),
                                  0, 0};
                    clip.w = std::max(0, static_cast<int>(std::ceil(maxX)) - clip.x);
                    clip.h = std::max(0, static_cast<int>(std::ceil(maxY)) - clip.y);
                    if (clip.w <= 0 || clip.h <= 0) {
                        clip = SDL_Rect{0, 0, 0, 0};
                    }
                    SDL_Rect intersection{};
                    if (!SDL_GetRectIntersection(&clip, &m_drawClipStack.back(), &intersection)) {
                        intersection = SDL_Rect{0, 0, 0, 0};
                    }
                    m_drawClipStack.push_back(intersection);
                    SDL_SetRenderClipRect(renderer, &m_drawClipStack.back());
                    break;
                }
                case CommandType::PopClip: {
                    if (m_drawClipStack.size() > 1) {
                        m_drawClipStack.pop_back();
                        SDL_SetRenderClipRect(renderer, &m_drawClipStack.back());
                    }
                    break;
                }
                case CommandType::PushTransform: {
                    const CanvasTransform next = transform.compose(CanvasTransform{
                        command.translateX, command.translateY, command.scaleX, command.scaleY});
                    m_drawTransformStack.push_back(next);
                    break;
                }
                case CommandType::PopTransform: {
                    if (m_drawTransformStack.size() > 1) {
                        m_drawTransformStack.pop_back();
                    }
                    break;
                }
            }
        }
    }
}
