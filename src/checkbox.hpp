#pragma once
#include "gui.hpp"

class Checkbox : public GUIElement {
public:
    Checkbox(GUIManager& manager, int x, int y, int w, int h);
    ~Checkbox() = default;

    bool isChecked() const;
    void setChecked(bool checked);

    using OnChangeCallback = std::function<void(Checkbox*, bool)>;
    void setOnChange(OnChangeCallback callback);

    bool handleSelf(const SDL_Event& e) override;
    void onMouseCaptureLost() override;
    ComponentType getComponentTypeId() const override;

public:
    void draw(SDL_Renderer* renderer) override;

    bool canShareRenderCache() const override { return false; }
private:
    bool m_isChecked;
    bool m_pressedByMouse = false;
    OnChangeCallback m_onChange;
};
