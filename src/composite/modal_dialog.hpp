#pragma once

#include "../panel.hpp"

#include "std.hpp"

/**
 * @file modal_dialog.hpp
 * @brief ModalDialog - thin modal base for DialogBox/FileDialog (parity #8).
 *
 * Extracts the duplicated modal boilerplate (close/isOpen/isOverlay + Esc):
 * - modal overlay (`isOverlay() == true`, Tab/OverlayStack handles the rest —
 *   no focus-trap here, GUIManager already provides it);
 * - key path: children first (Panel::handleEvent), then Esc → onCancel,
 *   Enter/KP_ENTER → onConfirm;
 * - `centerInViewport()` helper (viewport from the manager, no 800x600 hardcode).
 *
 * Stays abstract: no getComponentTypeId() override — subclasses keep theirs,
 * so no new ComponentType entry is needed.
 */

class ModalDialog : public Panel {
public:
    ModalDialog(GUIManager& manager, int x, int y, int width, int height);
    ~ModalDialog() override;

    bool isOverlay() const override { return true; }
    bool isModal() const override {
        return m_isOpen && m_visible && !isMarkedForDeletion();
    }

    /// Closes the dialog (removes the element on next cleanup()).
    void close();
    /// Closes and stores the result code read by getResult().
    void closeWithResult(int result);
    [[nodiscard]] bool isOpen() const { return m_isOpen; }
    /// Result code (default -1). Valid until the dialog is destroyed; read it
    /// before the owning cleanup() pass drops the element.
    [[nodiscard]] int getResult() const { return m_result; }

    /// Centers the dialog in the current viewport (manager window size).
    void centerInViewport();

    // Optional full-viewport translucent scrim painted behind the dialog.
    // Disabled by default so existing pixel output is unchanged.
    void setScrimEnabled(bool enabled) { m_scrimEnabled = enabled; }
    [[nodiscard]] bool isScrimEnabled() const { return m_scrimEnabled; }
    void setScrimColor(SDL_Color color) { m_scrimColor = color; }
    [[nodiscard]] SDL_Color getScrimColor() const { return m_scrimColor; }

    // Modal Dialog Enter/Esc path: child-first from the dispatcher; this is
    // also called as the fallback when a focused descendant did not consume
    // the key. Default/Cancel roles activate via Button::performClick().
    virtual bool handleModalKey(const SDL_Event& e);

    // Modal dialogs paint in the overlay pass (GUIManager skips isOverlay()
    // elements in the normal pass). Base GUIElement::renderOverlay() is a
    // deliberate no-op since the focus-outline fix — without this override
    // dialogs would hit-test but stay invisible.
    void renderOverlay(SDL_Renderer* renderer) override;

protected:
    bool handleSelf(const SDL_Event& e) override;
    void onVisibilityChanged(bool visible) override;
    virtual void onConfirm() {}
    virtual void onCancel() { close(); }

    bool m_isOpen = true;
    int m_result = -1;
    bool m_scrimEnabled = false;
    SDL_Color m_scrimColor = {0, 0, 0, 128};
};
