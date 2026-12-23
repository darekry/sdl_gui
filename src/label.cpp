#include "label.hpp"
#include "gui_manager.hpp"
#include "gui.hpp"
#include "constants.hpp"
#include "utf8_utils.hpp"


namespace {

std::vector<std::string> splitLines(std::string_view text) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (true) {
        size_t end = text.find('\n', start);
        if (end == std::string_view::npos) {
            lines.emplace_back(text.substr(start));
            break;
        }
        lines.emplace_back(text.substr(start, end - start));
        start = end + 1;
    }
    for (auto& line : lines) {
        while (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
    }
    return lines;
}

SharedFont resolveFont(GUIManager& manager, const Style& resolvedStyle, int labelFontSize) {
    int font_size = labelFontSize > 0 ? labelFontSize : (resolvedStyle.fontSize.value_or(manager.getTheme().getDefaultStyle().fontSize.value_or(16)));
    return manager.getFontManager().loadFont(resolvedStyle.fontName.value_or(constants::kDefaultFontPath), font_size);
}

int measureWidth(TTF_Font* font, std::string_view text) {
    if (text.empty()) {
        return 0;
    }
    int width = 0, height = 0;
    if (!TTF_GetStringSize(font, text.data(), text.size(), &width, &height)) {
        return 0;
    }
    return width;
}

bool isWrapSpace(char c) {
    return c == ' ' || c == '\t';
}

void hardBreakWord(std::string_view word, TTF_Font* font, int maxWidth,
                   std::vector<std::string>& out, std::string& carry) {
    const size_t totalChars = utf8::charCount(word);
    if (totalChars == 0) {
        return;
    }
    size_t charOffset = 0;
    while (charOffset < totalChars) {
        size_t lo = 1;
        size_t hi = totalChars - charOffset;
        size_t best = 1;
        while (lo <= hi) {
            const size_t mid = lo + (hi - lo) / 2;
            std::string candidate = utf8::substrChars(word, charOffset, mid);
            if (measureWidth(font, candidate) <= maxWidth) {
                best = mid;
                lo = mid + 1;
            } else {
                hi = mid - 1;
            }
        }
        std::string chunk = utf8::substrChars(word, charOffset, best);
        charOffset += best;
        if (charOffset < totalChars) {
            out.push_back(std::move(chunk));
        } else {
            carry = std::move(chunk);
        }
    }
}

void wrapParagraph(std::string_view paragraph, TTF_Font* font, int maxWidth,
                   std::vector<std::string>& out) {
    if (paragraph.empty()) {
        out.emplace_back();
        return;
    }
    if (measureWidth(font, paragraph) <= maxWidth) {
        out.emplace_back(paragraph);
        return;
    }
    bool hasWord = false;
    for (char c : paragraph) {
        if (!isWrapSpace(c)) {
            hasWord = true;
            break;
        }
    }
    if (!hasWord) {
        std::string carry;
        hardBreakWord(paragraph, font, maxWidth, out, carry);
        if (!carry.empty()) {
            out.push_back(std::move(carry));
        }
        return;
    }

    size_t i = 0;
    const size_t n = paragraph.size();
    std::string current;
    while (i < n) {
        const size_t gapStart = i;
        while (i < n && isWrapSpace(paragraph[i])) {
            ++i;
        }
        const std::string_view gap = paragraph.substr(gapStart, i - gapStart);

        const size_t wordStart = i;
        while (i < n && !isWrapSpace(paragraph[i])) {
            ++i;
        }
        const std::string_view word = paragraph.substr(wordStart, i - wordStart);

        if (word.empty()) {
            if (!current.empty()) {
                std::string test = current;
                test.append(gap);
                if (measureWidth(font, test) <= maxWidth) {
                    current = std::move(test);
                }
                out.push_back(std::move(current));
                current.clear();
            }
            break;
        }

        if (current.empty()) {
            if (measureWidth(font, word) <= maxWidth) {
                current.assign(word);
            } else {
                hardBreakWord(word, font, maxWidth, out, current);
            }
        } else {
            std::string candidate = current;
            candidate.append(gap);
            candidate.append(word);
            if (measureWidth(font, candidate) <= maxWidth) {
                current = std::move(candidate);
            } else {
                out.push_back(std::move(current));
                current.clear();
                if (measureWidth(font, word) <= maxWidth) {
                    current.assign(word);
                } else {
                    hardBreakWord(word, font, maxWidth, out, current);
                }
            }
        }
    }
    if (!current.empty()) {
        out.push_back(std::move(current));
    } else if (out.empty()) {
        out.emplace_back();
    }
}

struct LabelMetrics {
    std::vector<std::string> lines;
    int width = 0;
    int height = 0;
};

LabelMetrics computeMetrics(std::string_view text, TTF_Font* font, int wrapWidth) {
    LabelMetrics metrics;
    metrics.lines = splitLines(text);
    const bool wrapActive = wrapWidth > 0;

    if (!wrapActive) {
        if (metrics.lines.size() <= 1) {
            int textWidth = 0, textHeight = 0;
            if (!TTF_GetStringSize(font, text.data(), text.size(), &textWidth, &textHeight)) {
                LOG_DEBUG("Label: TTF_GetStringSize failed: %s", SDL_GetError());
                textWidth = textHeight = 0;
            }
            metrics.width = textWidth;
            metrics.height = textHeight;
            return metrics;
        }
        int lineHeight = TTF_GetFontHeight(font);
        int maxWidth = 0;
        for (const auto& line : metrics.lines) {
            if (line.empty()) {
                continue;
            }
            int textWidth = 0, textHeight = 0;
            if (TTF_GetStringSize(font, line.c_str(), line.length(), &textWidth, &textHeight)) {
                maxWidth = std::max(maxWidth, textWidth);
            } else {
                LOG_DEBUG("Label: TTF_GetStringSize failed: %s", SDL_GetError());
            }
        }
        metrics.width = maxWidth;
        metrics.height = static_cast<int>(metrics.lines.size()) * lineHeight;
        return metrics;
    }

    std::vector<std::string> wrapped;
    wrapped.reserve(metrics.lines.size());
    for (const auto& paragraph : metrics.lines) {
        wrapParagraph(paragraph, font, wrapWidth, wrapped);
    }
    int maxWidth = 0;
    for (const auto& line : wrapped) {
        maxWidth = std::max(maxWidth, measureWidth(font, line));
    }
    metrics.lines = std::move(wrapped);
    metrics.width = std::min(maxWidth, wrapWidth);
    metrics.height = static_cast<int>(metrics.lines.size()) * TTF_GetFontHeight(font);
    return metrics;
}

} // namespace

void Label::recalculateSize() {
    if (m_text.empty()) {
        m_lines.clear();
        setSize(0, 0);
        return;
    }
    const auto& resolvedStyle = getComposedStyleRef(m_state);
    auto font = resolveFont(m_manager, resolvedStyle, m_font_size);
    if (!font) {
        m_lines = splitLines(m_text);
        return;
    }

    LabelMetrics metrics = computeMetrics(m_text, font.get(), m_wrap_width);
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
    auto font = resolveFont(m_manager, resolvedStyle, m_font_size);
    if (!font) {
        return LayoutSize{0, 0};
    }
    int effectiveWrap = m_wrap_width;
    if (maxWidth > 0) {
        effectiveWrap = (effectiveWrap > 0) ? std::min(effectiveWrap, maxWidth) : maxWidth;
    }
    LabelMetrics metrics = computeMetrics(m_text, font.get(), effectiveWrap);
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

    auto font = resolveFont(m_manager, resolvedStyle, m_font_size);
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
