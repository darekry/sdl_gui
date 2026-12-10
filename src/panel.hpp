#pragma once
#include "gui.hpp"

class Panel : public GUIElement {
public:
    Panel(GUIManager& manager, int x, int y, int width, int height);
    Panel(GUIManager& manager, SDL_Rect rect);
    bool handleSelf(const SDL_Event& event) override;
    bool onDragMove(int x, int y) override;
    void setDraggable(bool draggable);

    ComponentType getComponentTypeId() const override;

protected:
    void onMouseCaptureLost() override;

    bool m_is_draggable = false;
    bool m_is_dragging = false;
    SDL_Point m_drag_offset;
};
