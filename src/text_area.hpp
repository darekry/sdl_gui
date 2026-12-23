#pragma once
#include "text_editable.hpp"

/**
 * Multi-line text editing area. Inherits the shared char-index (UTF-8)
 * text model from TextEditable (text, cursor, selection, clipboard,
 * focus, context menu, locked state) and adds line layout (wrapping,
 * scrolling, multi-line cursor navigation).
 *
 * All positions (cursor, selection) are UTF-8 character indices,
 * consistent with TextInput.
 */
class TextArea : public TextEditable {
public:
    TextArea(GUIManager& manager, int x, int y, int w, int h, std::string_view font_path, int font_size);
    // Theme-font variant: resolves fontName/fontSize from the composed style
    // (falling back to the theme default style / constants) on every layout.
    TextArea(GUIManager& manager, int x, int y, int w, int h);

    // Text access (override to keep line layout in sync; char-index semantics)
    void setText(std::string_view text) override;
    void setText(std::string&& text);
    void setText(const char* text);

    void setWordWrap(bool enabled);
    bool getWordWrap() const;

    // Effective font (explicit ctor value, or dynamically resolved theme font)
    [[nodiscard]] std::string getFontPath() const;
    [[nodiscard]] int getFontSize() const;

    // Vertical scrollbar (custom-drawn in draw(), anchored to the right edge)
    void setScrollbarVisible(bool visible);
    [[nodiscard]] bool isScrollbarVisible() const;
    [[nodiscard]] int getScrollRange() const;
    [[nodiscard]] int getScrollOffset() const;
    void setScrollOffset(int offset);
    // Geometry in widget-local coordinates (for tests / hit testing)
    [[nodiscard]] SDL_Rect getScrollbarTrackRect() const;
    [[nodiscard]] SDL_Rect getScrollbarThumbRect() const;

    // TextArea-specific callback (argument is TextArea*; forwards base callback)
    void setOnTextChanged(const std::function<void(TextArea*)>& callback);

    // Locked state (override shared implementation: also hides cursor/hover)
    void setLocked(bool locked) override;
    bool isLocked() const override;

    bool handleSelf(const SDL_Event& e) override;
    bool onDragMove(int x, int y) override;
    void onMouseCaptureLost() override;
    void renderOverlay(SDL_Renderer* renderer) override;
    [[nodiscard]] bool hasContextMenu() const override;
    bool requestContextMenu(int x, int y) override;
    [[nodiscard]] ComponentType getComponentTypeId() const override;

protected:
    void draw(SDL_Renderer* renderer) override;

    // TextEditable virtuals (multiline versions)
    void updateTextOffset() override;
    void refreshTextTexture() override;
    void markNeedsUpdate() override;

private:
    void initialize();
    void recalculateLines();
    void refreshTextures();
    void ensureLayout();
    SharedFont effectiveFont();
    int scrollbarGutter() const;
    int contentWidth() const;
    int contentHeight(int lineHeight) const;
    int scrollRangeForLayout(int lineHeight) const;
    void clampScroll();
    struct ScrollbarGeometry {
        bool visible = false;
        bool hasFont = false;
        int lineHeight = 1;
        int range = 0;
        SDL_Rect track{};
        SDL_Rect thumb{};
    };
    [[nodiscard]] ScrollbarGeometry computeScrollbarGeometry() const;
    void drawScrollbar(SDL_Renderer* renderer);
    bool handleScrollbarMouseDown(const SDL_Event& e);
    int scrollOffsetFromThumbY(int mouseY) const;
    // All helpers below operate on char indices (UTF-8 characters, not bytes)
    size_t getLineFromPosition(size_t charPos) const;
    size_t getPositionFromLineAndColumn(size_t line, size_t columnChars) const;
    size_t getColumnFromPosition(size_t charPos) const;
    // Char index within the whole document from (row, char-in-line)
    size_t charPosFromRowColumn(size_t row, size_t columnChars) const;
    // Byte offset of a char column inside a single line (for measurement)
    static size_t lineByteOffset(std::string_view line, size_t columnChars);

    std::vector<std::string> m_lines;
    bool m_wordWrap = true;
    std::string m_font_path;
    int m_font_size = 16;
    bool m_use_theme_font = false;

    std::vector<TextureManager::TextLease> m_line_textures;
    bool m_needs_texture_update = true;
    int m_scroll_offset_y = 0;
    int m_text_offset_x = 0;

    // Cache of the currently resolved font spec / layout size / text color
    std::string m_resolved_font_path;
    int m_resolved_font_size = 0;
    int m_layout_width = -1;
    int m_layout_height = -1;
    bool m_has_last_text_color = false;
    SDL_Color m_last_text_color{0, 0, 0, 255};

    // Scrollbar mode: Auto shows only on overflow, Always forces visible,
    // Hidden never draws/reserves the gutter.
    enum class ScrollbarMode : uint8_t { Auto, Always, Hidden };
    ScrollbarMode m_scrollbarMode = ScrollbarMode::Auto;
    bool m_scrollbar_dragging = false;
    int m_scrollbar_drag_start_y = 0;
    int m_scrollbar_drag_start_offset = 0;

    std::function<void(TextArea*)> m_onTextChanged;
};
