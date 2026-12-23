#include "text_layout.hpp"

#include "constants.hpp"
#include "font_manager.hpp"
#include "gui_manager.hpp"
#include "utf8_utils.hpp"

#include "std.hpp"

namespace {

int measureWidth(TTF_Font* font, std::string_view text) {
    if (text.empty()) {
        return 0;
    }
    int width = 0;
    int height = 0;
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
            const std::string candidate = utf8::substrChars(word, charOffset, mid);
            if (measureWidth(font, candidate) <= maxWidth) {
                best = mid;
                lo = mid + 1;
            } else {
                if (mid == 0) {
                    break;
                }
                hi = mid - 1;
            }
        }
        const std::string chunk = utf8::substrChars(word, charOffset, best);
        charOffset += best;
        if (charOffset < totalChars) {
            out.push_back(chunk);
        } else {
            carry = chunk;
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

    std::string current;
    size_t i = 0;
    const size_t n = paragraph.size();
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
                std::string candidate = current;
                candidate.append(gap);
                if (measureWidth(font, candidate) <= maxWidth) {
                    current = std::move(candidate);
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

} // namespace

namespace text_layout {

std::vector<std::string> splitLines(std::string_view text) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (true) {
        const size_t end = text.find('\n', start);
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

Metrics computeMetrics(std::string_view text, TTF_Font* font, int wrapWidth) {
    Metrics result;
    if (!font) {
        result.lines = splitLines(text);
        return result;
    }
    std::vector<std::string> paragraphs = splitLines(text);

    if (wrapWidth <= 0) {
        result.lines = std::move(paragraphs);
        const int lineHeight = TTF_GetFontHeight(font);
        int maxWidth = 0;
        for (const std::string& line : result.lines) {
            maxWidth = std::max(maxWidth, measureWidth(font, line));
        }
        if (result.lines.size() == 1) {
            int w = 0;
            int h = 0;
            if (TTF_GetStringSize(font, text.data(), text.size(), &w, &h)) {
                result.width = w;
                result.height = h;
                return result;
            }
        }
        result.width = maxWidth;
        result.height = static_cast<int>(result.lines.size()) * lineHeight;
        return result;
    }

    result.lines.reserve(paragraphs.size());
    for (const std::string& paragraph : paragraphs) {
        wrapParagraph(paragraph, font, wrapWidth, result.lines);
    }
    if (result.lines.empty()) {
        result.lines.emplace_back();
    }
    const int lineHeight = TTF_GetFontHeight(font);
    int maxWidth = 0;
    for (const std::string& line : result.lines) {
        maxWidth = std::max(maxWidth, measureWidth(font, line));
    }
    result.width = std::min(wrapWidth, maxWidth);
    result.height = static_cast<int>(result.lines.size()) * lineHeight;
    return result;
}

} // namespace text_layout

SharedFont resolveStyleFont(GUIManager& manager, const Style& style,
                            int overrideSize, std::string_view overridePath) {
    const int fontSize = overrideSize > 0
        ? overrideSize
        : style.fontSize.value_or(
              manager.getTheme().getDefaultStyle().fontSize.value_or(16));
    if (fontSize <= 0) {
        return nullptr;
    }
    const std::string path = !overridePath.empty()
        ? std::string(overridePath)
        : style.fontName.value_or(constants::kDefaultFontPath);
    return manager.getFontManager().loadFont(path, fontSize);
}
