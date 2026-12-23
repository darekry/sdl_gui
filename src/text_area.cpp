#include "text_area.hpp"
#include "gui_manager.hpp"
#include "context_menu.hpp"
#include "texture_manager.hpp"
#include "utf8_utils.hpp"
#include "constants.hpp"

#include "std.hpp"

namespace {
constexpr int kTextPadding = 2;
constexpr int kScrollbarWidth = 10;
constexpr int kScrollbarMinThumb = 16;
constexpr int kScrollbarMargin = 2;
constexpr int kDefaultThemeFontSize = 16;
}  // namespace

TextArea::TextArea(GUIManager& manager, int x, int y, int w, int h, std::string_view font_path, int font_size)
    : TextEditable(manager, x, y, w, h), m_font_path(font_path), m_font_size(font_size) {
    initialize();
}

TextArea::TextArea(GUIManager& manager, int x, int y, int w, int h)
    : TextEditable(manager, x, y, w, h), m_font_size(kDefaultThemeFontSize), m_use_theme_font(true) {
    initialize();
}

void TextArea::initialize() {
    effectiveFont();
    m_needs_texture_update = true;
    m_text_offset_x = 0;
    m_lines.emplace_back("");
}

std::string TextArea::getFontPath() const {
    if (!m_use_theme_font) {
        return m_font_path;
    }
    const auto& style = getComposedStyleRef(m_state);
    if (style.fontName.has_value()) {
        return *style.fontName;
    }
    return constants::kDefaultFontPath;
}

int TextArea::getFontSize() const {
    if (!m_use_theme_font) {
        return m_font_size;
    }
    const auto& style = getComposedStyleRef(m_state);
    if (style.fontSize.has_value()) {
        return *style.fontSize;
    }
    return kDefaultThemeFontSize;
}

SharedFont TextArea::effectiveFont() {
    const std::string path = getFontPath();
    const int size = getFontSize();
    if (path != m_resolved_font_path || size != m_resolved_font_size) {
        m_resolved_font_path = path;
        m_resolved_font_size = size;
        m_needs_texture_update = true;
    }
    return m_manager.getFontManager().loadFont(m_resolved_font_path, m_resolved_font_size);
}

int TextArea::scrollbarGutter() const {
    return m_scrollbar_enabled ? kScrollbarWidth : 0;
}

int TextArea::contentWidth() const {
    return std::max(0, m_width - 2 * kTextPadding - scrollbarGutter());
}

int TextArea::contentHeight(int lineHeight) const {
    return static_cast<int>(m_lines.size()) * lineHeight;
}

int TextArea::scrollRangeForLayout(int lineHeight) const {
    const int viewport = std::max(0, m_height - 2 * kTextPadding);
    return std::max(0, contentHeight(lineHeight) - viewport);
}

int TextArea::getScrollRange() const {
    auto* self = const_cast<TextArea*>(this);
    self->ensureLayout();
    auto font = self->m_manager.getFontManager().loadFont(self->m_resolved_font_path, self->m_resolved_font_size);
    if (!font) {
        return 0;
    }
    return self->scrollRangeForLayout(TTF_GetFontHeight(font.get()));
}

int TextArea::getScrollOffset() const {
    auto* self = const_cast<TextArea*>(this);
    self->ensureLayout();
    return -self->m_scroll_offset_y;
}

void TextArea::setScrollOffset(int offset) {
    ensureLayout();
    auto font = effectiveFont();
    if (!font) {
        return;
    }
    const int range = scrollRangeForLayout(TTF_GetFontHeight(font.get()));
    const int clamped = std::clamp(offset, 0, range);
    if (-clamped != m_scroll_offset_y) {
        m_scroll_offset_y = -clamped;
        markDirty();
    }
}

void TextArea::clampScroll() {
    auto font = effectiveFont();
    if (!font) {
        return;
    }
    const int range = scrollRangeForLayout(TTF_GetFontHeight(font.get()));
    m_scroll_offset_y = -std::clamp(-m_scroll_offset_y, 0, range);
}

void TextArea::setScrollbarVisible(bool visible) {
    const bool enabled = visible;
    const bool forced = visible;
    if (m_scrollbar_enabled != enabled || m_scrollbar_forced != forced) {
        m_scrollbar_enabled = enabled;
        m_scrollbar_forced = forced;
        markNeedsUpdate();
    }
}

bool TextArea::isScrollbarVisible() const {
    auto* self = const_cast<TextArea*>(this);
    self->ensureLayout();
    if (!self->m_scrollbar_enabled) {
        return false;
    }
    if (self->m_scrollbar_forced) {
        return true;
    }
    auto font = self->m_manager.getFontManager().loadFont(self->m_resolved_font_path, self->m_resolved_font_size);
    if (!font) {
        return false;
    }
    return self->scrollRangeForLayout(TTF_GetFontHeight(font.get())) > 0;
}

SDL_Rect TextArea::getScrollbarTrackRect() const {
    const int width = kScrollbarWidth;
    const int height = std::max(0, m_height - 2 * kScrollbarMargin);
    return SDL_Rect{m_width - width - kScrollbarMargin, kScrollbarMargin, width, height};
}

SDL_Rect TextArea::getScrollbarThumbRect() const {
    const SDL_Rect track = getScrollbarTrackRect();
    if (track.h <= 0) {
        return SDL_Rect{track.x, track.y, track.w, 0};
    }
    auto* self = const_cast<TextArea*>(this);
    self->ensureLayout();
    auto font = self->m_manager.getFontManager().loadFont(self->m_resolved_font_path, self->m_resolved_font_size);
    const int lineHeight = font ? TTF_GetFontHeight(font.get()) : 1;
    const int total = std::max(1, self->contentHeight(lineHeight));
    const int viewport = std::max(1, m_height - 2 * kTextPadding);
    const int range = self->scrollRangeForLayout(lineHeight);
    int thumbHeight = static_cast<int>((static_cast<int64_t>(track.h) * viewport) / total);
    thumbHeight = std::clamp(thumbHeight, kScrollbarMinThumb, track.h);
    if (range <= 0) {
        return SDL_Rect{track.x, track.y, track.w, thumbHeight};
    }
    const int offset = std::clamp(-self->m_scroll_offset_y, 0, range);
    const int travel = std::max(0, track.h - thumbHeight);
    const int thumbY = track.y + static_cast<int>((static_cast<int64_t>(offset) * travel) / range);
    return SDL_Rect{track.x, thumbY, track.w, thumbHeight};
}

void TextArea::ensureLayout() {
    auto font = effectiveFont();
    if (m_width != m_layout_width || m_height != m_layout_height) {
        m_layout_width = m_width;
        m_layout_height = m_height;
        m_needs_texture_update = true;
    }
    if (m_use_theme_font) {
        const auto& style = getComposedStyleRef(m_state);
        const SDL_Color color = style.textColor.value_or(constants::kDefaultTextColor);
        if (!m_has_last_text_color || color != m_last_text_color) {
            m_has_last_text_color = true;
            m_last_text_color = color;
            m_needs_texture_update = true;
        }
    }
    if (m_needs_texture_update) {
        recalculateLines();
        refreshTextures();
        m_needs_texture_update = false;
    }
    if (font) {
        clampScroll();
    }
}

void TextArea::setText(std::string_view text) {
    TextEditable::setText(text);
}

void TextArea::setText(std::string&& text) {
    TextEditable::setText(std::string_view(text));
}

void TextArea::setText(const char* text) {
    TextEditable::setText(std::string_view(text ? text : ""));
}

void TextArea::setWordWrap(bool enabled) {
    if (m_wordWrap != enabled) {
        m_wordWrap = enabled;
        markNeedsUpdate();
    }
}

bool TextArea::getWordWrap() const {
    return m_wordWrap;
}

void TextArea::setOnTextChanged(const std::function<void(TextArea*)>& callback) {
    m_onTextChanged = callback;
    TextEditable::setOnTextChanged([callback](TextEditable* te) {
        if (callback && te) {
            callback(static_cast<TextArea*>(te));
        }
    });
}

void TextArea::setLocked(bool locked) {
    const bool was = m_locked;
    const bool hadFocus = hasKeyboardFocus();
    TextEditable::setLocked(locked);
    if (locked && !was) {
        m_isHovered = false;
        m_locked_hovered = false;
        setState(ElementState::Normal);
        m_showCursor = false;
        // Read-only areas keep keyboard focus so scrolling/selection/copy work.
        if (hadFocus) {
            m_manager.requestFocus(this);
        }
    } else if (!locked && was) {
        m_locked_hovered = false;
    }
}

bool TextArea::isLocked() const {
    return TextEditable::isLocked();
}

void TextArea::updateTextOffset() {
    auto font = effectiveFont();
    if (!font) {
        return;
    }
    if (m_needs_texture_update) {
        recalculateLines();
        refreshTextures();
        m_needs_texture_update = false;
    }
    if (m_lines.empty()) {
        m_text_offset_x = 0;
        return;
    }

    size_t current_line_idx = getLineFromPosition(m_cursorPos);
    size_t col = getColumnFromPosition(m_cursorPos);
    const std::string& line = m_lines[current_line_idx];
    std::string text_before_cursor = utf8::substrChars(line, 0, col);
    int cursor_pos_x = 0;
    TTF_GetStringSize(font.get(), text_before_cursor.c_str(), text_before_cursor.length(), &cursor_pos_x, nullptr);

    const int visible_width = contentWidth();

    if (cursor_pos_x + m_text_offset_x > visible_width) {
        m_text_offset_x = visible_width - cursor_pos_x;
    }
    if (cursor_pos_x + m_text_offset_x < 0) {
        m_text_offset_x = -cursor_pos_x;
    }

    int total_text_width = 0;
    TTF_GetStringSize(font.get(), line.c_str(), line.length(), &total_text_width, nullptr);

    if (total_text_width <= visible_width) {
        m_text_offset_x = 0;
    } else {
        m_text_offset_x = std::clamp(m_text_offset_x, visible_width - total_text_width, 0);
    }
}

void TextArea::refreshTextTexture() {
    // Deferred: actual line textures are rebuilt lazily in draw()/renderOverlay().
    m_needs_texture_update = true;
}

void TextArea::markNeedsUpdate() {
    m_needs_texture_update = true;
    markDirty();
}

size_t TextArea::lineByteOffset(std::string_view line, size_t columnChars) {
    size_t total = utf8::charCount(line);
    return utf8::charToByteIndex(line, std::min(columnChars, total));
}

size_t TextArea::getLineFromPosition(size_t charPos) const {
    size_t temp = 0;
    for (size_t i = 0; i < m_lines.size(); ++i) {
        size_t lineChars = utf8::charCount(m_lines[i]);
        size_t lineLen = lineChars + (i + 1 < m_lines.size() ? 1 : 0); // +1 for '\n'
        if (charPos <= temp + lineLen || i + 1 == m_lines.size()) {
            return i;
        }
        temp += lineLen;
    }
    return m_lines.empty() ? 0 : m_lines.size() - 1;
}

size_t TextArea::getColumnFromPosition(size_t charPos) const {
    size_t temp = 0;
    for (size_t i = 0; i < m_lines.size(); ++i) {
        size_t lineChars = utf8::charCount(m_lines[i]);
        size_t lineLen = lineChars + (i + 1 < m_lines.size() ? 1 : 0);
        if (charPos <= temp + lineLen || i + 1 == m_lines.size()) {
            size_t col = (charPos > temp) ? (charPos - temp) : 0;
            return std::min(col, lineChars);
        }
        temp += lineLen;
    }
    return 0;
}

size_t TextArea::getPositionFromLineAndColumn(size_t line, size_t columnChars) const {
    return charPosFromRowColumn(line, columnChars);
}

size_t TextArea::charPosFromRowColumn(size_t row, size_t columnChars) const {
    if (m_lines.empty()) {
        return 0;
    }
    size_t pos = 0;
    for (size_t i = 0; i < row && i < m_lines.size(); ++i) {
        pos += utf8::charCount(m_lines[i]);
        if (i + 1 < m_lines.size()) {
            pos += 1; // '\n'
        }
    }
    if (row < m_lines.size()) {
        pos += std::min(columnChars, utf8::charCount(m_lines[row]));
    }
    return pos;
}

void TextArea::draw(SDL_Renderer* renderer) {
    drawBackgroundAndBorder(renderer);
    ensureLayout();

    auto font = effectiveFont();
    if (!font) {
        return;
    }
    const int line_height = TTF_GetFontHeight(font.get());

    const SDL_Rect clip_rect{2, 2, contentWidth(), std::max(0, m_height - 4)};
    SDL_SetRenderClipRect(renderer, &clip_rect);

    int yOffset = m_scroll_offset_y;
    for (const auto& texture : m_line_textures) {
        if (texture) {
            int texW = TextureWidth(texture.get());
            int texH = TextureHeight(texture.get());
            SDL_Rect destRect = {2 + m_text_offset_x, yOffset + 2, texW, texH};

            if (destRect.y + destRect.h > 0 && destRect.y < m_height) {
                RenderTexture(renderer, texture.get(), destRect);
            }
        }
        yOffset += line_height;
    }

    SDL_SetRenderClipRect(renderer, nullptr);

    if (isScrollbarVisible()) {
        drawScrollbar(renderer, line_height);
    }
}

void TextArea::drawScrollbar(SDL_Renderer* renderer, int line_height) {
    (void)line_height;
    const SDL_Rect track = getScrollbarTrackRect();
    if (track.w <= 0 || track.h <= 0) {
        return;
    }
    const SDL_Rect thumb = getScrollbarThumbRect();
    const auto& style = getComposedStyleRef(m_state);

    SDL_Color track_color = style.borderColor.value_or(SDL_Color{128, 128, 128, 255});
    track_color.a = 48;
    SDL_Color thumb_color = style.thumbColor.value_or(style.borderColor.value_or(SDL_Color{128, 128, 128, 255}));
    thumb_color.a = 255;

    const SDL_Rect previous_clip = [&]() {
        SDL_Rect r{0, 0, 0, 0};
        if (SDL_RenderClipEnabled(renderer)) {
            SDL_GetRenderClipRect(renderer, &r);
        }
        return r;
    }();
    const bool had_clip = SDL_RenderClipEnabled(renderer);

    SDL_Rect clip = track;
    SDL_SetRenderClipRect(renderer, &clip);
    SetDrawColor(renderer, track_color);
    RenderFillRect(renderer, track);
    SetDrawColor(renderer, thumb_color);
    RenderFillRect(renderer, thumb);
    SDL_SetRenderClipRect(renderer, had_clip ? &previous_clip : nullptr);
}

bool TextArea::handleScrollbarMouseDown(const SDL_Event& e) {
    if (!isScrollbarVisible()) {
        return false;
    }
    const SDL_Rect track = getScrollbarTrackRect();
    const auto abs_pos = getAbsolutePosition();
    const int x = static_cast<int>(e.button.x) - abs_pos.x;
    const int y = static_cast<int>(e.button.y) - abs_pos.y;
    if (x < track.x || x >= track.x + track.w || y < track.y || y >= track.y + track.h) {
        return false;
    }

    ensureLayout();
    auto font = effectiveFont();
    if (!font) {
        return false;
    }
    const int line_height = TTF_GetFontHeight(font.get());
    const int range = scrollRangeForLayout(line_height);
    const SDL_Rect thumb = getScrollbarThumbRect();

    m_scrollbar_dragging = true;
    m_scrollbar_drag_start_y = static_cast<int>(e.button.y);
    if (y >= thumb.y && y < thumb.y + thumb.h) {
        m_scrollbar_drag_start_offset = std::clamp(-m_scroll_offset_y, 0, range);
    } else {
        const int travel = std::max(0, track.h - thumb.h);
        int target = 0;
        if (travel > 0 && range > 0) {
            const int pos = std::clamp(y - track.y - thumb.h / 2, 0, travel);
            target = static_cast<int>((static_cast<int64_t>(pos) * range + travel / 2) / travel);
        }
        setScrollOffset(target);
        m_scrollbar_drag_start_offset = -m_scroll_offset_y;
    }
    captureMouse(true);
    return true;
}

int TextArea::scrollOffsetFromThumbY(int mouseY) const {
    const SDL_Rect track = getScrollbarTrackRect();
    const SDL_Rect thumb = getScrollbarThumbRect();
    const int travel = std::max(0, track.h - thumb.h);
    if (travel <= 0) {
        return m_scrollbar_drag_start_offset;
    }
    auto* self = const_cast<TextArea*>(this);
    auto font = self->effectiveFont();
    const int line_height = font ? TTF_GetFontHeight(font.get()) : 1;
    const int range = self->scrollRangeForLayout(line_height);
    const int delta = mouseY - m_scrollbar_drag_start_y;
    const int offset = m_scrollbar_drag_start_offset +
                       static_cast<int>((static_cast<int64_t>(delta) * range) / travel);
    return std::clamp(offset, 0, range);
}

bool TextArea::handleSelf(const SDL_Event& e) {
    if (!m_enabled || !m_visible) {
        return false;
    }

    const bool locked = m_locked;
    if (locked) {
        // Read-only areas still track pointer position for wheel scrolling,
        // but never update base hover/press state (locked hover stays false).
        if (e.type == SDL_EVENT_MOUSE_MOTION) {
            m_locked_hovered = contains(static_cast<int>(e.motion.x), static_cast<int>(e.motion.y));
        } else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_UP) {
            m_locked_hovered = contains(static_cast<int>(e.button.x), static_cast<int>(e.button.y));
        }
    } else {
        // Base owns hover/press state (position from the event).
        GUIElement::handleSelf(e);
    }

    // Custom scrollbar: thumb drag or track click.
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT &&
        handleScrollbarMouseDown(e)) {
        return true;
    }

    // LMB down - focus + cursor placement + start drag selection.
    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT &&
        contains(e.button.x, e.button.y)) {
        m_manager.requestFocus(this);
        if (!locked) {
            resetCursorBlink();
        }

        ensureLayout();
        auto font = effectiveFont();
        if (font) {
            auto abs_pos = getAbsolutePosition();
            int line_height = TTF_GetFontHeight(font.get());
            int click_y = static_cast<int>(e.button.y) - abs_pos.y - kTextPadding + m_scroll_offset_y;
            int click_x = static_cast<int>(e.button.x) - abs_pos.x - kTextPadding - m_text_offset_x;

            size_t row = static_cast<size_t>(std::max(0, click_y / line_height));
            row = std::min(row, m_lines.size() - 1);

            const auto& line = m_lines[row];
            size_t colChars = TextEditable::charIndexAtX(line, font.get(), click_x);
            m_cursorPos = charPosFromRowColumn(row, colChars);

            // Selection continues outside the area through PointerCapture.
            m_isDragging = true;
            m_dragStartPos = m_cursorPos;
            clearSelection();
            captureMouse(true);

            updateTextOffset();
            markDirty();
        }
        return true;
    }

    // LMB up - end drag selection.
    if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && m_isDragging) {
        m_isDragging = false;
        releaseMouse();
        return true;
    }

    if (e.type == SDL_EVENT_MOUSE_WHEEL) {
        const bool over = locked ? m_locked_hovered : m_isHovered;
        if (over) {
            ensureLayout();
            auto font = effectiveFont();
            if (font) {
                int line_height = TTF_GetFontHeight(font.get());
                int range = scrollRangeForLayout(line_height);
                int offset = -m_scroll_offset_y - static_cast<int>(e.wheel.y) * line_height;
                offset = std::clamp(offset, 0, range);
                if (-offset != m_scroll_offset_y) {
                    m_scroll_offset_y = -offset;
                    markDirty();
                }
            }
            return true;
        }
        return false;
    }

    if (!hasKeyboardFocus()) {
        return false;
    }

    bool eventHandled = false;

    if (e.type == SDL_EVENT_TEXT_INPUT) {
        if (locked) {
            return false;
        }
        handleTextInputWithSelection(e.text.text);
        eventHandled = true;
    } else if (e.type == SDL_EVENT_KEY_DOWN) {
        ensureLayout();
        bool shiftPressed = (e.key.mod & SDL_KMOD_SHIFT) != 0;
        bool ctrlPressed = (e.key.mod & SDL_KMOD_CTRL) != 0;

        if (ctrlPressed && e.key.key == SDLK_C) {
            eventHandled = handleClipboardCopy();
        } else if (ctrlPressed && e.key.key == SDLK_A) {
            selectAll();
            eventHandled = true;
        } else if (!locked && ctrlPressed && e.key.key == SDLK_V) {
            eventHandled = handleClipboardPaste();
        } else if (!locked && ctrlPressed && e.key.key == SDLK_X) {
            eventHandled = handleClipboardCut();
        } else if (!locked && e.key.key == SDLK_BACKSPACE) {
            eventHandled = handleBackspaceWithSelection();
        } else if (!locked && e.key.key == SDLK_DELETE) {
            eventHandled = handleDeleteWithSelection();
        } else if (!locked && e.key.key == SDLK_RETURN) {
            handleTextInputWithSelection("\n");
            eventHandled = true;
        } else if (e.key.key == SDLK_LEFT || e.key.key == SDLK_RIGHT) {
            size_t totalChars = utf8::charCount(m_text);
            size_t new_pos = m_cursorPos;
            bool canMove = false;
            if (e.key.key == SDLK_LEFT && m_cursorPos > 0) {
                new_pos = m_cursorPos - 1;
                canMove = true;
            } else if (e.key.key == SDLK_RIGHT && m_cursorPos < totalChars) {
                new_pos = m_cursorPos + 1;
                canMove = true;
            }
            if (canMove) {
                if (shiftPressed) {
                    if (!m_hasSelection) {
                        m_selectionStart = m_cursorPos;
                        m_hasSelection = true;
                    }
                    m_selectionEnd = new_pos;
                } else {
                    clearSelection();
                }
                m_cursorPos = new_pos;
                updateTextOffset();
                markDirty();
                eventHandled = true;
            }
        } else if (e.key.key == SDLK_UP || e.key.key == SDLK_DOWN) {
            size_t current_line = getLineFromPosition(m_cursorPos);
            size_t current_column = getColumnFromPosition(m_cursorPos);
            bool canMove = (e.key.key == SDLK_UP && current_line > 0) ||
                           (e.key.key == SDLK_DOWN && current_line + 1 < m_lines.size());
            if (canMove) {
                size_t target = (e.key.key == SDLK_UP) ? current_line - 1 : current_line + 1;
                size_t new_pos = getPositionFromLineAndColumn(target, current_column);
                if (shiftPressed) {
                    if (!m_hasSelection) {
                        m_selectionStart = m_cursorPos;
                        m_hasSelection = true;
                    }
                    m_selectionEnd = new_pos;
                } else {
                    clearSelection();
                }
                m_cursorPos = new_pos;
                updateTextOffset();
                markDirty();
            }
            eventHandled = true;
        } else if (e.key.key == SDLK_HOME || e.key.key == SDLK_END) {
            size_t new_pos = m_cursorPos;
            if (ctrlPressed) {
                size_t totalChars = utf8::charCount(m_text);
                new_pos = (e.key.key == SDLK_HOME) ? 0 : totalChars;
            } else {
                size_t current_line = getLineFromPosition(m_cursorPos);
                new_pos = getPositionFromLineAndColumn(
                    current_line, (e.key.key == SDLK_HOME) ? 0 : utf8::charCount(m_lines[current_line]));
            }
            if (shiftPressed) {
                if (!m_hasSelection) {
                    m_selectionStart = m_cursorPos;
                    m_hasSelection = true;
                }
                m_selectionEnd = new_pos;
            } else {
                clearSelection();
            }
            m_cursorPos = new_pos;
            updateTextOffset();
            markDirty();
            eventHandled = true;
        } else if (e.key.key == SDLK_PAGEUP || e.key.key == SDLK_PAGEDOWN) {
            auto font = effectiveFont();
            if (font) {
                int line_height = TTF_GetFontHeight(font.get());
                int visible_lines = std::max(1, m_height / line_height);

                size_t current_line = getLineFromPosition(m_cursorPos);
                size_t current_column = getColumnFromPosition(m_cursorPos);
                size_t target_line = current_line;
                if (e.key.key == SDLK_PAGEUP) {
                    target_line = (current_line > static_cast<size_t>(visible_lines))
                                      ? current_line - static_cast<size_t>(visible_lines)
                                      : 0;
                    m_scroll_offset_y += visible_lines * line_height;
                } else {
                    target_line =
                        std::min(current_line + static_cast<size_t>(visible_lines), m_lines.size() - 1);
                    m_scroll_offset_y -= visible_lines * line_height;
                }
                size_t new_pos = getPositionFromLineAndColumn(target_line, current_column);

                if (shiftPressed) {
                    if (!m_hasSelection) {
                        m_selectionStart = m_cursorPos;
                        m_hasSelection = true;
                    }
                    m_selectionEnd = new_pos;
                } else {
                    clearSelection();
                }
                m_cursorPos = new_pos;
                clampScroll();
                updateTextOffset();
                markDirty();
            }
            eventHandled = true;
        }
        if (eventHandled) {
            if (!locked) {
                resetCursorBlink();
            }
            markDirty();
        }
    }

    return eventHandled;
}

bool TextArea::onDragMove(int x, int y) {
    if (m_scrollbar_dragging) {
        setScrollOffset(scrollOffsetFromThumbY(y));
        return true;
    }

    if (!m_isDragging || !hasKeyboardFocus()) {
        return false;
    }

    ensureLayout();
    auto font = effectiveFont();
    if (!font) {
        return false;
    }
    auto abs_pos = getAbsolutePosition();
    int line_height = TTF_GetFontHeight(font.get());
    int mouse_y = y - abs_pos.y - kTextPadding + m_scroll_offset_y;
    int mouse_x = x - abs_pos.x - kTextPadding - m_text_offset_x;

    size_t row = static_cast<size_t>(std::max(0, mouse_y / line_height));
    row = std::min(row, m_lines.size() - 1);

    const auto& line = m_lines[row];
    size_t colChars = TextEditable::charIndexAtX(line, font.get(), mouse_x);
    m_cursorPos = charPosFromRowColumn(row, colChars);

    setSelection(m_dragStartPos, m_cursorPos);
    updateTextOffset();
    if (!m_locked) {
        resetCursorBlink();
    }
    markDirty();
    return true;
}

void TextArea::renderOverlay(SDL_Renderer* renderer) {
    if (!m_isHovered && !hasKeyboardFocus()) {
        return;
    }

    ensureLayout();
    auto font = effectiveFont();
    if (!font) {
        return;
    }

    int line_height = TTF_GetFontHeight(font.get());
    auto abs_pos = getAbsolutePosition();

    // Clip do własnego pola ZAWĘŻONY o clip przodków (ScrollArea/WorldView) —
    // inaczej kursor/selekcja wystaje poza viewport.
    SDL_Rect own_clip = {abs_pos.x + kTextPadding, abs_pos.y + kTextPadding,
                         contentWidth(), std::max(0, m_height - 2 * kTextPadding)};
    SDL_Rect clip_rect = own_clip;
    if (SDL_RenderClipEnabled(renderer)) {
        SDL_Rect parent_clip;
        SDL_GetRenderClipRect(renderer, &parent_clip);
        if (!SDL_GetRectIntersection(&own_clip, &parent_clip, &clip_rect)) {
            return; // w całości poza viewportem przodka
        }
    }
    SDL_SetRenderClipRect(renderer, &clip_rect);

    // Draw selection highlight (multi-line support, char indices)
    if (hasSelection()) {
        size_t sel_start = std::min(m_selectionStart, m_selectionEnd);
        size_t sel_end = std::max(m_selectionStart, m_selectionEnd);

        size_t start_line = getLineFromPosition(sel_start);
        size_t end_line = getLineFromPosition(sel_end);
        size_t start_column = getColumnFromPosition(sel_start);
        size_t end_column = getColumnFromPosition(sel_end);

        for (size_t line_idx = start_line; line_idx <= end_line && line_idx < m_lines.size(); ++line_idx) {
            const auto& line = m_lines[line_idx];
            size_t lineChars = utf8::charCount(line);

            size_t line_sel_start = (line_idx == start_line) ? start_column : 0;
            size_t line_sel_end = (line_idx == end_line) ? end_column : lineChars;

            if (line_sel_start >= line_sel_end) {
                continue;
            }

            int start_x = 0;
            int end_x = 0;

            if (line_sel_start > 0) {
                std::string before = utf8::substrChars(line, 0, line_sel_start);
                TTF_GetStringSize(font.get(), before.c_str(), before.length(), &start_x, nullptr);
            }
            if (line_sel_end > 0) {
                std::string upto = utf8::substrChars(line, 0, line_sel_end);
                TTF_GetStringSize(font.get(), upto.c_str(), upto.length(), &end_x, nullptr);
            }

            int y_offset = static_cast<int>(line_idx) * line_height + m_scroll_offset_y;

            SDL_Rect selection_rect = {abs_pos.x + 2 + start_x + m_text_offset_x,
                                       abs_pos.y + 2 + y_offset, end_x - start_x, line_height};

            SetDrawColor(renderer, constants::kSelectionColor);
            RenderFillRect(renderer, selection_rect);
        }
    }

    // Read-only areas never draw a caret, only the selection highlight.
    if (m_locked) {
        SDL_SetRenderClipRect(renderer, nullptr);
        return;
    }

    // Draw cursor
    updateCursorBlink();

    if (!m_showCursor) {
        SDL_SetRenderClipRect(renderer, nullptr);
        return;
    }

    size_t currentLineIndex = getLineFromPosition(m_cursorPos);
    size_t posInChars = getColumnFromPosition(m_cursorPos);

    int x = 0;
    int y = 0;
    const auto& lineContent = m_lines[currentLineIndex];
    posInChars = std::min(posInChars, utf8::charCount(lineContent));

    std::string textBeforeCursor = utf8::substrChars(lineContent, 0, posInChars);
    TTF_GetStringSize(font.get(), textBeforeCursor.c_str(), textBeforeCursor.length(), &x, nullptr);

    y = static_cast<int>(currentLineIndex) * line_height + m_scroll_offset_y;

    auto cursorRect = SDL_Rect{abs_pos.x + 2 + x + m_text_offset_x, abs_pos.y + 2 + y, 2, line_height};

    const auto& style = getComposedStyleRef(m_state);
    SDL_Color color = style.textColor.value_or(constants::kDefaultTextColor);
    SetDrawColor(renderer, color);
    RenderFillRect(renderer, cursorRect);

    // Reset clip rect
    SDL_SetRenderClipRect(renderer, nullptr);
}

void TextArea::recalculateLines() {
    m_lines.clear();
    if (m_text.empty()) {
        m_lines.emplace_back("");
        return;
    }

    // Split raw text into paragraphs (preserve empty lines, handle \r\n)
    std::vector<std::string> paragraphs;
    size_t start = 0;
    while (true) {
        size_t nl = m_text.find('\n', start);
        std::string part =
            (nl == std::string::npos) ? m_text.substr(start) : m_text.substr(start, nl - start);
        if (!part.empty() && part.back() == '\r') {
            part.pop_back();
        }
        paragraphs.push_back(std::move(part));
        if (nl == std::string::npos) {
            break;
        }
        start = nl + 1;
    }

    if (!m_wordWrap) {
        m_lines = std::move(paragraphs);
        if (m_lines.empty()) {
            m_lines.emplace_back("");
        }
        return;
    }

    auto font = effectiveFont();
    if (!font) {
        m_lines = std::move(paragraphs);
        return;
    }
    int avail = contentWidth();
    if (avail <= 0) {
        m_lines = std::move(paragraphs);
        return;
    }

    auto textWidth = [&](const std::string& s) {
        int w = 0;
        TTF_GetStringSize(font.get(), s.c_str(), s.length(), &w, nullptr);
        return w;
    };

    for (const std::string& para : paragraphs) {
        if (para.empty()) {
            m_lines.emplace_back("");
            continue;
        }
        if (textWidth(para) <= avail) {
            m_lines.push_back(para);
            continue;
        }
        // Greedy wrap preserving all spaces: tokens = words + gaps
        // Walk the paragraph splitting on ' ' but keeping gap strings.
        size_t i = 0;
        std::string current;
        const size_t n = para.size();
        while (i < n) {
            // Collect gap (spaces)
            size_t gapStart = i;
            while (i < n && para[i] == ' ') {
                ++i;
            }
            std::string gap = para.substr(gapStart, i - gapStart);
            // Collect word (non-spaces)
            size_t wordStart = i;
            while (i < n && para[i] != ' ') {
                ++i;
            }
            std::string word = para.substr(wordStart, i - wordStart);
            if (word.empty()) {
                // Trailing spaces: append if fits, else push line
                std::string test = current + gap;
                if (textWidth(test) <= avail) {
                    current = std::move(test);
                } else {
                    if (!current.empty()) {
                        m_lines.push_back(current);
                    }
                    current.clear();
                    // trailing gap beyond width is dropped
                }
                break;
            }
            if (current.empty()) {
                // Line start: drop leading gap, place word (hard-break if needed)
                if (textWidth(word) <= avail) {
                    current = word;
                } else {
                    // Hard-break a too-long word by chars
                    size_t charOff = 0;
                    size_t totalChars = utf8::charCount(word);
                    while (charOff < totalChars) {
                        // binary search max fitting prefix
                        size_t lo = 1, hi = totalChars - charOff, best = 1;
                        while (lo <= hi) {
                            size_t mid = lo + (hi - lo) / 2;
                            std::string cand = utf8::substrChars(word, charOff, mid);
                            if (textWidth(cand) <= avail) {
                                best = mid;
                                lo = mid + 1;
                            } else {
                                hi = mid - 1;
                            }
                        }
                        std::string chunk = utf8::substrChars(word, charOff, best);
                        charOff += best;
                        if (charOff < totalChars) {
                            m_lines.push_back(chunk);
                        } else {
                            current = chunk;
                        }
                        if (best == 0) {
                            break; // safety
                        }
                    }
                }
            } else {
                std::string test = current + gap + word;
                if (textWidth(test) <= avail) {
                    current = std::move(test);
                } else {
                    m_lines.push_back(current);
                    // new line starts with word (gap collapsed at line break)
                    if (textWidth(word) <= avail) {
                        current = word;
                    } else {
                        current.clear();
                        size_t charOff = 0;
                        size_t totalChars = utf8::charCount(word);
                        while (charOff < totalChars) {
                            size_t lo = 1, hi = totalChars - charOff, best = 1;
                            while (lo <= hi) {
                                size_t mid = lo + (hi - lo) / 2;
                                std::string cand = utf8::substrChars(word, charOff, mid);
                                if (textWidth(cand) <= avail) {
                                    best = mid;
                                    lo = mid + 1;
                                } else {
                                    hi = mid - 1;
                                }
                            }
                            std::string chunk = utf8::substrChars(word, charOff, best);
                            charOff += best;
                            if (charOff < totalChars) {
                                m_lines.push_back(chunk);
                            } else {
                                current = chunk;
                            }
                            if (best == 0) {
                                break;
                            }
                        }
                    }
                }
            }
        }
        m_lines.push_back(current);
    }
    if (m_lines.empty()) {
        m_lines.emplace_back("");
    }
}

void TextArea::refreshTextures() {
    m_line_textures.clear();
    m_line_textures.reserve(m_lines.size());
    auto font = effectiveFont();
    if (!font) {
        return;
    }

    const auto& style = getComposedStyleRef(m_state);
    SDL_Color color = style.textColor.value_or(constants::kDefaultTextColor);

    for (const auto& line : m_lines) {
        if (line.empty()) {
            m_line_textures.emplace_back();
        } else {
            m_line_textures.push_back(m_manager.getTextureManager().acquireTextTexture(line, font, color));
        }
    }
}

ComponentType TextArea::getComponentTypeId() const {
    return ComponentType::TextArea;
}

bool TextArea::hasContextMenu() const {
    return m_contextMenuEnabled;
}

bool TextArea::requestContextMenu(int x, int y) {
    if (!m_contextMenuEnabled) {
        return false;
    }
    if (!m_locked) {
        return TextEditable::requestContextMenu(x, y);
    }

    // Read-only menu: Copy / Select All only (no Cut/Paste).
    TextArea* self = this;
    GUIManager& mgr = m_manager;
    std::vector<ContextMenuItem> items;
    items.emplace_back("Copy", [self, &mgr]() {
        if (mgr.isElementAlive(self)) self->copyToClipboard();
    }, hasSelection());
    items.emplace_back(true);
    items.emplace_back("Select All", [self, &mgr]() {
        if (mgr.isElementAlive(self)) self->selectAll();
    }, !m_text.empty());
    mgr.showContextMenu(items, static_cast<float>(x), static_cast<float>(y));
    return true;
}

void TextArea::onMouseCaptureLost() {
    m_isDragging = false;
    m_scrollbar_dragging = false;
}
