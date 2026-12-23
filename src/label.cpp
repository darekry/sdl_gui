#include "label.hpp"
#include "gui_manager.hpp"
#include "gui.hpp"
#include "constants.hpp"
#include "text_layout.hpp"

void Label::recalculateSize() {
    if (m_text.empty()) {
        m_lines.clear();
        setSize(0, 0);
        return;
    }
    const auto& resolvedStyle = getComposedStyleRef(m_state);
    auto font = resolveStyleFont(m_manager, resolvedStyle, m_font_size);
    if (!font) {
        m_lines = text_layout::splitLines(m_text);
        return;
    }

    text_layout::Metrics metrics = text_layout::computeMetrics(m_text, font.get(), m_wrap_width);
    m_lines = std::move(metrics.lines);
    int newWidth = metrics.width;
    int newHeight = metrics.height;
    if (m_wrap_width > 0 && !m_auto_height) {
        newHeight = m_height;
    }
    setSize(newWidth, newHeight);
}

Label::Label(GUIManager& manager, int x, int y, std::string_view text, int font_size)
    : GUIElement(manager, x, y, 0, 0), m_text(text), m_font_size(font_size) {
    recalculateSize();
    markDirty();
}

void Label::setText(std::string_view text) {
    if (m_text != text) {
        m_text = text;
        recalculateSize();
        markDirty();
    }
}

void Label::setFontSize(int font_size) {
    if (m_font_size != font_size) {
        m_font_size = font_size;
        recalculateSize();
        markDirty();
    }
}

void Label::setWrapWidth(int wrap_width) {
    if (m_wrap_width != wrap_width) {
        m_wrap_width = wrap_width;
        recalculateSize();
        markDirty();
    }
}

void Label::setAutoHeight(bool enabled) {
    if (m_auto_height != enabled) {
        m_auto_height = enabled;
        recalculateSize();
        markDirty();
    }
}

LayoutSize Label::getPreferredSize(int maxWidth) const {
    if (m_text.empty()) {
        return LayoutSize{0, 0};
    }
    const auto& resolvedStyle = getComposedStyleRef(m_state);
    auto font = resolveStyleFont(m_manager, resolvedStyle, m_font_size);
    if (!font) {
        return LayoutSize{0, 0};
    }
    int effectiveWrap = m_wrap_width;
    if (maxWidth > 0) {
        effectiveWrap = (effectiveWrap > 0) ? std::min(effectiveWrap, maxWidth) : maxWidth;
    }
    text_layout::Metrics metrics = text_layout::computeMetrics(m_text, font.get(), effectiveWrap);
    return LayoutSize{metrics.width, metrics.height};
}

void Label::draw(SDL_Renderer* renderer) {
    if (m_text.empty()) {
        return;
    }

    const auto& resolvedStyle = getComposedStyleRef(m_state);
    if (!resolvedStyle.textColor.has_value()) {
        LOG_DEBUG("no text color");
        return;
    }

    auto font = resolveStyleFont(m_manager, resolvedStyle, m_font_size);
    if (!font) {
        LOG_DEBUG("no font");
        return;
    }

    auto& textureManager = m_manager.getTextureManager();

    auto alignX = [this](int contentWidth) {
        switch (m_h_align) {
            case TextHAlign::Center: return (m_width - contentWidth) / 2;
            case TextHAlign::Right:  return m_width - contentWidth;
            case TextHAlign::Left:
            default:                 return 0;
        }
    };

    if (m_lines.size() <= 1 && m_wrap_width <= 0) {
        auto textTexture = textureManager.createTextureFromText(m_text, font, resolvedStyle.textColor.value());
        if (!textTexture) {
            LOG_DEBUG("no shared texture");
            return;
        }

        const int texW = TextureWidth(textTexture.get());
        const int texH = TextureHeight(textTexture.get());
        int y = 0;
        if (m_v_align == TextVAlign::Middle) {
            y = (m_height - texH) / 2;
        } else if (m_v_align == TextVAlign::Bottom) {
            y = m_height - texH;
        }
        SDL_Rect dstRect = {alignX(texW), y, texW, texH};
        RenderTexture(renderer, textTexture.get(), dstRect);
        return;
    }

    int lineHeight = TTF_GetFontHeight(font.get());
    // Multi-line block: vertical alignment applies to the whole block.
    const int blockHeight = static_cast<int>(m_lines.size()) * lineHeight;
    int blockY = 0;
    if (m_v_align == TextVAlign::Middle) {
        blockY = (m_height - blockHeight) / 2;
    } else if (m_v_align == TextVAlign::Bottom) {
        blockY = m_height - blockHeight;
    }

    SDL_Color textColor = resolvedStyle.textColor.value();
    int yOffset = blockY;
    for (const auto& line : m_lines) {
        if (!line.empty()) {
            auto lineTexture = textureManager.createTextureFromText(line, font, textColor);
            if (lineTexture) {
                const int texW = TextureWidth(lineTexture.get());
                SDL_Rect dstRect = {alignX(texW), yOffset, texW, TextureHeight(lineTexture.get())};
                RenderTexture(renderer, lineTexture.get(), dstRect);
            } else {
                LOG_DEBUG("no shared texture");
            }
        }
        yOffset += lineHeight;
    }
}
