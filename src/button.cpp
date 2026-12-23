#include "button.hpp"
#include "gui_manager.hpp"

#include "label.hpp"

Button::Button(GUIManager& manager, int x, int y, int width, int height, std::string_view label)
    : GUIElement(manager, x, y, width, height) {
    setCanGetKeyboardFocus(true);
    if (!label.empty()) {
        auto label_elem = std::make_unique<Label>(manager, 0, 0, label);
        int label_width, label_height;
        label_elem->getSize(label_width, label_height);
        label_elem->setPosition((width - label_width) / 2, (height - label_height) / 2);
        m_label = label_elem.get();
        addChild(std::move(label_elem));
    }
}

void Button::layoutChildren() {
    // Własna geometria wewnętrzna: etykieta zawsze wycentrowana.
    // (LayoutPass zamiast dawnego hooka onSizeChanged.)
    if (!m_label) {
        return;
    }
    int label_width, label_height;
    m_label->getSize(label_width, label_height);
    m_label->setPosition((m_width - label_width) / 2, (m_height - label_height) / 2);
}

void Button::setOnClickCallback(OnClickCallback callback) {
    m_onClick = std::move(callback);
}

void Button::setOnMouseOverCallback(OnMouseOverCallback callback) {
    m_onMouseOver = std::move(callback);
}

void Button::setText(std::string_view text) {
    if (!m_label) {
        // Button created with an empty label has no face yet; build one so
        // setText() also works as "add a caption later".
        auto label_elem = std::make_unique<Label>(m_manager, 0, 0, text);
        m_label = label_elem.get();
        addChild(std::move(label_elem));
    } else {
        m_label->setText(text);
    }
    layoutChildren(); // re-center: text width changed
    markDirty();
}

std::string Button::getText() const {
    return m_label ? m_label->getText() : std::string{};
}

bool Button::performClick() {
    if (!m_enabled || !m_visible || m_isMarkedForDeletion || !isEffectivelyVisible()) {
        return false;
    }
    for (const GUIElement* ancestor = m_parent; ancestor; ancestor = ancestor->getParent()) {
        if (!ancestor->isEnabled() || ancestor->isMarkedForDeletion()) {
            return false;
        }
    }
    m_pressedByMouse = false;
    if (hasMouseCapture()) {
        releaseMouse();
    }
    if (m_state == ElementState::Pressed) {
        setState(ElementState::Hover);
    }
    if (m_onClick) {
        m_onClick(this);
    }
    return true;
}

bool Button::handleSelf(const SDL_Event& e) {
    if (!m_enabled || !m_visible) {
        return false;
    }

    // State + hover live in the base (position from the event, one
    // contains()). A Button never takes keyboard focus on press: focus is a
    // focus-policy decision (Tab/requestFocus), not a side effect of a click.
    const bool wasHovered = m_isHovered;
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
            if (contains(e.button.x, e.button.y) && m_onClick) {
                m_onClick(this);
            }
            return true;
        }
    }

    // Edge-triggered mouse-over callback (hover transition handled by base).
    if (e.type == SDL_EVENT_MOUSE_MOTION && !m_pressedByMouse && !wasHovered &&
        m_isHovered && m_onMouseOver) {
        m_onMouseOver(this);
    }

    if (hasKeyboardFocus()) {
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && (e.key.key == SDLK_RETURN || e.key.key == SDLK_SPACE)) {
            setState(ElementState::Pressed);
            return true;
        }
        if (e.type == SDL_EVENT_KEY_UP && (e.key.key == SDLK_RETURN || e.key.key == SDLK_SPACE)) {
            if (m_state == ElementState::Pressed) {
                setState(ElementState::Hover);
                if (m_onClick) {
                    m_onClick(this);
                }
            }
            return true;
        }
    }

    return false;
}

void Button::onMouseCaptureLost() {
    m_pressedByMouse = false;
    // Drag abandoned (hidden/disabled mid-press): drop the visual press state.
    if (m_state == ElementState::Pressed) {
        setState(ElementState::Normal);
    }
}

ComponentType Button::getComponentTypeId() const {
    return ComponentType::Button;
}
