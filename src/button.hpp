#pragma once
#include "gui.hpp"

class Button : public GUIElement {
public:
     Button(GUIManager& manager, int x, int y, int width, int height, std::string_view label = "");
    ~Button() = default;

    // Callback types for events
    using OnClickCallback = std::function<void(GUIElement*)>;
    using OnMouseOverCallback = std::function<void(GUIElement*)>;

    // Methods for assigning callbacks
    void setOnClickCallback(OnClickCallback callback);
    void setOnMouseOverCallback(OnMouseOverCallback callback);

    // Label text: retargets (or lazily creates) the centered child label.
    // This replaces the manual "Button + Label child" pattern from examples.
    void setText(std::string_view text);
    [[nodiscard]] std::string getText() const;

    // Programmatic click (Enter default role, Esc cancel role): fires onClick
    // once only when enabled and effectively visible; clears stale press state.
    // Returns true when the button was eligible and the click was delivered.
    bool performClick();
    bool click() { return performClick(); }
    
    // Overridden methods
    bool handleSelf(const SDL_Event& e) override;
    void onMouseCaptureLost() override;
    ComponentType getComponentTypeId() const override;

protected:
    void layoutChildren() override;

private:
    OnClickCallback m_onClick;
    OnMouseOverCallback m_onMouseOver;
    bool m_pressedByMouse = false;
    class Label* m_label = nullptr;
};
