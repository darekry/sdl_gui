#include "checkbox.hpp"
#include "gui_manager.hpp"

Checkbox::Checkbox(GUIManager& manager, int x, int y, int w, int h)
    : GUIElement(manager, x, y, w, h), m_isChecked(false) {
    setCanGetKeyboardFocus(true);
}

bool Checkbox::isChecked() const {
    return m_isChecked;
}

void Checkbox::setChecked(bool checked) {
    if (m_isChecked != checked) {
        m_isChecked = checked;
        markDirty();
        if (m_onChange) {
            m_onChange(this, m_isChecked);
        }
    }
}

void Checkbox::setOnChange(OnChangeCallback callback) {
    m_onChange = std::move(callback);
}

bool Checkbox::handleSelf(const SDL_Event& e) {
    if (!m_enabled || !m_visible) {
        return false;
    }

    // Base owns hover/press state (event position) and a Checkbox never takes
    // keyboard focus on press — focus policy is requestFocus-only.
    GUIElement::handleSelf(e);

    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT &&
        contains(e.button.x, e.button.y)) {
        m_pressedByMouse = true;
        captureMouse();
        return true;
    }

    if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) {
        if (m_pressedByMouse) {
            m_pressedByMouse = false;
            releaseMouse();
            if (contains(e.button.x, e.button.y)) {
                setChecked(!m_isChecked);
            }
            return true;
        }
    }

    if (hasKeyboardFocus()) {
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && e.key.key == SDLK_SPACE) {
            setState(ElementState::Pressed);
            return true;
        }
        if (e.type == SDL_EVENT_KEY_UP && e.key.key == SDLK_SPACE) {
            if (m_state == ElementState::Pressed) {
                setState(ElementState::Hover);
                setChecked(!m_isChecked);
            }
            return true;
        }
    }

    return false;
}

void Checkbox::onMouseCaptureLost() {
    m_pressedByMouse = false;
    if (m_state == ElementState::Pressed) {
        setState(ElementState::Normal);
    }
}

ComponentType Checkbox::getComponentTypeId() const {
    return ComponentType::Checkbox;
}
void Checkbox::draw(SDL_Renderer* renderer) {
    drawBackgroundAndBorder(renderer);

    if (m_isChecked) {
        const auto& style = getComposedStyleRef(m_state);
        if (style.textColor) {
            const auto& c = style.textColor.value();
            SetDrawColor(renderer, c);

            SDL_Rect checkRect = { 3, 3, m_width - 6, m_height - 6 };
            RenderLine(renderer, checkRect.x, checkRect.y + checkRect.h / 2, checkRect.x + checkRect.w / 2, checkRect.y + checkRect.h);
            RenderLine(renderer, checkRect.x + checkRect.w / 2, checkRect.y + checkRect.h, checkRect.x + checkRect.w, checkRect.y);
        }
    }
}