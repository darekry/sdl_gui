#pragma once

#include "text_editable.hpp"
#include "style.hpp"
#include "sdl_deleters.hpp"

class TextInput : public TextEditable {
public:
    TextInput(GUIManager& manager, int x, int y, int w, int h);
    ~TextInput() = default;

    // TextInput-specific callbacks
    void setOnTextChanged(const std::function<void(TextInput*)>& callback);
    void setOnEnterPressed(const std::function<void(TextInput*)>& callback);

    // Key hook: fires at the top of handleEvent() for KEY_DOWN after the
    // locked/enabled/visible guard. Returning true consumes the key. Locked
    // input never reaches the hook (read-only wins).
    using OnKeyCallback = std::function<bool(const SDL_KeyboardEvent&)>;
    void setOnKey(OnKeyCallback callback) { m_onKey = std::move(callback); }

    // Char-index cursor placement (clamped to the text length).
    void setCursorPos(size_t char_pos);
    
    // Locked state (override shared TextEditable implementation)
    void setLocked(bool locked) override;
    bool isLocked() const override;

    bool handleSelf(const SDL_Event& e) override;
    bool onDragMove(int x, int y) override;
    void onMouseCaptureLost() override;
    ComponentType getComponentTypeId() const override;
    void renderOverlay(SDL_Renderer* renderer) override;

protected:
    void draw(SDL_Renderer* renderer) override;
    
    // Override TextEditable virtual methods
    void updateTextOffset() override;
    void refreshTextTexture() override;
    void markNeedsUpdate() override;

private:
    // Cached text texture lease: this widget is the holder, so the texture
    // survives frames without re-rasterizing and releases its weak cache
    // entry when the text/lifetime ends.
    TextureManager::TextLease m_textLease;
    int m_text_offset_x = 0;
    
    std::function<void(TextInput*)> m_onTextChanged;
    std::function<void(TextInput*)> m_onEnterPressed;
    OnKeyCallback m_onKey;
};