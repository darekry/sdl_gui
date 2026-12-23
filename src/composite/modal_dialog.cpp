#include "modal_dialog.hpp"
#include "../button.hpp"
#include "../gui_manager.hpp"
#include "../sdl_rect_helpers.hpp"

#include "std.hpp"

namespace {

Button* findRoleButton(GUIElement* root, DialogButtonRole role) {
    if (!root) return nullptr;
    for (const auto& child : root->getChildren()) {
        if (auto* button = dynamic_cast<Button*>(child.get())) {
            if (button->getDialogButtonRole() == role &&
                button->isEnabled() && button->isEffectivelyVisible() &&
                !button->isMarkedForDeletion()) {
                return button;
            }
        }
        if (Button* nested = findRoleButton(child.get(), role)) {
            return nested;
        }
    }
    return nullptr;
}

} // namespace

ModalDialog::ModalDialog(GUIManager& manager, int x, int y, int width, int height)
    : Panel(manager, x, y, width, height) {
    // Focusable by default so it can hold keyboard focus when it has no
    // focusable descendants (and for explicit setKeyboardFocus calls).
    setCanGetKeyboardFocus(true);
}

ModalDialog::~ModalDialog() {
    m_manager.notifyModalDestroyed(this);
}

void ModalDialog::close() {
    // Idempotent: the scope is popped/restored only on the open->closed edge,
    // so a second close() never double-pops focus.
    if (m_isOpen) {
        m_isOpen = false;
        m_manager.notifyModalClosed(this);
    }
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

void ModalDialog::onVisibilityChanged(bool visible) {
    if (!m_isOpen) return;
    if (visible) {
        if (isModal()) {
            m_manager.notifyModalActivated(this);
        }
    } else {
        // Hidden while still open: stop blocking and hand focus back.
        m_manager.notifyModalClosed(this);
    }
}

void ModalDialog::renderOverlay(SDL_Renderer* renderer) {
    if (m_scrimEnabled && m_visible) {
        int width = 0, height = 0;
        m_manager.getWindowSize(width, height);
        if (width > 0 && height > 0) {
            SDL_BlendMode previousBlend = SDL_BLENDMODE_NONE;
            const bool hadBlend = SDL_GetRenderDrawBlendMode(renderer, &previousBlend);
            Uint8 r = 0, g = 0, b = 0, a = 255;
            const bool hadColor = SDL_GetRenderDrawColor(renderer, &r, &g, &b, &a);

            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, m_scrimColor.r, m_scrimColor.g,
                                   m_scrimColor.b, m_scrimColor.a);
            const SDL_FRect scrim{0.0f, 0.0f, static_cast<float>(width),
                                  static_cast<float>(height)};
            SDL_RenderFillRect(renderer, &scrim);

            if (hadColor) {
                SDL_SetRenderDrawColor(renderer, r, g, b, a);
            }
            if (hadBlend) {
                SDL_SetRenderDrawBlendMode(renderer, previousBlend);
            }
        }
    }
    render(renderer);
}

bool ModalDialog::handleModalKey(const SDL_Event& e) {
    if (!m_isOpen || !m_visible) return false;
    if (e.type != SDL_EVENT_KEY_DOWN || e.key.repeat) return false;

    if (e.key.key == SDLK_ESCAPE) {
        if (Button* cancel = findRoleButton(this, DialogButtonRole::Cancel)) {
            cancel->performClick();
        } else {
            onCancel();
        }
        return true;
    }

    if (e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) {
        if (Button* defaultButton = findRoleButton(this, DialogButtonRole::Default)) {
            defaultButton->performClick();
        } else {
            onConfirm();
        }
        return true;
    }

    return false;
}

bool ModalDialog::handleSelf(const SDL_Event& e) {
    if (!m_isOpen || !m_visible) return false;

    // Children already ran in propagateToChildren() — a focused TextInput
    // consumes Enter itself, so the dialog confirm only fires when no child
    // took it.
    if (Panel::handleSelf(e)) return true;
    return handleModalKey(e);
}
