#include "modal_dialog.hpp"
#include "../gui_manager.hpp"
#include "../sdl_rect_helpers.hpp"

#include "std.hpp"

ModalDialog::ModalDialog(GUIManager& manager, int x, int y, int width, int height)
    : Panel(manager, x, y, width, height) {}

void ModalDialog::close() {
    m_isOpen = false;
    // Stop input immediately: the element is erased on the next cleanup(), but
    // until then handleEvent() must not route to its children (the old
    // handleEvent() checked m_isOpen before the child pass).
    setVisible(false);
    markForDeletion();
}

void ModalDialog::closeWithResult(int result) {
    m_result = result;
    close();
}

void ModalDialog::centerInViewport() {
    int screenW = 0, screenH = 0;
    m_manager.getWindowSize(screenW, screenH);
    auto [x, y] = CenterRect(screenW, screenH, m_width, m_height);
    setPosition(x, y);
}

void ModalDialog::renderOverlay(SDL_Renderer* renderer) {
    render(renderer);
}

bool ModalDialog::handleSelf(const SDL_Event& e) {
    if (!m_isOpen || !m_visible) return false;

    // Children already ran in propagateToChildren() — a focused TextInput
    // consumes Enter itself, so the dialog confirm only fires when no child
    // took it.
    if (Panel::handleSelf(e)) return true;

    if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) {
        onCancel();
        return true;
    }

    if (e.type == SDL_EVENT_KEY_DOWN &&
        (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER)) {
        onConfirm();
        return true;
    }

    return false;
}
