#pragma once

#include "element_handle.hpp"
#include "std.hpp"

class GUIElement;
class GUIManager;

/**
 * @brief Keyboard focus policy and FocusScope stack (point 1b).
 *
 * All focus changes go through here. Widgets must use
 * GUIManager::requestFocus() (policy: focusable + enabled + effectively
 * visible); setKeyboardFocus() is the mechanical primitive kept for
 * internal/legacy callers and for clearing focus on teardown.
 *
 * Focus is stored as a generational ElementHandle, so a destroyed target
 * resolves to null without dangling pointers. FocusScope is a small stack of
 * saved handles used by overlays (context menu, popups) to auto-restore the
 * pre-open focus when they close.
 */
class FocusManager {
public:
    explicit FocusManager(GUIManager& manager) : m_manager(manager) {}

    // Mechanical assignment: grants/clears focus without eligibility checks.
    void setMechanical(GUIElement* element);
    // Policy entry point: only registered, focusable, enabled, effectively
    // visible elements receive focus. nullptr always clears. Returns true when
    // the assignment happened.
    bool request(GUIElement* element);

    [[nodiscard]] GUIElement* get() const;
    [[nodiscard]] bool isInside(const GUIElement* element) const;
    [[nodiscard]] ElementHandle handle() const { return m_focus; }

    // Saves the current focus; popScope(restore=true) hands it back through
    // the focus policy (dead/ineligible targets clear focus). Scopes may be
    // tagged with an owner so closing/pruning restores only that owner's
    // scope; ownerless scopes are the legacy GUIManager::pushFocusScope API.
    void pushScope(GUIElement* owner = nullptr);
    void popScope(bool restore = true);
    bool popScopeFor(GUIElement* owner, bool restore = true);
    [[nodiscard]] bool hasScopeFor(const GUIElement* owner) const;
    // Drops scopes whose tagged owner is dead/hidden/marked; a removed top
    // scope restores its saved focus.
    void pruneScopes();

    // Cleanup helpers: notify + drop when the target subtree is dead, or
    // silently reset a stale handle after destruction.
    void dropIfDead(const std::function<bool(GUIElement*)>& subtreeDead);
    void prune();

private:
    struct Scope {
        ElementHandle owner;
        ElementHandle savedFocus;
    };
    void restoreSaved(ElementHandle saved);

    GUIManager& m_manager;
    ElementHandle m_focus;
    std::vector<Scope> m_scopes;
};
