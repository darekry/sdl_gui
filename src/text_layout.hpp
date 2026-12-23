#pragma once

#include <SDL3_ttf/SDL_ttf.h>

#include "font_manager.hpp"
#include "style.hpp"

#include "std.hpp"

class GUIManager;

namespace text_layout {

struct Metrics {
    std::vector<std::string> lines;
    int width = 0;
    int height = 0;
};

// Splits raw text into paragraphs/lines on '\n', stripping a trailing '\r'
// per line (CRLF). Empty text yields one empty line.
[[nodiscard]] std::vector<std::string> splitLines(std::string_view text);

// Shared text layout: splits paragraphs and, when wrapWidth > 0, greedily
// wraps words preserving spaces/tabs and hard-breaking over-long words on
// UTF-8 character boundaries.
[[nodiscard]] Metrics computeMetrics(std::string_view text, TTF_Font* font, int wrapWidth);

} // namespace text_layout

// Resolves style.fontName/fontSize (with optional explicit overrides) through
// the manager's font cache. Shared by Label, TextArea, Canvas2D text and
// dialog title bars.
[[nodiscard]] SharedFont resolveStyleFont(GUIManager& manager, const Style& style,
                                          int overrideSize = -1,
                                          std::string_view overridePath = {});
