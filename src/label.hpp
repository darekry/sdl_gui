#pragma once
#include "gui.hpp"
#include "layout.hpp"

enum class TextHAlign { Left = 0, Center = 1, Right = 2 };
enum class TextVAlign { Top = 0, Middle = 1, Bottom = 2 };

class Label : public GUIElement {
public:
    Label(GUIManager& manager, int x, int y, std::string_view text, int font_size = -1);

    void setText(std::string_view text);
    const std::string& getText() const { return m_text; }

    // Alignment inside m_width/m_height. Auto-sized labels are unaffected
    // (their size equals the text block), manually sized ones are laid out
    // inside the box. Setters only markDirty() — never re-run recalculateSize.
    void setAlignment(TextHAlign h, TextVAlign v) {
        m_h_align = h;
        m_v_align = v;
        markDirty();
    }
    void setHAlign(TextHAlign h) { m_h_align = h; markDirty(); }
    void setVAlign(TextVAlign v) { m_v_align = v; markDirty(); }
    [[nodiscard]] TextHAlign getHAlign() const { return m_h_align; }
    [[nodiscard]] TextVAlign getVAlign() const { return m_v_align; }

    // -1 = inherit the theme font size. Re-runs the auto-size pass.
    void setFontSize(int font_size);
    [[nodiscard]] int getFontSize() const { return m_font_size; }

    // Word-wrap the text inside width px (<= 0 disables wrapping). Explicit
    // '\n' paragraphs are preserved; long words are hard-broken on UTF-8
    // boundaries. With wrapping active the auto-size pass uses the widest
    // visual line (clamped to the wrap width) for width and, while
    // auto-height is on, visual line count * TTF_GetFontHeight for height.
    // Re-runs the auto-size pass and marks dirty.
    void setWrapWidth(int wrap_width);
    [[nodiscard]] int getWrapWidth() const { return m_wrap_width; }

    // Default true. Only affects wrapped labels: when enabled, height tracks
    // the wrapped visual line count; when disabled, height is left unchanged
    // (caller controlled via setSize). Width still follows the wrapped block.
    void setAutoHeight(bool enabled);
    [[nodiscard]] bool isAutoHeight() const { return m_auto_height; }

    // Pure measurement (does not mutate the label). Uses the same resolved
    // font and text layout rules as draw()/recalculateSize(). A non-empty
    // maxWidth adds a wrapping constraint: the tighter of maxWidth and the
    // label's own wrap width wins; with no own wrap width, maxWidth alone
    // enables wrapping for the measurement. Height is the full content height
    // (independent of manual/auto-height state).
    [[nodiscard]] LayoutSize getPreferredSize(int maxWidth = -1) const;

    ComponentType getComponentTypeId() const override { return ComponentType::Label; }

public:
    void draw(SDL_Renderer* renderer) override;

    uint64_t getRenderCacheKeySuffix() const override {
        uint64_t h = std::hash<std::string_view>{}(m_text);
        auto mix = [&h](uint64_t v) {
            h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        };
        mix(static_cast<uint64_t>(m_font_size));
        mix(static_cast<uint64_t>(m_h_align));
        mix(static_cast<uint64_t>(m_v_align));
        mix(static_cast<uint64_t>(static_cast<int64_t>(m_wrap_width)));
        mix(m_auto_height ? 1ULL : 0ULL);
        mix(static_cast<uint64_t>(m_lines.size()));
        for (const auto& line : m_lines) {
            mix(std::hash<std::string_view>{}(line));
        }
        return h;
    }

private:
    void recalculateSize();
    std::string m_text;
    std::vector<std::string> m_lines;
    int m_font_size;
    int m_wrap_width = 0;
    bool m_auto_height = true;
    TextHAlign m_h_align = TextHAlign::Left;
    TextVAlign m_v_align = TextVAlign::Top;
};
