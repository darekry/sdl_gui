#include "focus_manager.hpp"

#include "gui.hpp"
#include "gui_manager.hpp"

void FocusManager::setMechanical(GUIElement* element) {
    GUIElement* current = get();
    if (current == element) {
        return;
    }
    if (current) {
        current->onFocusLost();
    }
    m_focus = element ? m_manager.getHandle(element) : ElementHandle{};
    if (GUIElement* next = get()) {
        next->onFocusGained();
    }
}

bool FocusManager::request(GUIElement* element) {
    if (!element) {
        setMechanical(nullptr);
        return true;
    }
    if (!m_manager.isElementAlive(element) || !element->canGetKeyboardFocus() ||
        !element->isEnabled() || !element->isEffectivelyVisible()) {
        return false;
    }
    setMechanical(element);
    return true;
}

GUIElement* FocusManager::get() const {
    return m_manager.resolve(m_focus);
}

bool FocusManager::isInside(const GUIElement* element) const {
    if (!element) return false;
    for (GUIElement* focused = get(); focused; focused = focused->getParent()) {
        if (focused == element) return true;
    }
    return false;
}

void FocusManager::pushScope() {
    m_scopes.push_back(m_focus);
}

void FocusManager::popScope(bool restore) {
    if (m_scopes.empty()) return;
    ElementHandle saved = m_scopes.back();
    m_scopes.pop_back();
    if (!restore) return;
    setMechanical(m_manager.resolve(saved));
}

void FocusManager::dropIfDead(const std::function<bool(GUIElement*)>& subtreeDead) {
    if (!m_focus.valid()) return;
    if (GUIElement* focus = get()) {
        if (subtreeDead(focus)) {
            m_focus.reset();
            focus->onFocusLost();
        }
    } else {
        m_focus.reset();
    }
}

void FocusManager::prune() {
    if (m_focus.valid() && !get()) {
        m_focus.reset();
    }
}
