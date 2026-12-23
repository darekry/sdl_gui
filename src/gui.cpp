#include "label.hpp"
#include "menu_bar.hpp"
#include "gui.hpp"
#include "composite/form_dialog.hpp"
#include "gui_manager.hpp"
#include "layout.hpp"
#include "sdl_deleters.hpp"
#include "constants.hpp"
#include <SDL3/SDL.h>
#include "std.hpp"

namespace {
    constexpr int kCornerSegments = 8;
    constexpr float kPi      = 3.1415927f;
    constexpr float kPiHalf  = 1.5707963f;
    constexpr float k3PiHalf = 4.712389f;
    constexpr float kBa[4]   = {kPi, k3PiHalf, 0, kPiHalf};
    constexpr SDL_FColor kWhite = {1, 1, 1, 1};

    void computeCornerCenters(float* cx, float* cy, float left, float top, float right, float bottom, float r) {
        cx[0] = left + r;  cx[1] = right - r; cx[2] = right - r; cx[3] = left + r;
        cy[0] = top + r;   cy[1] = top + r;   cy[2] = bottom - r; cy[3] = bottom - r;
    }

    template<typename TexCoordFn>
    void addRoundedCornerTriangles(std::vector<SDL_Vertex>& verts,
                                   float cx, float cy, float ba, float r,
                                   SDL_FColor color, TexCoordFn&& texCoord) {
        for (int i = 0; i < kCornerSegments; ++i) {
            float a0 = ba + static_cast<float>(i) * kPiHalf / static_cast<float>(kCornerSegments);
            float a1 = ba + static_cast<float>(i + 1) * kPiHalf / static_cast<float>(kCornerSegments);
            float px0 = cx + cosf(a0) * r;
            float py0 = cy + sinf(a0) * r;
            float px1 = cx + cosf(a1) * r;
            float py1 = cy + sinf(a1) * r;
            verts.push_back({SDL_FPoint{cx, cy}, color, texCoord(cx, cy)});
            verts.push_back({SDL_FPoint{px0, py0}, color, texCoord(px0, py0)});
            verts.push_back({SDL_FPoint{px1, py1}, color, texCoord(px1, py1)});
        }
    }

    SDL_FPoint zeroTexCoord(float, float) { return {0, 0}; }

    // Blit-time opacity: temporarily overrides a texture's alpha modulation,
    // restores the previous value on scope exit. No-op (zero SDL calls) for
    // full opacity. Safe with the shared render cache: rendering is
    // single-threaded and every blit site sets the mod explicitly, so no
    // modulation state leaks into a sibling sharing the same SDL_Texture.
    struct ScopedTextureAlpha {
        ScopedTextureAlpha(SDL_Texture* tex, Uint8 alpha) : m_tex(nullptr), m_old(255) {
            if (!tex || alpha == 255) {
                return;
            }
            m_tex = tex;
            SDL_GetTextureAlphaMod(tex, &m_old);
            SDL_SetTextureAlphaMod(tex, alpha);
        }
        ~ScopedTextureAlpha() {
            if (m_tex) {
                SDL_SetTextureAlphaMod(m_tex, m_old);
            }
        }
        ScopedTextureAlpha(const ScopedTextureAlpha&) = delete;
        ScopedTextureAlpha& operator=(const ScopedTextureAlpha&) = delete;
    private:
        SDL_Texture* m_tex;
        Uint8 m_old;
    };

    Uint8 opacityToAlpha(float opacity) {
        if (opacity >= 1.0f) {
            return 255;
        }
        if (opacity <= 0.0f) {
            return 0;
        }
        return static_cast<Uint8>(opacity * 255.0f);
    }

    // Oś-aligned bounding box rotowanego prostokąta (do cullingu i clipa).
    // Rotacja SDL jest clockwise, ale AABB zależy tylko od |cos|/|sin|,
    // więc znak nie ma znaczenia — liczymy standardową macierzą.
    SDL_Rect computeRotatedAABB(int absX, int absY, int w, int h,
                                double angleDeg, SDL_FPoint centerLocal) {
        constexpr double kDegToRad = 3.141592653589793 / 180.0;
        const double rad = angleDeg * kDegToRad;
        const double c = std::cos(rad);
        const double s = std::sin(rad);
        const double cx = static_cast<double>(absX) + static_cast<double>(centerLocal.x);
        const double cy = static_cast<double>(absY) + static_cast<double>(centerLocal.y);
        const double xs[4] = {static_cast<double>(absX),
                              static_cast<double>(absX + w),
                              static_cast<double>(absX + w),
                              static_cast<double>(absX)};
        const double ys[4] = {static_cast<double>(absY),
                              static_cast<double>(absY),
                              static_cast<double>(absY + h),
                              static_cast<double>(absY + h)};
        double minX = 1e30, maxX = -1e30, minY = 1e30, maxY = -1e30;
        for (int i = 0; i < 4; ++i) {
            const double dx = xs[i] - cx;
            const double dy = ys[i] - cy;
            const double rx = cx + dx * c - dy * s;
            const double ry = cy + dx * s + dy * c;
            minX = std::min(minX, rx);
            maxX = std::max(maxX, rx);
            minY = std::min(minY, ry);
            maxY = std::max(maxY, ry);
        }
        const int ix = static_cast<int>(std::floor(minX));
        const int iy = static_cast<int>(std::floor(minY));
        return SDL_Rect{ix, iy,
                        static_cast<int>(std::ceil(maxX)) - ix,
                        static_cast<int>(std::ceil(maxY)) - iy};
    }
}

void drawRoundedFilledRect(SDL_Renderer* renderer, SDL_FRect rect, float radius, SDL_FColor color) {
    if (radius <= 0.0f || rect.w < 2.0f * radius || rect.h < 2.0f * radius) {
        SDL_SetRenderDrawColorFloat(renderer, color.r, color.g, color.b, color.a);
        RenderFillRect(renderer, rect);
        return;
    }

    SDL_SetRenderDrawColorFloat(renderer, color.r, color.g, color.b, color.a);
    float left = rect.x, top = rect.y;
    float right = rect.x + rect.w, bottom = rect.y + rect.h;
    float r = radius;

    RenderFillRect(renderer, SDL_FRect{left + r, top, right - left - 2.0f*r, r});
    RenderFillRect(renderer, SDL_FRect{left + r, bottom - r, right - left - 2.0f*r, r});
    RenderFillRect(renderer, SDL_FRect{left, top + r, r, bottom - top - 2.0f*r});
    RenderFillRect(renderer, SDL_FRect{right - r, top + r, r, bottom - top - 2.0f*r});
    RenderFillRect(renderer, SDL_FRect{left + r, top + r, right - left - 2.0f*r, bottom - top - 2.0f*r});

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    float cx[4], cy[4];
    computeCornerCenters(cx, cy, left, top, right, bottom, r);

    std::vector<SDL_Vertex> verts;
    for (int corner = 0; corner < 4; ++corner) {
        addRoundedCornerTriangles(verts, cx[corner], cy[corner], kBa[corner], r, color, zeroTexCoord);
    }

    SDL_RenderGeometry(renderer, NULL, verts.data(), static_cast<int>(verts.size()), NULL, 0);
}

void drawRoundedTexturedRect(SDL_Renderer* renderer, SDL_FRect rect, float radius, SDL_Texture* texture) {
    if (radius <= 0.0f || rect.w < 2.0f * radius || rect.h < 2.0f * radius) {
        RenderTexture(renderer, texture, rect);
        return;
    }

    float left = rect.x, top = rect.y;
    float right = rect.x + rect.w, bottom = rect.y + rect.h;
    float r = radius;

    auto texCoord = [&](float px, float py) -> SDL_FPoint {
        return SDL_FPoint{(px - left) / rect.w, (py - top) / rect.h};
    };

    auto addTri = [&](std::vector<SDL_Vertex>& verts, float x0, float y0, float x1, float y1, float x2, float y2) {
        verts.push_back({SDL_FPoint{x0, y0}, kWhite, texCoord(x0, y0)});
        verts.push_back({SDL_FPoint{x1, y1}, kWhite, texCoord(x1, y1)});
        verts.push_back({SDL_FPoint{x2, y2}, kWhite, texCoord(x2, y2)});
    };

    auto addQuad = [&](std::vector<SDL_Vertex>& verts, float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) {
        addTri(verts, x0, y0, x1, y1, x2, y2);
        addTri(verts, x0, y0, x2, y2, x3, y3);
    };

    std::vector<SDL_Vertex> verts;

    addQuad(verts, left + r, top, right - r, top, right - r, top + r, left + r, top + r);
    addQuad(verts, left + r, bottom - r, right - r, bottom - r, right - r, bottom, left + r, bottom);
    addQuad(verts, left, top + r, left + r, top + r, left + r, bottom - r, left, bottom - r);
    addQuad(verts, right - r, top + r, right, top + r, right, bottom - r, right - r, bottom - r);
    addQuad(verts, left + r, top + r, right - r, top + r, right - r, bottom - r, left + r, bottom - r);

    float cx[4], cy[4];
    computeCornerCenters(cx, cy, left, top, right, bottom, r);

    for (int corner = 0; corner < 4; ++corner) {
        addRoundedCornerTriangles(verts, cx[corner], cy[corner], kBa[corner], r, kWhite, texCoord);
    }

    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(renderer, texture, verts.data(), static_cast<int>(verts.size()), nullptr, 0);
}

void drawRoundedRectBorder(SDL_Renderer* renderer, SDL_FRect rect, float radius, SDL_FColor color, float thickness) {
    if (radius <= 0.0f || rect.w < 2.0f * radius || rect.h < 2.0f * radius) {
        SDL_SetRenderDrawColorFloat(renderer, color.r, color.g, color.b, color.a);
        for (float i = 0; i < thickness; ++i) {
            RenderRect(renderer, SDL_FRect{rect.x + i, rect.y + i, rect.w - 2.0f * i, rect.h - 2.0f * i});
        }
        return;
    }

    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    for (float t = 0; t < thickness; ++t) {
        float rInner = radius - t - 1.0f;
        float rOuter = radius - t;
        if (rOuter <= 0.0f) rOuter = 0.0f;
        if (rInner < 0.0f) rInner = 0.0f;
        float x = rect.x + t, y = rect.y + t;
        float w = rect.w - 2.0f * t, h = rect.h - 2.0f * t;
        float ro = rOuter, ri = rInner;

        SDL_SetRenderDrawColorFloat(renderer, color.r, color.g, color.b, color.a);
        if (ro < 1.0f) {
            RenderRect(renderer, SDL_FRect{x, y, w, h});
            continue;
        }

        RenderFillRect(renderer, SDL_FRect{x + ro, y, w - 2.0f*ro, 1.0f});
        RenderFillRect(renderer, SDL_FRect{x + ro, y + h - 1.0f, w - 2.0f*ro, 1.0f});
        RenderFillRect(renderer, SDL_FRect{x, y + ro, 1.0f, h - 2.0f*ro});
        RenderFillRect(renderer, SDL_FRect{x + w - 1.0f, y + ro, 1.0f, h - 2.0f*ro});

        float cx[4], cy[4];
        computeCornerCenters(cx, cy, x, y, x + w, y + h, ro);

        std::vector<SDL_Vertex> verts;
        verts.reserve(static_cast<size_t>(4 * kCornerSegments * 6));
        for (int corner = 0; corner < 4; ++corner) {
            for (int i = 0; i < kCornerSegments; ++i) {
                float a0 = kBa[corner] + static_cast<float>(i) * kPiHalf / static_cast<float>(kCornerSegments);
                float a1 = kBa[corner] + static_cast<float>(i + 1) * kPiHalf / static_cast<float>(kCornerSegments);
                float c0 = cosf(a0), s0 = sinf(a0);
                float c1 = cosf(a1), s1 = sinf(a1);
                verts.push_back({SDL_FPoint{cx[corner] + c0*ro, cy[corner] + s0*ro}, color, SDL_FPoint{0,0}});
                verts.push_back({SDL_FPoint{cx[corner] + c1*ro, cy[corner] + s1*ro}, color, SDL_FPoint{0,0}});
                verts.push_back({SDL_FPoint{cx[corner] + c1*ri, cy[corner] + s1*ri}, color, SDL_FPoint{0,0}});
                verts.push_back({SDL_FPoint{cx[corner] + c0*ro, cy[corner] + s0*ro}, color, SDL_FPoint{0,0}});
                verts.push_back({SDL_FPoint{cx[corner] + c1*ri, cy[corner] + s1*ri}, color, SDL_FPoint{0,0}});
                verts.push_back({SDL_FPoint{cx[corner] + c0*ri, cy[corner] + s0*ri}, color, SDL_FPoint{0,0}});
            }
        }
        SDL_RenderGeometry(renderer, NULL, verts.data(), static_cast<int>(verts.size()), NULL, 0);
    }
}


GUIElement::GUIElement(GUIManager& manager, int x, int y, int width, int height)
    : m_x(x), m_y(y), m_width(width), m_height(height), m_manager(manager), m_parent(nullptr) {
    m_manager.registerElement(this);
}

GUIElement::~GUIElement() {
    // Drop the cache ref while the manager's TextureManager is still alive
    // (GUIManager::~GUIManager clears m_elements in its body for this reason).
    releaseCachedRenderTexture();
    if (m_styleDeltaId != kNoStyleDelta) {
        m_manager.getStyleRegistry().releaseDelta(m_styleDeltaId);
        m_styleDeltaId = kNoStyleDelta;
    }
    if (!m_manager.isDestroying()) {
        // Direct destruction (detach/reset/clearChildren): deliver pending
        // leave/capture-lost notifications; skipped during manager teardown
        // because user callbacks may reference already-destroyed app state.
        if (m_isHovered) processHoverTooltip(false);
        if (m_pointerHovered) {
            int x = 0, y = 0;
            m_manager.getMousePosition(x, y);
            updatePointerHover(false, x, y, static_cast<uint32_t>(SDL_GetModState()));
        }
        if (hasMouseCapture()) {
            releaseMouse();
        }
    }
    m_manager.unregisterPointerHoverElement(this);
    m_manager.unregisterElement(this);
    if (tooltipTimerId != 0) {
        stopTimer(tooltipTimerId);
        tooltipTimerId = 0;
    }
}

void GUIElement::setEnabled(bool enabled) {
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    if (!enabled) {
        clearHoverStateRecursive();
        if (hasMouseCapture()) {
            releaseMouse();
        }
    }
}

void GUIElement::setVisible(bool visible) {
    if (m_visible == visible) return;
    m_visible = visible;
    invalidateLayout();
    if (!visible) {
        clearHoverStateRecursive();
        if (hasMouseCapture()) {
            releaseMouse();
        }
    }
    onVisibilityChanged(visible);
}

void GUIElement::setPosition(int x, int y) {
    if (m_x == x && m_y == y) {
        return;
    }
    m_x = x;
    m_y = y;
    invalidateAbsPosCache();
    // Cache jest niezależny od pozycji (blit w miejscu docelowym) — self
    // nie wymaga przerysowania. Brudzimy tylko rotowanych przodków, którzy
    // wpiekają dziecko we własną teksturę na lokalnych współrzędnych.
    markBakedAncestorsDirty();
}

// Brudzi wyłącznie rotowanych przodków (oni kompozytują ten element we
// własną teksturę). Nie-rotowani przodkowie renderują dzieci osobno,
// więc ich cache zostaje ważny.
void GUIElement::markBakedAncestorsDirty() {
    for (GUIElement* p = m_parent; p != nullptr; p = p->m_parent) {
        if (p->m_rotation != 0.0) {
            p->m_isDirty = true;
        }
    }
}

void GUIElement::setSize(int width, int height) {
    if (m_width == width && m_height == height) {
        return; // bez zmian rozmiaru → cache ważny, bez dirty
    }
    m_width = width;
    m_height = height;
    if (!m_inSizeLayout) {
        m_inSizeLayout = true;
        layoutChildren();
        m_inSizeLayout = false;
    } else {
        m_layoutDirty = true;
    }
    markDirty();
    invalidateLayout();
}

void GUIElement::setParent(GUIElement* parent) {
    m_parent = parent;
    invalidateAbsPosCache();
}

void GUIElement::getSize(int& width, int& height) const {
    width = m_width;
    height = m_height;
}

void GUIElement::setClipChildren(bool clip) {
    m_clip_children = clip;
}

SDL_Point GUIElement::getAbsolutePosition() const {
    if (m_absPosValid) {
        return m_cachedAbsPos;
    }
    auto pos = SDL_Point{m_x, m_y};
    if (m_parent) {
        auto parentPos = m_parent->getAbsolutePosition();
        pos.x += parentPos.x;
        pos.y += parentPos.y;
    }
    m_cachedAbsPos = pos;
    m_absPosValid = true;
    return pos;
}

void GUIElement::invalidateAbsPosCache() {
    m_absPosValid = false;
    for (auto& child : m_children) {
        child->invalidateAbsPosCache();
    }
}

bool GUIElement::contains(int x, int y) const {
    auto absPos = getAbsolutePosition();
    return (x >= absPos.x && x < absPos.x + m_width &&
            y >= absPos.y && y < absPos.y + m_height);
}

bool GUIElement::contains(float x, float y) const {
    return contains(static_cast<int>(x), static_cast<int>(y));
}

SDL_Point GUIElement::toLocalCoords(int globalX, int globalY) const {
    auto abs = getAbsolutePosition();
    return {globalX - abs.x, globalY - abs.y};
}

void GUIElement::setRotation(double angleDegrees) {
    m_rotation = angleDegrees;
    markDirty();
}

void GUIElement::setRotationCenter(int cx, int cy) {
    m_rotationCenter = {cx, cy};
    markDirty();
}

GUIElement* GUIElement::addChild(std::unique_ptr<GUIElement> child) {
    if (child && child->m_parent != this) {
        GUIElement* raw = child.get();
        m_manager.registerElement(raw);
        raw->m_isTopLevel = false;
        raw->m_parent = this;
        raw->invalidateAbsPosCache();
        m_children.push_back(std::move(child));
        raw->updateLayout(m_width, m_height);
        // A MenuBar nested in a layout root (Panel) is still the window's
        // global accelerator handler; first one wins.
        if (raw->getComponentTypeId() == ComponentType::MenuBar && !m_manager.getMenuBar()) {
            m_manager.setMenuBar(static_cast<MenuBar*>(raw));
        }
        // Dodanie dziecka nie zmienia pikseli rodzica (dziecko renderuje
        // się osobno na wierzch) — bez kaskady do root.
        markDirty(false);
        // Kontener z własnym menedżerem (DockLayout/StackLayout/...) musi
        // przeliczyć pasy od razu — inaczej dokowane dziecko stoi na (0,0)
        // aż do pierwszego resize. AnchorLayout (brak menedżera) nie wymaga
        // re-passu: dziecko pozycjonuje się niezależnie przez updateLayout.
        if (m_layoutManager) {
            layoutChildren();
        }
        invalidateLayout();
        return raw;
    }
    return nullptr;
}

void GUIElement::clearChildren() {
    m_children.clear();
    markDirty(false);
    invalidateLayout();
}

void GUIElement::setTooltip(const std::string& text) {
    this->tooltip = text;
}

void GUIElement::setID(std::string_view id) {
    m_id = id;
}

std::string_view GUIElement::getID() const {
    return m_id;
}

GUIElement* GUIElement::findById(std::string_view id) const {
    if (!id.empty() && m_id == id) {
        return const_cast<GUIElement*>(this);
    }
    for (const auto& child : m_children) {
        if (GUIElement* found = child->findById(id)) {
            return found;
        }
    }
    return nullptr;
}

GUIElement* GUIElement::findByControlId(int control_id) const {
    if (m_control_id == control_id) {
        return const_cast<GUIElement*>(this);
    }
    for (const auto& child : m_children) {
        if (GUIElement* found = child->findByControlId(control_id)) {
            return found;
        }
    }
    return nullptr;
}

bool GUIElement::isEffectivelyVisible() const {
    for (const GUIElement* element = this; element; element = element->m_parent) {
        if (!element->m_visible) {
            return false;
        }
    }
    return true;
}

void GUIElement::setDrawHook(DrawPhase phase, DrawHook::Callback callback, void* userdata) {
    DrawHook& hook = m_drawHooks[static_cast<size_t>(phase)];
    hook.callback = std::move(callback);
    hook.userdata = hook.callback ? userdata : nullptr;
    markDirty();
}

void GUIElement::clearDrawHooks() {
    for (DrawHook& hook : m_drawHooks) {
        hook.callback = nullptr;
        hook.userdata = nullptr;
    }
    markDirty();
}

bool GUIElement::hasDrawHooks() const {
    for (const DrawHook& hook : m_drawHooks) {
        if (hook.set()) {
            return true;
        }
    }
    return false;
}

void GUIElement::setEventHook(EventHook::Callback callback, void* userdata) {
    m_eventHook.callback = std::move(callback);
    m_eventHook.userdata = m_eventHook.callback ? userdata : nullptr;
}

void GUIElement::clearEventHook() {
    m_eventHook.callback = nullptr;
    m_eventHook.userdata = nullptr;
}

bool GUIElement::dispatchEventHook(const SDL_Event& e) {
    if (!m_eventHook.set()) {
        return false;
    }
    int local_x = 0;
    int local_y = 0;
    switch (e.type) {
        case SDL_EVENT_MOUSE_MOTION: {
            const SDL_Point local = toLocalCoords(static_cast<int>(e.motion.x),
                                                    static_cast<int>(e.motion.y));
            local_x = local.x;
            local_y = local.y;
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            const SDL_Point local = toLocalCoords(static_cast<int>(e.button.x),
                                                    static_cast<int>(e.button.y));
            local_x = local.x;
            local_y = local.y;
            break;
        }
        default:
            break;
    }
    return m_eventHook.callback(e, local_x, local_y, m_eventHook.userdata);
}

GUIElement::PointerCallbacks& GUIElement::ensurePointerCallbacks() {
    if (!m_pointerCallbacks) {
        m_pointerCallbacks = std::make_unique<PointerCallbacks>();
    }
    return *m_pointerCallbacks;
}

const GUIElement::PointerCallback& GUIElement::getOnPointerDown() const {
    static const PointerCallback empty;
    return m_pointerCallbacks ? m_pointerCallbacks->onPointerDown : empty;
}
const GUIElement::PointerCallback& GUIElement::getOnPointerUp() const {
    static const PointerCallback empty;
    return m_pointerCallbacks ? m_pointerCallbacks->onPointerUp : empty;
}
const GUIElement::PointerCallback& GUIElement::getOnPointerMove() const {
    static const PointerCallback empty;
    return m_pointerCallbacks ? m_pointerCallbacks->onPointerMove : empty;
}
const GUIElement::PointerCallback& GUIElement::getOnWheel() const {
    static const PointerCallback empty;
    return m_pointerCallbacks ? m_pointerCallbacks->onWheel : empty;
}
const GUIElement::PointerCallback& GUIElement::getOnHoverEnter() const {
    static const PointerCallback empty;
    return m_pointerCallbacks ? m_pointerCallbacks->onHoverEnter : empty;
}
const GUIElement::PointerCallback& GUIElement::getOnHoverLeave() const {
    static const PointerCallback empty;
    return m_pointerCallbacks ? m_pointerCallbacks->onHoverLeave : empty;
}
const GUIElement::PointerCallback& GUIElement::getOnDragStart() const {
    static const PointerCallback empty;
    return m_pointerCallbacks ? m_pointerCallbacks->onDragStart : empty;
}
const GUIElement::PointerCallback& GUIElement::getOnDragMove() const {
    static const PointerCallback empty;
    return m_pointerCallbacks ? m_pointerCallbacks->onDragMove : empty;
}
const GUIElement::PointerCallback& GUIElement::getOnDragEnd() const {
    static const PointerCallback empty;
    return m_pointerCallbacks ? m_pointerCallbacks->onDragEnd : empty;
}

bool GUIElement::hasPointerCallbacks() const {
    return m_pointerCallbacks && (m_pointerCallbacks->onPointerDown ||
                                  m_pointerCallbacks->onPointerUp ||
                                  m_pointerCallbacks->onPointerMove ||
                                  m_pointerCallbacks->onWheel ||
                                  m_pointerCallbacks->onHoverEnter ||
                                  m_pointerCallbacks->onHoverLeave ||
                                  m_pointerCallbacks->onDragStart ||
                                  m_pointerCallbacks->onDragMove ||
                                  m_pointerCallbacks->onDragEnd);
}

void GUIElement::setOnPointerDown(PointerCallback callback) { ensurePointerCallbacks().onPointerDown = std::move(callback); }
void GUIElement::setOnPointerUp(PointerCallback callback) { ensurePointerCallbacks().onPointerUp = std::move(callback); }
void GUIElement::setOnPointerMove(PointerCallback callback) { ensurePointerCallbacks().onPointerMove = std::move(callback); }
void GUIElement::setOnWheel(PointerCallback callback) { ensurePointerCallbacks().onWheel = std::move(callback); }
void GUIElement::setOnHoverEnter(PointerCallback callback) {
    ensurePointerCallbacks().onHoverEnter = std::move(callback);
    if (hasOnHoverEnter() || hasOnHoverLeave()) m_manager.registerPointerHoverElement(this);
}
void GUIElement::setOnHoverLeave(PointerCallback callback) {
    ensurePointerCallbacks().onHoverLeave = std::move(callback);
    if (hasOnHoverEnter() || hasOnHoverLeave()) m_manager.registerPointerHoverElement(this);
}
void GUIElement::setOnDragStart(PointerCallback callback) { ensurePointerCallbacks().onDragStart = std::move(callback); }
void GUIElement::setOnDragMove(PointerCallback callback) { ensurePointerCallbacks().onDragMove = std::move(callback); }
void GUIElement::setOnDragEnd(PointerCallback callback) { ensurePointerCallbacks().onDragEnd = std::move(callback); }

bool GUIElement::isPointerInputEligible() const {
    if (m_isMarkedForDeletion) return false;
    for (const GUIElement* current = this; current; current = current->m_parent) {
        if (!current->m_visible || !current->m_enabled) return false;
    }
    return true;
}

void GUIElement::updatePointerHover(bool hovered, int windowX, int windowY, uint32_t modifiers) {
    if (hovered && !isPointerInputEligible()) hovered = false;
    if (m_pointerHovered == hovered) return;
    m_pointerHovered = hovered;
    const SDL_Point local = toLocalCoords(windowX, windowY);
    PointerEvent ev;
    ev.windowX = windowX;
    ev.windowY = windowY;
    ev.localX = local.x;
    ev.localY = local.y;
    ev.modifiers = modifiers;
    const PointerCallback& cb = hovered ? getOnHoverEnter() : getOnHoverLeave();
    if (cb) {
        cb(this, ev);
    }
}

void GUIElement::clearPointerHoverRecursive() {
    if (m_pointerHovered) {
        int x = 0, y = 0;
        m_manager.getMousePosition(x, y);
        updatePointerHover(false, x, y, static_cast<uint32_t>(SDL_GetModState()));
    }
    for (auto& child : m_children) {
        child->clearPointerHoverRecursive();
    }
}

void GUIElement::clearHoverStateRecursive() {
    if (m_isHovered) {
        processHoverTooltip(false);
    }
    if (m_pointerHovered) {
        int x = 0, y = 0;
        m_manager.getMousePosition(x, y);
        updatePointerHover(false, x, y, static_cast<uint32_t>(SDL_GetModState()));
    }
    for (auto& child : m_children) {
        child->clearHoverStateRecursive();
    }
}

void GUIElement::clearHoverStateSilently() {
    if (m_isHovered) {
        processHoverTooltip(false);
    }
    m_pointerHovered = false;
    for (auto& child : m_children) {
        child->clearHoverStateSilently();
    }
}

void GUIElement::notifyCommand(int command_id) {
    // Walk up to the owning FormDialog (documented dynamic_cast lookup: the
    // base cannot know about composite dialogs).
    for (GUIElement* element = m_parent; element; element = element->m_parent) {
        if (auto* form = dynamic_cast<FormDialog*>(element)) {
            form->on_command(command_id);
            return;
        }
    }
}

bool GUIElement::handleEvent(const SDL_Event& e) {
    if (!m_visible) {
        return false;
    }

    if (dispatchEventHook(e)) {
        return true;
    }

    // A disabled container disables its subtree for input: do not propagate
    // to (still individually enabled) children. This keeps "disabled Slider
    // ignores its +/- buttons" working without per-widget guards.
    if (!m_enabled) {
        setState(ElementState::Disabled);
        return false;
    }

    if (propagateToChildren(e)) {
        return true;
    }

    if (handleSelf(e)) {
        return true;
    }

    // Right click: fire the callback and consume the event so that
    // ancestors along the DFS path do not fire their own callbacks too.
    if (processRightClick(e)) {
        return true;
    }

    return false;
}

bool GUIElement::propagateToChildren(const SDL_Event& e) {
    for (auto it = m_children.rbegin(); it != m_children.rend(); ++it) {
        if ((*it)->handleEvent(e)) {
            return true;
        }
    }
    return false;
}

bool GUIElement::handleSelf(const SDL_Event& e) {
    updateHoverState(e);
    processButtonEvent(e);
    return false;
}

void GUIElement::updateHoverState(const SDL_Event& e) {
    // One contains() from the event position for every mouse event (motion
    // and buttons), never from the stale m_isHovered flag. Non-mouse events
    // keep the last known hover (wheel/drag paths that intentionally use it).
    int x = 0;
    int y = 0;
    switch (e.type) {
        case SDL_EVENT_MOUSE_MOTION:
            x = static_cast<int>(e.motion.x);
            y = static_cast<int>(e.motion.y);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            x = static_cast<int>(e.button.x);
            y = static_cast<int>(e.button.y);
            break;
        default:
            return;
    }
    processHoverTooltip(contains(x, y));
}

bool GUIElement::requestContextMenu(int x, int y) {
    if (!m_onRightClick) {
        return false;
    }
    m_onRightClick(this, static_cast<float>(x), static_cast<float>(y));
    return true;
}

bool GUIElement::processRightClick(const SDL_Event& e) {
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_RIGHT &&
        contains(e.button.x, e.button.y)) {
        return requestContextMenu(static_cast<int>(e.button.x), static_cast<int>(e.button.y));
    }
    return false;
}

void GUIElement::processButtonEvent(const SDL_Event& e) {
    // Position straight from the event (SDL3 carries x/y), never from the
    // stale m_isHovered flag (set on MOTION only). Non-mouse events keep the
    // old hover-based behavior.
    bool mouseInside = m_isHovered;
    if (e.type == SDL_EVENT_MOUSE_MOTION) {
        mouseInside = contains(e.motion.x, e.motion.y);
    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) {
        mouseInside = contains(e.button.x, e.button.y);
    }

    if (mouseInside) {
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
            setState(ElementState::Pressed);
        } else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) {
            if (m_state == ElementState::Pressed) {
                if (contains(e.button.x, e.button.y)) {
                    setState(ElementState::Hover);
                } else {
                    setState(ElementState::Normal);
                }
            }
        } else if (m_state != ElementState::Pressed) {
            setState(ElementState::Hover);
        }
    } else {
        if (m_state != ElementState::Pressed) {
            setState(ElementState::Normal);
        } else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) {
            setState(ElementState::Normal);
        }
    }
}

void GUIElement::processHoverTooltip(bool currentlyHovered) {
    if (currentlyHovered && !m_isHovered) {
        m_isHovered = true;
        if (!tooltip.empty()) {
            tooltipTimerId = startTimer(constants::kTooltipDelayMs, true, [](GUIElement* self) {
                self->m_manager.showTooltip(self, self->tooltip);
            });
        }
    } else if (!currentlyHovered && m_isHovered) {
        m_isHovered = false;
        if (tooltipTimerId != 0) {
            stopTimer(tooltipTimerId);
            tooltipTimerId = 0;
        }
        m_manager.hideTooltip();
    }
}

void GUIElement::render(SDL_Renderer* renderer) {
    SDL_Rect viewport;
    SDL_GetRenderViewport(renderer, &viewport);
    render(renderer, viewport);
    // Public contract: a standalone subtree render leaves the renderer clipped
    // to the viewport (never to the last leaf's rect). GUIManager::render()
    // calls the two-arg path directly and does a single reset per frame.
    SDL_SetRenderClipRect(renderer, &viewport);
}

void GUIElement::render(SDL_Renderer* renderer, const SDL_Rect& parent_clip_rect) {
    if (!m_visible) {
        return;
    }

    // Entry clip state: any branch that changes the clip restores EXACTLY this
    // (not parent_clip_rect — a cached ancestor never sets the renderer clip,
    // so its rect may differ from the active state). This is what makes the
    // trailing unconditional restore unnecessary.
    const bool entryClipEnabled = SDL_RenderClipEnabled(renderer);
    SDL_Rect entryClip{};
    if (entryClipEnabled) {
        SDL_GetRenderClipRect(renderer, &entryClip);
    }

    auto abs_pos = getAbsolutePosition();
    SDL_Rect element_rect = {abs_pos.x, abs_pos.y, m_width, m_height};
    SDL_Rect clipped_rect;

    // Rotowana treść wystaje poza własny oś-aligned rect — cięcie jej do
    // element_rect ∩ parent (regresja z 18cc243: obcięte rogi/bordery w 19,
    // 49, 56) jest za ciasne. Cull + clip liczymy z rotowanego AABB
    // przeciętego z clipem przodków: szanuje viewport (ScrollArea/WorldView),
    // a nie ucina zwisu rotacji.
    const bool isRotatedBlit = (m_rotation != 0.0) && !wantsDirectRender() && !hasDrawHooks();
    if (isRotatedBlit) {
        SDL_FPoint centerLocal = m_rotationCenter.x >= 0
            ? SDL_FPoint{static_cast<float>(m_rotationCenter.x), static_cast<float>(m_rotationCenter.y)}
            : SDL_FPoint{static_cast<float>(m_width) / 2.0f, static_cast<float>(m_height) / 2.0f};
        const SDL_Rect rotAABB =
            computeRotatedAABB(abs_pos.x, abs_pos.y, m_width, m_height, m_rotation, centerLocal);
        if (!SDL_GetRectIntersection(&rotAABB, &parent_clip_rect, &clipped_rect)) {
            return; // Cały rotowany obrys poza clipem przodków
        }
    } else {
        if (!SDL_GetRectIntersection(&element_rect, &parent_clip_rect, &clipped_rect)) {
            return; // Element is completely outside the clip area
        }
    }

    if (wantsDirectRender() || hasDrawHooks()) {
        if (hasDrawHooks()) {
            // Hooks always take the direct path (never baked into the shared
            // cache). Content is rendered into a per-frame local target so
            // callbacks work in LOCAL coordinates: they get the local rect
            // {0,0,w,h} and the ancestors' clip translated to local space.
            // REPLACE suppresses the default draw; BEFORE/AFTER wrap it.
            // Rotation is ignored for hooked elements (documented limitation).
            SDL_Texture* target = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                                                    SDL_TEXTUREACCESS_TARGET,
                                                    std::max(1, m_width), std::max(1, m_height));
            if (target) {
                SDL_SetTextureBlendMode(target, SDL_BLENDMODE_BLEND);
                SDL_Rect local_clip{
                    std::max(0, clipped_rect.x - abs_pos.x),
                    std::max(0, clipped_rect.y - abs_pos.y),
                    std::min(clipped_rect.w, m_width),
                    std::min(clipped_rect.h, m_height)};
                local_clip.w = std::max(0, std::min(local_clip.w, m_width - local_clip.x));
                local_clip.h = std::max(0, std::min(local_clip.h, m_height - local_clip.y));

                {
                    ScopedRenderTarget targetScope(renderer, target);
                    SDL_SetRenderClipRect(renderer, &local_clip);
                    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
                    SDL_RenderClear(renderer);

                    const SDL_Rect local_rect{0, 0, m_width, m_height};
                    const DrawHook& replace = m_drawHooks[static_cast<size_t>(DrawPhase::Replace)];
                    if (replace.set()) {
                        replace.callback(renderer, local_rect, local_clip, replace.userdata);
                    } else {
                        const DrawHook& before = m_drawHooks[static_cast<size_t>(DrawPhase::Before)];
                        const DrawHook& after = m_drawHooks[static_cast<size_t>(DrawPhase::After)];
                        if (before.set()) {
                            before.callback(renderer, local_rect, local_clip, before.userdata);
                        }
                        if (!wantsDirectRender()) {
                            draw(renderer);
                        } else {
                            drawDirect(renderer);
                        }
                        if (after.set()) {
                            after.callback(renderer, local_rect, local_clip, after.userdata);
                        }
                    }
                    SDL_SetRenderClipRect(renderer, nullptr);
                }

                SDL_SetRenderClipRect(renderer, &clipped_rect);
                SDL_Rect dst{abs_pos.x, abs_pos.y, m_width, m_height};
                RenderTexture(renderer, target, dst);
                SDL_DestroyTexture(target);
            }
            SDL_SetRenderClipRect(renderer, entryClipEnabled ? &entryClip : nullptr);
        } else {
            SDL_SetRenderClipRect(renderer, &clipped_rect);
            drawDirect(renderer);
            SDL_SetRenderClipRect(renderer, entryClipEnabled ? &entryClip : nullptr);
        }
        // Bez czyszczenia m_isDirty: direct-widget przerysowuje się co klatkę
        // z natury, flaga nie znaczy tu "cache aktualny".
    } else {
        if (m_isDirty) {
            renderToCache();
        }

        if (m_cachedTexture && getEffectiveOpacity() > 0.0f) {
            // Blit-time opacity (setOpacity/fadeOut): whole widget — frame,
            // fill, baked texture, text — fades as one via texture modulation.
            // Children of a non-rotated parent render separately and apply
            // their own (inherited) opacity in their own render() call.
            const Uint8 alphaMod = opacityToAlpha(getEffectiveOpacity());
            if (m_rotation != 0.0) {
                SDL_FRect dst_rect = SDLRectToFRect(abs_pos.x, abs_pos.y, m_width, m_height);
                SDL_FPoint center = m_rotationCenter.x >= 0
                    ? SDL_FPoint{static_cast<float>(m_rotationCenter.x), static_cast<float>(m_rotationCenter.y)}
                    : SDL_FPoint{static_cast<float>(m_width) / 2.0f, static_cast<float>(m_height) / 2.0f};
                // Clip = rotowany AABB ∩ clip przodków (policzony wyżej):
                // szanuje viewport (ScrollArea/WorldView), a nie ucina zwisu
                // rotacji poza własny oś-aligned rect. SDL tnie po aktywnym clipie.
                SDL_SetRenderClipRect(renderer, &clipped_rect);
                {
                    ScopedTextureAlpha contentAlpha(m_cachedTexture.get(), alphaMod);
                    SDL_RenderTextureRotated(renderer, m_cachedTexture.get(), nullptr, &dst_rect,
                                     m_rotation, &center, SDL_FLIP_NONE);
                }
                // Fokus rotuje się razem z treścią, ale z OSOBNEJ tekstury
                // (m_focusTexture) — zmiana fokusu nie unieważnia cache'a.
                if (hasKeyboardFocus() && wantsFocusOutline() && m_focusTexture) {
                    ScopedTextureAlpha focusAlpha(m_focusTexture.get(), alphaMod);
                    SDL_RenderTextureRotated(renderer, m_focusTexture.get(), nullptr, &dst_rect,
                                     m_rotation, &center, SDL_FLIP_NONE);
                }
                SDL_SetRenderClipRect(renderer, entryClipEnabled ? &entryClip : nullptr);
            } else {
                SDL_Rect src_rect;
                src_rect.x = clipped_rect.x - abs_pos.x;
                src_rect.y = clipped_rect.y - abs_pos.y;
                src_rect.w = clipped_rect.w;
                src_rect.h = clipped_rect.h;
                {
                    ScopedTextureAlpha contentAlpha(m_cachedTexture.get(), alphaMod);
                    RenderTexture(renderer, m_cachedTexture.get(), &src_rect, &clipped_rect);
                }
                if (hasKeyboardFocus() && wantsFocusOutline()) {
                    // Obrys fokusu rysowany bezpośrednio (poza cache'em) musi
                    // być cięty do tego samego clipped_rect co treść — inaczej
                    // wystaje poza viewport rodzica (ScrollArea/WorldView).
                    SDL_SetRenderClipRect(renderer, &clipped_rect);
                    renderFocusOverlay(renderer);
                    SDL_SetRenderClipRect(renderer, entryClipEnabled ? &entryClip : nullptr);
                }
            }
        }
    }

    SDL_Rect child_clip_rect = m_clip_children ? clipped_rect : parent_clip_rect;
    if (m_rotation == 0.0) {
        for (auto& child : m_children) {
            if (child->isVisible()) {
                child->render(renderer, child_clip_rect);
            }
        }
    } else {
        // Rotowany rodzic wpieka zwykłe dzieci we własną teksturę (patrz
        // renderToCache). Direct-dzieci rysują w absolutnych współrzędnych
        // co klatkę — nie da się ich wpiec, więc renderują się osobno
        // (bez rotacji; wcześniej były niewidzialne).
        for (auto& child : m_children) {
            if (child->isVisible() && child->wantsDirectRender()) {
                child->render(renderer, child_clip_rect);
            }
        }
    }

    // Niezmiennik clipa: każda gałąź, która zmienia clip (direct/hooki,
    // rotowany blit, obrys fokusu), przywraca clip wejściowy u siebie.
    // Dlatego render() NIE robi tu bezwarunkowego restore — w steady state
    // (cached blit) nie dotykamy clipa wcale, co eliminuje flush draw-callów
    // SDL per element. Publiczny render(renderer) przywraca viewport dla
    // zewnętrznych wywołań, a GUIManager::render() resetuje clip raz na klatkę.
}

void GUIElement::renderOverlay(SDL_Renderer* renderer) {
    // ContextMenu has no renderOverlay override of its own: its children
    // (the item panel) paint here in the overlay pass.
    if (getComponentTypeId() == ComponentType::ContextMenu) {
        render(renderer);
        return;
    }
    // No-op w bazie: obrys fokusu rysuje się już w normalnym passie render()
    // (przycięty do clipped_rect przodków — ScrollArea/WorldView). Poprzednie
    // render(renderer) dorysowywało TU CAŁY widget z fokusem bez clipa przodków,
    // więc outline wystawał poza viewport (WorldView/ScrollArea). Własny overlay
    // mają tylko widgety z treścią ponad hierarchią: TextInput/TextArea
    // (kursor/selekcja), StringGrid (edytor komórki), Cursor, CanvasPanel.
    (void)renderer;
}

void GUIElement::renderFocusOverlay(SDL_Renderer* renderer) {
    // Nie mylić z renderOverlay() (warstwa overlay-stacka: tooltip/menu).
    // Obrys fokusu klawiatury dla elementów NIEROTOWANYCH: rysowany poza
    // cache'em, co klatkę, w osiach ekranu. Rotowane elementy używają
    // m_focusTexture blitowanej z tą samą rotacją (patrz render).
    const Style& focusStyle = getComposedStyleRef(m_state);
    const auto abs_pos = getAbsolutePosition();
    // Focus outline fades together with the widget (direct draw, outside the
    // cache, so the effective opacity is applied to the color here).
    SDL_Color outline = constants::kFocusOutlineColor;
    const float eff = getEffectiveOpacity();
    if (eff < 1.0f) {
        outline.a = static_cast<Uint8>(static_cast<float>(outline.a) * eff);
    }
    drawRoundedRectBorder(renderer, SDLRectToFRect(abs_pos.x, abs_pos.y, m_width, m_height),
                          static_cast<float>(focusStyle.borderRadius.value_or(0)),
                          ColorToFColor(outline), 1.0f);
}

// Buduje m_focusTexture (sam obrys, lokalne współrzędne) albo ją czyści.
// Niezmiennik: tekstura istnieje wtedy i tylko wtedy, gdy element jest
// rotowany — nierotowane rysują obrys bezpośrednio (renderFocusOverlay).
void GUIElement::rebuildFocusTexture(SDL_Renderer* renderer) {
    if (m_rotation == 0.0 || !wantsFocusOutline()) {
        m_focusTexture.reset();
        return;
    }
    SharedTexture focusTex(SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                                              SDL_TEXTUREACCESS_TARGET, m_width, m_height),
                           SDLTextureDeleter());
    if (!focusTex) {
        m_focusTexture.reset();
        return;
    }
    SDL_SetTextureBlendMode(focusTex.get(), SDL_BLENDMODE_BLEND);
    {
        ScopedRenderTarget focusScope(renderer, focusTex.get());
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
        SDL_RenderClear(renderer);
        const Style& focusStyle = getComposedStyleRef(m_state);
        drawRoundedRectBorder(renderer, SDLRectToFRect(0, 0, m_width, m_height),
                              static_cast<float>(focusStyle.borderRadius.value_or(0)),
                              ColorToFColor(constants::kFocusOutlineColor), 1.0f);
    }
    m_focusTexture = std::move(focusTex);
}

void GUIElement::releaseCachedRenderTexture() {
    m_cachedTexture.reset();
    if (m_cacheKey == 0) {
        return; // private texture or no cache: nothing to release in the map
    }
    const uint64_t old = m_cacheKey;
    m_cacheKey = 0;
    // Weak-entry release: erases the entry only when no other widget holds it.
    m_manager.getTextureManager().releaseRenderCache(old);
}

void GUIElement::renderToCache() {
    if (!m_visible || m_width <= 0 || m_height <= 0) {
        releaseCachedRenderTexture();
        return;
    }

    SDL_Renderer* renderer = m_manager.getRenderer();

    if (canShareRenderCache() && m_rotation == 0.0) {
        const uint64_t key = buildRenderCacheKey();
        if (key != m_cacheKey || !m_cachedTexture) {
            // Acquire the new texture BEFORE dropping the old ref/key: another
            // widget may share either one, and release only erases expired
            // entries. Order matters — drop strong ref, then release key.
            SharedTexture fresh = m_manager.getTextureManager().renderCache(
                key, m_width, m_height, [this](SDL_Renderer* r) { draw(r); });
            if (m_cacheKey != 0) {
                const uint64_t old = m_cacheKey;
                m_cachedTexture.reset();
                m_cacheKey = 0;
                m_manager.getTextureManager().releaseRenderCache(old);
            } else {
                m_cachedTexture.reset();
            }
            m_cachedTexture = std::move(fresh);
            m_cacheKey = m_cachedTexture ? key : 0;
        }
        m_focusTexture.reset(); // nierotowany: obrys idzie bezpośrednio
        m_isDirty = false;
        return;
    }

    // Shared -> private transition: release the shared entry before creating
    // the private texture (m_cacheKey doubles as the private/shared marker).
    releaseCachedRenderTexture();
    SharedTexture tex(SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                                        SDL_TEXTUREACCESS_TARGET, m_width, m_height),
                      SDLTextureDeleter());
    if (!tex) {
        m_isDirty = false;
        return;
    }
    SDL_SetTextureBlendMode(tex.get(), SDL_BLENDMODE_BLEND);

    {
        ScopedRenderTarget targetScope(renderer, tex.get());

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
        SDL_RenderClear(renderer);

        draw(renderer);

        if (m_rotation != 0.0) {
            // Wpiekanie dzieci to kompozycja, nie rotacja cache'a.
            SDL_SetRenderTarget(renderer, nullptr);
            for (auto& child : m_children) {
                if (child->isVisible() && !child->wantsDirectRender() && child->m_isDirty) {
                    child->renderToCache();
                }
            }

            SDL_SetRenderTarget(renderer, tex.get());
            // Child opacity relative to this parent (not the full effective
            // chain): the parent's own modulation is applied again when this
            // baked texture is blitted in render(), so using the full chain
            // here would square the ancestors' contribution.
            const float parentEff = getEffectiveOpacity();
            for (auto& child : m_children) {
                if (child->isVisible() && !child->wantsDirectRender() && child->m_cachedTexture) {
                    SDL_Rect childDst = {child->m_x, child->m_y, child->m_width, child->m_height};
                    const float relEff =
                        (parentEff > 0.0f) ? child->getEffectiveOpacity() / parentEff : 0.0f;
                    const Uint8 childAlpha = opacityToAlpha(relEff);
                    {
                        ScopedTextureAlpha childMod(child->m_cachedTexture.get(), childAlpha);
                        RenderTexture(renderer, child->m_cachedTexture.get(), childDst);
                    }
                    // Fokus dziecka wpieka się razem z nim (jak jego treść) —
                    // obraca się potem sztywno z całym poddrzewem.
                    if (child->hasKeyboardFocus() && child->wantsFocusOutline() && child->m_focusTexture) {
                        ScopedTextureAlpha childFocusMod(child->m_focusTexture.get(), childAlpha);
                        RenderTexture(renderer, child->m_focusTexture.get(), childDst);
                    }
                }
            }
        }
    }

    // Obrys fokusu rotowanego trzymamy w osobnej teksturze (nie w cache'u
    // treści), więc zmiana fokusu go nie unieważnia. Odbudowa razem z cache'em
    // — te same inputy (rozmiar, styl) unieważniają oba.
    rebuildFocusTexture(renderer);

    m_cachedTexture = std::move(tex);
    m_isDirty = false;
}

void GUIElement::markDirty(bool cascadeToParents) {
    m_isDirty = true;
    if (cascadeToParents) {
        markBakedAncestorsDirty();
    }
}

void GUIElement::markDirtyRecursively() {
    m_isDirty = true;
    for (auto& child : m_children) {
        child->markDirtyRecursively();
    }
}


void GUIElement::markForDeletion() {
    if (m_isMarkedForDeletion) {
        return; // idempotent: count each element once
    }
    m_isMarkedForDeletion = true;
    clearHoverStateRecursive();
    if (hasMouseCapture()) {
        releaseMouse();
    }
    m_manager.notifyDeletionPending();
}

bool GUIElement::isMarkedForDeletion() const {
    return m_isMarkedForDeletion;
}
void GUIElement::cleanup() {
    for (const auto& child : m_children) {
        child->cleanup();
    }

    const auto initial_size = m_children.size();

    auto new_end = std::remove_if(m_children.begin(), m_children.end(),
                                  [](const std::unique_ptr<GUIElement>& element) {
        return element->isMarkedForDeletion();
    });

    m_children.erase(new_end, m_children.end());

    const auto removed_count = initial_size - m_children.size();
    if (removed_count > 0) {
        LOG_DEBUG("GUIElement::cleanup(): Removed %zu child elements.", removed_count);
        // Usunięcie dziecka odsłania cache rodzica (nienaruszony) — bez kaskady.
        markDirty(false);
        // Dock/Stack: zwolniona przestrzeń wraca do Fill/reszty od razu.
        if (m_layoutManager) {
            layoutChildren();
        }
        invalidateLayout();
    }
}

uint32_t GUIElement::startTimer(uint32_t delay, bool singleShot, std::function<void(GUIElement*)> callback) {
    return m_manager.getTimerManager()->addTimer(this, delay, singleShot, std::move(callback));
}

void GUIElement::stopTimer(uint32_t timerId) {
    m_manager.getTimerManager()->removeTimer(timerId);
}

// --- New styling API implementation ---

void GUIElement::setState(ElementState newState) {
    if (m_state == newState) {
        return;
    }

    const auto oldState = m_state;
    m_state = newState;

    // Interned references: identical composed styles are the same object,
    // so the address check settles most comparisons without a deep compare.
    const Style& oldStyle = getComposedStyleRef(oldState);
    const Style& newStyle = getComposedStyleRef(m_state);
    if (&oldStyle != &newStyle && oldStyle != newStyle) {
        LOG_DEBUG("Styles are different, marking dirty.");
        markDirty();
    }
}

void GUIElement::setStyle(ElementState state, Style style) {
    // Replaces (does not merge) the local style of this state, as before.
    editLocalStyle(state, [&style](Style& s) { s = std::move(style); });
}

void GUIElement::editLocalStyleImpl(ElementState state, const std::function<void(Style&)>& fn) {
    auto& reg = m_manager.getStyleRegistry();
    LocalStyleSet next = reg.copyDelta(m_styleDeltaId);
    const size_t idx = stateIndex(state);
    if (!next.has(idx)) {
        next.states[idx] = Style{};
        next.mask = static_cast<uint8_t>(next.mask | (1u << idx));
    }
    fn(next.states[idx]);
    const StyleDeltaId newId = reg.internDelta(next);
    if (newId != m_styleDeltaId) {
        reg.releaseDelta(m_styleDeltaId);
        m_styleDeltaId = newId;
    } else {
        reg.releaseDelta(newId);  // undo intern's extra ref
    }
    markDirty();
}

const Style& GUIElement::getComposedStyleRef(ElementState state) const {
    return m_manager.getStyleRegistry().composed(getComponentTypeId(), state, m_styleDeltaId);
}

Style GUIElement::getComposedStyle(ElementState state) const {
    return getComposedStyleRef(state);
}

void GUIElement::setBackgroundColor(ElementState state, SDL_Color color) {
    editLocalStyle(state, [color](Style& s) { s.backgroundColor = color; });
}

void GUIElement::setTextColor(ElementState state, SDL_Color color) {
    editLocalStyle(state, [color](Style& s) { s.textColor = color; });
}

void GUIElement::setTexture(ElementState state, SharedTexture texture) {
    editLocalStyle(state, [&texture](Style& s) { s.texture = std::move(texture); });
}
void GUIElement::setBorder(ElementState state, SDL_Color color, int width) {
    editLocalStyle(state, [color, width](Style& s) {
        s.borderColor = color;
        s.borderWidth = width;
    });
}
void GUIElement::setBorderRadius(ElementState state, int radius) {
    editLocalStyle(state, [radius](Style& s) { s.borderRadius = radius; });
}

void applyBevelToStyle(Style& style, BevelType type) {
    if (type == BevelType::Raised) {
        style.borderColorOuterTopLeft     = constants::kWin95Highlight;
        style.borderColorOuterBottomRight = constants::kWin95DarkShadow;
        style.borderColorInnerTopLeft     = constants::kWin95Light;
        style.borderColorInnerBottomRight = constants::kWin95Shadow;
    } else {
        style.borderColorOuterTopLeft     = constants::kWin95Shadow;
        style.borderColorOuterBottomRight = constants::kWin95Highlight;
        style.borderColorInnerTopLeft     = constants::kWin95DarkShadow;
        style.borderColorInnerBottomRight = constants::kWin95Light;
    }
}

void GUIElement::setBevel(ElementState state, BevelType type) {
    editLocalStyle(state, [type](Style& s) { applyBevelToStyle(s, type); });
}

void GUIElement::setThumbColor(ElementState state, SDL_Color color) {
    editLocalStyle(state, [color](Style& s) { s.thumbColor = color; });
}

void GUIElement::setFillColor(ElementState state, SDL_Color color) {
    editLocalStyle(state, [color](Style& s) { s.fillColor = color; });
}

void GUIElement::setOpacity(float opacity) {
    const float clamped = std::clamp(opacity, 0.0f, 1.0f);
    if (clamped == m_opacity) {
        return;
    }
    m_opacity = clamped;
    // Blit-time only: own cache stays valid (no markDirty — a 200 ms fade
    // must not rebuild the texture every frame). Rotated ancestors bake this
    // element into their own texture, so they must re-composite.
    markBakedAncestorsDirty();
}

float GUIElement::getEffectiveOpacity() const {
    float eff = m_opacity;
    for (const GUIElement* p = m_parent; p != nullptr; p = p->m_parent) {
        eff *= p->m_opacity;
        if (eff <= 0.0f) {
            return 0.0f;
        }
    }
    return eff;
}

void GUIElement::fadeOut(uint32_t durationMs, std::function<void()> onComplete,
                         std::function<float(float)> easing) {
    if (!easing) {
        easing = Easing::linear;
    }
    if (durationMs == 0) {
        setOpacity(0.0f);
        if (onComplete) {
            onComplete();
        }
        return;
    }
    // Chained single-shot ticks (not AnimationManager raw pointers, not a
    // repeating timer): the ElementRef goes null when the element is deleted
    // mid-fade and the chain simply stops — no dangling writes, no cancel.
    ElementRef<GUIElement> ref = m_manager.makeRef(this);
    const Uint64 startTime = SDL_GetTicks();
    const float startOpacity = m_opacity;
    auto tick = std::make_shared<std::function<void()>>();
    constexpr uint32_t kFadeTickMs = 16;
    *tick = [ref, startTime, startOpacity, durationMs, onComplete, easing, tick]() {
        GUIElement* self = ref.get();
        if (!self) {
            return; // Deleted mid-fade: stop chaining.
        }
        const Uint64 now = SDL_GetTicks();
        const float t = static_cast<float>(now - startTime) / static_cast<float>(durationMs);
        if (t >= 1.0f) {
            self->setOpacity(0.0f);
            if (onComplete) {
                // Runs on the update() thread. markForDeletion() here is safe:
                // it only flags; cleanup() erases after the frame.
                onComplete();
            }
            return;
        }
        self->setOpacity(startOpacity * (1.0f - easing(t)));
        self->getManager().after(kFadeTickMs, *tick);
    };
    m_manager.after(kFadeTickMs, *tick);
}

void GUIElement::fadeOutAndDelete(uint32_t durationMs, std::function<float(float)> easing) {
    setEnabled(false);
    if (hasKeyboardFocus()) {
        m_manager.setKeyboardFocus(nullptr);
    }
    ElementRef<GUIElement> ref = m_manager.makeRef(this);
    fadeOut(durationMs, [ref]() {
        if (GUIElement* self = ref.get()) {
            self->markForDeletion();
        }
    }, std::move(easing));
}

void drawBevelFrame(SDL_Renderer* renderer, SDL_Rect rect, int thickness, SDL_Color topLeftColor, SDL_Color bottomRightColor) {
    SetDrawColor(renderer, topLeftColor);
    RenderFillRect(renderer, SDL_Rect{rect.x, rect.y, rect.w, thickness});
    RenderFillRect(renderer, SDL_Rect{rect.x, rect.y + thickness, thickness, rect.h - 2 * thickness});
    SetDrawColor(renderer, bottomRightColor);
    RenderFillRect(renderer, SDL_Rect{rect.x + rect.w - thickness, rect.y, thickness, rect.h});
    RenderFillRect(renderer, SDL_Rect{rect.x, rect.y + rect.h - thickness, rect.w, thickness});
}

void drawStyleBevel(SDL_Renderer* renderer, SDL_Rect rect, const Style& style) {
    constexpr int kBevelThickness = 1;
    if (style.borderColorOuterTopLeft && style.borderColorOuterBottomRight && rect.w >= 2 * kBevelThickness &&
        rect.h >= 2 * kBevelThickness) {
        drawBevelFrame(renderer, rect, kBevelThickness, *style.borderColorOuterTopLeft, *style.borderColorOuterBottomRight);
    }

    SDL_Rect inner{rect.x + kBevelThickness, rect.y + kBevelThickness, rect.w - 2 * kBevelThickness,
                   rect.h - 2 * kBevelThickness};
    if (style.borderColorInnerTopLeft && style.borderColorInnerBottomRight && inner.w >= 2 * kBevelThickness &&
        inner.h >= 2 * kBevelThickness) {
        drawBevelFrame(renderer, inner, kBevelThickness, *style.borderColorInnerTopLeft, *style.borderColorInnerBottomRight);
    }
}

void GUIElement::drawBackgroundAndBorder(SDL_Renderer* renderer) {
    const Style& style = getComposedStyleRef(m_state);
    int radius = style.borderRadius.value_or(0);
    SDL_FRect frect = SDLRectToFRect(0, 0, m_width, m_height);
    float fradius = static_cast<float>(radius);

    if (style.backgroundColor && style.backgroundColor->a > 0) {
        drawRoundedFilledRect(renderer, frect, fradius, ColorToFColor(*style.backgroundColor));
    }

    if (style.texture.has_value()) {
        SDL_FRect texRect = SDLRectToFRect(0, 0, m_width, m_height);
        drawRoundedTexturedRect(renderer, texRect, fradius, style.texture.value().get());
    }

    drawResolvedBorder(renderer, SDL_Rect{0, 0, m_width, m_height}, style, supportsBevel());
}

void drawResolvedBorder(SDL_Renderer* renderer, SDL_Rect rect, const Style& style, bool withBevel) {
    // The 3D bevel takes priority over a plain border; it is drawn sharp — Win95 has no rounded corners.
    if (withBevel && style.hasBevel()) {
        drawStyleBevel(renderer, rect, style);
        return;
    }
    if (style.borderColor && style.borderWidth && *style.borderWidth > 0) {
        SDL_FRect frect = SDLRectToFRect(rect.x, rect.y, rect.w, rect.h);
        drawRoundedRectBorder(renderer, frect, static_cast<float>(style.borderRadius.value_or(0)),
                              ColorToFColor(*style.borderColor), static_cast<float>(*style.borderWidth));
    }
}

SDL_Color effectiveThumbColor(const Style& style, SDL_Color fallback) {
    if (style.thumbColor) return *style.thumbColor;
    if (style.borderColor) return *style.borderColor;
    return fallback;
}

SDL_Color effectiveFillColor(const Style& style, SDL_Color fallback) {
    if (style.fillColor) return *style.fillColor;
    if (style.borderColor) return *style.borderColor;
    return fallback;
}

uint64_t GUIElement::buildRenderCacheKey() const {
    uint64_t h = 1469598103934665603ULL;
    auto mix = [&h](uint64_t v) {
        h ^= v;
        h *= 1099511628211ULL;
    };

    // Interned type ID: O(1), no string hashing. Identical widgets share
    // the same key prefix and thus the same global cache entry (1 texture).
    mix(static_cast<uint64_t>(getComponentTypeId()));
    mix(static_cast<uint64_t>(m_width));
    mix(static_cast<uint64_t>(m_height));
    mix(static_cast<uint64_t>(m_state));

    // The composed style's hash is precomputed by the registry when the
    // interned entry is created (same fields/mixing as the inline version
    // this replaced) — no Style copy, no per-field hashing per key build.
    mix(m_manager.getStyleRegistry().composedHash(getComponentTypeId(), m_state, m_styleDeltaId));

    mix(getRenderCacheKeySuffix());
    return h;
}

size_t GUIElement::countDescendants() const {
    size_t count = m_children.size();
    for (const auto& child : m_children) {
        count += child->countDescendants();
    }
    return count;
}

bool GUIElement::canGetKeyboardFocus() const {
    return m_canGetKeyboardFocus;
}

void GUIElement::setCanGetKeyboardFocus(bool canFocus) {
    m_canGetKeyboardFocus = canFocus;
}

bool GUIElement::hasKeyboardFocus() const {
    return m_manager.getKeyboardFocus() == this;
}

void GUIElement::captureMouse() {
    m_manager.captureMouse(this);
}

void GUIElement::captureMouse(bool moveOutside, bool autoReleaseOnUp) {
    m_manager.captureMouse(this, moveOutside, autoReleaseOnUp);
}

void GUIElement::releaseMouse() {
    if (m_manager.getMouseCapture() == this) {
        m_manager.releaseMouse();
    }
}

bool GUIElement::hasMouseCapture() const {
    return m_manager.getMouseCapture() == this;
}

void GUIElement::onFocusGained() {
    markDirty();
}

void GUIElement::onFocusLost() {
    markDirty();
}

GUIElement* GUIElement::findElementAt(int x, int y) {
    if (!m_visible || !contains(x, y)) {
        return nullptr;
    }

    for (auto it = m_children.rbegin(); it != m_children.rend(); ++it) {
        if (auto* found = (*it)->findElementAt(x, y)) {
            return found;
        }
    }

    return this;
}

// === Layout pass implementation ===

void GUIElement::setAnchor(const Anchor& anchor) {
    if (m_anchor.h == anchor.h && m_anchor.v == anchor.v &&
        m_anchor.left == anchor.left && m_anchor.top == anchor.top &&
        m_anchor.right == anchor.right && m_anchor.bottom == anchor.bottom) {
        return;
    }
    m_anchor = anchor;
    // Apply immediately. The common pattern is create<T>() (which runs the
    // layout pass inside addElement) followed by setAnchor(), so without this
    // the element would keep its constructor coordinates until the next
    // resize. Top-levels are placed against the viewport; children defer to
    // their parent's layout (which may be AnchorLayout, DockLayout, ...).
    if (m_isTopLevel) {
        const Viewport viewport = m_manager.getViewport();
        updateLayout(viewport.width, viewport.height);
    } else if (m_parent) {
        m_parent->layoutChildren();
    }
    invalidateLayout();
}

void GUIElement::setDock(Dock dock) {
    if (m_dock == dock) {
        return;
    }
    m_dock = dock;
    // Treść się nie zmienia (ten sam cache), tylko geometria rodzeństwa —
    // tani re-layout rodzica (O(n), bez alokacji).
    if (m_parent) {
        m_parent->layoutChildren();
    }
    invalidateLayout();
}

void GUIElement::setLayoutManager(std::unique_ptr<ILayoutManager> manager) {
    m_layoutManager = std::move(manager);
    layoutChildren();
    invalidateLayout();
}

void GUIElement::layoutChildren() {
    // Guard re-entrant arrangement (a layout manager or widget setter that
    // resizes the container from inside its own pass): defer via dirty flag.
    if (m_inLayoutArrange) {
        m_layoutDirty = true;
        return;
    }
    m_inLayoutArrange = true;
    // Default pass: AnchorLayout arranges every child per its own Anchor
    // and recurses. Containers with internal geometry override this.
    if (m_layoutManager) {
        m_layoutManager->arrange(*this);
    } else {
        static AnchorLayout defaultLayout;
        defaultLayout.arrange(*this);
    }
    m_inLayoutArrange = false;
}

void GUIElement::invalidateLayout() {
    for (GUIElement* node = this; node != nullptr; node = node->m_parent) {
        node->m_layoutDirty = true;
    }
    GUIElement* root = this;
    while (root->m_parent) {
        root = root->m_parent;
    }
    if (root->m_isTopLevel) {
        m_manager.notifyLayoutDirty(root);
    }
}

void GUIElement::clearLayoutDirtyRecursive() {
    m_layoutDirty = false;
    for (auto& child : m_children) {
        child->clearLayoutDirtyRecursive();
    }
}

void GUIElement::updateLayout(int parentWidth, int parentHeight) {
    // Place self against the parent rect, then arrange children.
    // Runs unconditionally (also for anchor-less parents) so resize always
    // propagates down the whole subtree.
    const int wBefore = m_width;
    const int hBefore = m_height;
    AnchorLayout::place(*this, parentWidth, parentHeight);

    // place() → setSize() already ran layoutChildren() when our size changed;
    // otherwise arrange children explicitly (position-only or anchor-less pass).
    if (m_width == wBefore && m_height == hBefore) {
        layoutChildren();
    }
}
