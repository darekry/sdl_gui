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

void FocusManager::pushScope(GUIElement* owner) {
    m_scopes.push_back(Scope{owner ? m_manager.getHandle(owner) : ElementHandle{}, m_focus});
}

void FocusManager::popScope(bool restore) {
    if (m_scopes.empty()) return;
    const ElementHandle saved = m_scopes.back().savedFocus;
    m_scopes.pop_back();
    if (!restore) return;
    restoreSaved(saved);
}

bool FocusManager::popScopeFor(GUIElement* owner, bool restore) {
    if (!owner) return false;
    const ElementHandle handle = m_manager.getHandle(owner);
    for (size_t i = m_scopes.size(); i-- > 0;) {
        const Scope& scope = m_scopes[i];
        const bool matches = (handle.valid() && scope.owner == handle) ||
                             m_manager.resolve(scope.owner) == owner;
        if (!matches) continue;
        const ElementHandle saved = scope.savedFocus;
        const bool wasTop = (i + 1 == m_scopes.size());
        m_scopes.erase(m_scopes.begin() + static_cast<std::ptrdiff_t>(i));
        if (restore && wasTop) {
            restoreSaved(saved);
        }
        return true;
    }
    return false;
}

bool FocusManager::hasScopeFor(const GUIElement* owner) const {
    if (!owner) return false;
    const ElementHandle handle = m_manager.getHandle(owner);
    for (const Scope& scope : m_scopes) {
        if ((handle.valid() && scope.owner == handle) ||
            m_manager.resolve(scope.owner) == owner) {
            return true;
        }
    }
    return false;
}

void FocusManager::restoreSaved(ElementHandle saved) {
    GUIElement* target = m_manager.resolve(saved);
    if (target && m_manager.isElementAlive(target) && target->canGetKeyboardFocus() &&
        target->isInteractive()) {
        setMechanical(target);
    } else {
        setMechanical(nullptr);
    }
}

void FocusManager::pruneScopes() {
    if (m_scopes.empty()) return;
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t i = m_scopes.size(); i-- > 0;) {
            Scope& scope = m_scopes[i];
            if (!scope.owner.valid()) continue; // ownerless legacy scope
            GUIElement* owner = m_manager.resolve(scope.owner);
            const bool stale = !owner || !owner->isVisible() || owner->isMarkedForDeletion();
            if (!stale) continue;
            const ElementHandle saved = scope.savedFocus;
            const bool wasTop = (i + 1 == m_scopes.size());
            m_scopes.erase(m_scopes.begin() + static_cast<std::ptrdiff_t>(i));
            if (wasTop) {
                restoreSaved(saved);
            }
            changed = true;
            break;
        }
    }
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
