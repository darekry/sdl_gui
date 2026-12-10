#pragma once
#include "gui.hpp"

class RadioGroup;

class RadioButton : public GUIElement {
public:
    RadioButton(GUIManager& manager, int x, int y, int w, int h);
    ~RadioButton() = default;

    bool isSelected() const;
    void setSelected(bool selected);

    using OnChangeCallback = std::function<void(RadioButton*, bool)>;
    void setOnChange(OnChangeCallback callback);

    bool handleSelf(const SDL_Event& e) override;
    void onMouseCaptureLost() override;
    ComponentType getComponentTypeId() const override;

protected:
    void draw(SDL_Renderer* renderer) override;

    bool canShareRenderCache() const override { return false; }
private:
    bool m_isSelected = false;
    bool m_pressedByMouse = false;
    OnChangeCallback m_onChange;
};
