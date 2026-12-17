#include "slider.hpp"
#include "gui_manager.hpp"
#include "label.hpp"


Slider::Slider(GUIManager& manager, int x, int y, int width, int height, int minValue, int maxValue, int initialValue, Orientation orientation)
    : Panel(manager, x, y, width, height),
      m_orientation(orientation),
      m_minValue(minValue),
      m_maxValue(maxValue),
      m_currentValue(std::clamp(initialValue, minValue, maxValue)) {

    setClipChildren(true);
    auto buttonSize = (m_orientation == Orientation::Horizontal) ? getHeight() : getWidth();
    
    if (m_orientation == Orientation::Horizontal) {
        m_trackOffsetX = buttonSize;
        m_trackSize = getWidth() - 2 * buttonSize;
        m_decreaseButton = std::make_unique<Button>(manager, 0, 0, buttonSize, getHeight());
        m_increaseButton = std::make_unique<Button>(manager, getWidth() - buttonSize, 0, buttonSize, getHeight());
    } else { // Vertical
        m_trackOffsetY = buttonSize;
        m_trackSize = getHeight() - 2 * buttonSize;
        m_decreaseButton = std::make_unique<Button>(manager, 0, 0, getWidth(), buttonSize);
        m_increaseButton = std::make_unique<Button>(manager, 0, getHeight() - buttonSize, getWidth(), buttonSize);
    }
    
    decrementButton = m_decreaseButton.get();
    incrementButton = m_increaseButton.get();

    auto decLabel = std::make_unique<Label>(manager, 0, 0, "<", 12);
    decLabel->setPosition((decrementButton->getWidth() - decLabel->getWidth()) / 2, (decrementButton->getHeight() - decLabel->getHeight()) / 2);
    decrementButton->addChild(std::move(decLabel));

    auto incLabel = std::make_unique<Label>(manager, 0, 0, ">", 12);
    incLabel->setPosition((incrementButton->getWidth() - incLabel->getWidth()) / 2, (incrementButton->getHeight() - incLabel->getHeight()) / 2);
    incrementButton->addChild(std::move(incLabel));
 
    m_decreaseButton->setOnClickCallback([this](GUIElement*) {
       setValue(m_currentValue - 1);
    });
 
    m_increaseButton->setOnClickCallback([this](GUIElement*) {
       setValue(m_currentValue + 1);
    });
 
    addChild(std::move(m_decreaseButton));
    addChild(std::move(m_increaseButton));
}

void Slider::layoutChildren() {
    // Własna geometria wewnętrzna: przyciski +/- na końcach, track pomiędzy.
    // (LayoutPass — przeliczenie przy każdym resize, dawniej tylko w ctorze.)
    const int buttonSize = (m_orientation == Orientation::Horizontal) ? m_height : m_width;
    if (m_orientation == Orientation::Horizontal) {
        m_trackOffsetX = buttonSize;
        m_trackOffsetY = 0;
        m_trackSize = m_width - 2 * buttonSize;
        if (decrementButton) {
            decrementButton->setPosition(0, 0);
            decrementButton->setSize(buttonSize, m_height);
        }
        if (incrementButton) {
            incrementButton->setPosition(m_width - buttonSize, 0);
            incrementButton->setSize(buttonSize, m_height);
        }
    } else {
        m_trackOffsetX = 0;
        m_trackOffsetY = buttonSize;
        m_trackSize = m_height - 2 * buttonSize;
        if (decrementButton) {
            decrementButton->setPosition(0, 0);
            decrementButton->setSize(m_width, buttonSize);
        }
        if (incrementButton) {
            incrementButton->setPosition(0, m_height - buttonSize);
            incrementButton->setSize(m_width, buttonSize);
        }
    }
}

void Slider::updateValueFromMouse(int mouseX, int mouseY) {
    // Guard against division by zero
    if (m_trackSize <= 0) {
        return;
    }
    
    auto absPos = getAbsolutePosition();
    float ratio = 0.0f;

    if (m_orientation == Orientation::Horizontal) {
        float relativeMouseX = static_cast<float>(mouseX - (absPos.x + m_trackOffsetX));
        ratio = std::clamp(relativeMouseX / static_cast<float>(m_trackSize), 0.0f, 1.0f);
    } else {
        float relativeMouseY = static_cast<float>(mouseY - (absPos.y + m_trackOffsetY));
        ratio = std::clamp(relativeMouseY / static_cast<float>(m_trackSize), 0.0f, 1.0f);
    }

    int newValue = m_minValue + static_cast<int>(ratio * static_cast<float>(m_maxValue - m_minValue));
    setValue(newValue);
}

bool Slider::handleSelf(const SDL_Event& e) {
    if (!m_enabled || !m_visible) return false;

    // Children already had their chance in propagateToChildren(). The base
    // self pass never consumes: hover/press state and track-drag are separate,
    // so a child cannot return true before the track gesture runs.
    GUIElement::handleSelf(e);

    if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) {
        auto absPos = getAbsolutePosition();
        SDL_Rect trackArea;
        if (m_orientation == Orientation::Horizontal) {
            trackArea = {absPos.x + m_trackOffsetX, absPos.y, m_trackSize, getHeight()};
        } else {
            trackArea = {absPos.x, absPos.y + m_trackOffsetY, getWidth(), m_trackSize};
        }
        SDL_Point mousePoint = {static_cast<int>(e.button.x), static_cast<int>(e.button.y)};
        if (SDL_PointInRect(&mousePoint, &trackArea)) {
            m_isDragging = true;
            // PointerCapture: motion outside the slider keeps updating the
            // value (clamped) through onDragMove().
            captureMouse(true);
            updateValueFromMouse(static_cast<int>(e.button.x), static_cast<int>(e.button.y));
            return true;
        }
    } else if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) {
        if (m_isDragging) {
            m_isDragging = false;
            releaseMouse();
            return true;
        }
    } else if (e.type == SDL_EVENT_MOUSE_WHEEL && m_isHovered) {
        // Mouse wheel handling - change value while slider is hovered
        int delta = static_cast<int>(e.wheel.y) * m_wheelStep;
        if (delta != 0) {
            setValue(m_currentValue + delta);
            return true;
        }
    }
    return false;
}

bool Slider::onDragMove(int x, int y) {
    if (!m_isDragging) return false;
    updateValueFromMouse(x, y);
    return true;
}

ComponentType Slider::getComponentTypeId() const {
    return ComponentType::Slider;
}

void Slider::onMouseCaptureLost() {
    m_isDragging = false;
}

void Slider::setValue(int value) {
    auto oldValue = m_currentValue;
    m_currentValue = std::clamp(value, m_minValue, m_maxValue);
    if (m_currentValue != oldValue) {
        markDirty();
        if (m_onChange) {
            m_onChange(this);
        }
    }
}

void Slider::draw(SDL_Renderer* renderer) {
    Panel::draw(renderer);
    
    const auto& style = getComposedStyleRef(m_state);
    
    // Drawing to the cache buffer, so positions are relative to (0,0)
    SDL_Color trackColor;
    if (style.backgroundColor) {
        trackColor = *style.backgroundColor;
        trackColor.r = std::max<uint8_t>(uint8_t{0}, trackColor.r - 20);
        trackColor.g = std::max<uint8_t>(uint8_t{0}, trackColor.g - 20);
        trackColor.b = std::max<uint8_t>(uint8_t{0}, trackColor.b - 20);
    } else {
        trackColor = {.r=200, .g=200, .b=200, .a=255};
    }
    SetDrawColor(renderer, trackColor);
    
    SDL_Rect trackRect;
    const int trackThickness = 4;
    if (m_orientation == Orientation::Horizontal) {
        trackRect = {m_trackOffsetX, getHeight() / 2 - trackThickness / 2, m_trackSize, trackThickness};
    } else {
        trackRect = {getWidth() / 2 - trackThickness / 2, m_trackOffsetY, trackThickness, m_trackSize};
    }
    RenderFillRect(renderer, trackRect);

    SDL_Color thumbColor = effectiveThumbColor(style);
    SetDrawColor(renderer, thumbColor);

    SDL_Rect thumbRect;
    int thumbSize = (m_orientation == Orientation::Horizontal) ? std::min(getHeight(), 20) : std::min(getWidth(), 20);
    
    float ratio = (m_maxValue > m_minValue) ? static_cast<float>(m_currentValue - m_minValue) / static_cast<float>(m_maxValue - m_minValue) : 0.0f;

    if (m_orientation == Orientation::Horizontal) {
        int thumbX = m_trackOffsetX + static_cast<int>(ratio * static_cast<float>(m_trackSize - thumbSize));
        thumbRect = {.x=thumbX, .y=getHeight() / 2 - thumbSize / 2, .w=thumbSize, .h=thumbSize};
    } else {
        int thumbY = m_trackOffsetY + static_cast<int>(ratio * static_cast<float>(m_trackSize - thumbSize));
        thumbRect = {.x=getWidth() / 2 - thumbSize / 2, .y=thumbY, .w=thumbSize, .h=thumbSize};
    }
    
    RenderFillRect(renderer, thumbRect);
}

Button* Slider::getDecrementButton() {
    return decrementButton;
}

Button* Slider::getIncrementButton() {
    return incrementButton;
}
