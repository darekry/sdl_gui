#pragma once

#include "../gui.hpp"
#include "../button.hpp"
#include "../label.hpp"
#include "modal_dialog.hpp"

#include "std.hpp"

/**
 * @file dialog_box.hpp
 * @brief DialogBox - composite dialog window component
 * 
 * DialogBox is a ready-to-use higher-level component
 * composed of a Panel (background/border), a Label (title/message) and Buttons (actions).
 * 
 * Usage example:
 * @code
 * auto dialog = DialogBox::createConfirm(manager, "Czy na pewno?", "Tak", "Nie",
 *     [](bool confirmed) { if (confirmed) { // action } });
 * manager.addElement(std::move(dialog));
 * @endcode
 */

class DialogBox : public ModalDialog {
public:
    /// Dialog window types
    enum class DialogType {
        Confirm,    ///< Dialog with two buttons (Yes/No or similar)
        Alert,      ///< Dialog with one button (OK)
        Custom      ///< Dialog with custom buttons
    };

    /// Callback invoked after a button is clicked
    using DialogCallback = std::function<void(int buttonIndex)>;

    /**
     * @brief Creates a confirmation dialog (Yes/No)
     * @param manager GUIManager
     * @param message Message content
     * @param yesLabel Text of the "Yes" button (default "Tak")
     * @param noLabel Text of the "No" button (default "Nie")
     * @param callback Function invoked on click (true = Yes, false = No)
     * @param width Window width (default 400)
     * @param height Window height (default 150)
     * @return unique_ptr to the DialogBox
     */
    static std::unique_ptr<DialogBox> createConfirm(
        GUIManager& manager,
        std::string_view message,
        std::string_view yesLabel = "Tak",
        std::string_view noLabel = "Nie",
        std::function<void(bool confirmed)> callback = nullptr,
        int width = 400,
        int height = 150
    );

    /**
     * @brief Creates an alert dialog (OK)
     * @param manager GUIManager
     * @param message Message content
     * @param okLabel Button text (default "OK")
     * @param callback Function invoked after OK is clicked
     * @param width Window width (default 350)
     * @param height Window height (default 120)
     * @return unique_ptr to the DialogBox
     */
    static std::unique_ptr<DialogBox> createAlert(
        GUIManager& manager,
        std::string_view message,
        std::string_view okLabel = "OK",
        DialogCallback callback = nullptr,
        int width = 350,
        int height = 120
    );

    /**
     * @brief Creates a dialog with custom buttons
     * @param manager GUIManager
     * @param message Message content
     * @param buttonLabels List of button labels
     * @param callback Function invoked on click (button index)
     * @param width Window width
     * @param height Window height
     * @return unique_ptr to the DialogBox
     */
    static std::unique_ptr<DialogBox> createCustom(
        GUIManager& manager,
        std::string_view message,
        const std::vector<std::string>& buttonLabels,
        DialogCallback callback = nullptr,
        int width = 400,
        int height = 150
    );

    /**
     * @brief Creates a dialog with a title
     * @param manager GUIManager
     * @param title Window title
     * @param message Message content
     * @param buttonLabels List of button labels
     * @param callback Function invoked on click
     * @param width Window width
     * @param height Window height
     * @return unique_ptr to the DialogBox
     */
    static std::unique_ptr<DialogBox> createWithTitle(
        GUIManager& manager,
        std::string_view title,
        std::string_view message,
        const std::vector<std::string>& buttonLabels,
        DialogCallback callback = nullptr,
        int width = 400,
        int height = 180
    );

    // Constructor (use the static create* methods)
    DialogBox(GUIManager& manager, int x, int y, int width, int height,
              std::string_view message, const std::vector<std::string>& buttonLabels,
              DialogType type, DialogCallback callback = nullptr);

    void setMessage(std::string_view message);

    void setTitle(std::string_view title);

    /// Optional bounds for autoSize()/getPreferredSize(); zero = unconstrained.
    struct SizeLimits {
        int minWidth = 0;
        int maxWidth = 0;
        int minHeight = 0;
        int maxHeight = 0;
    };

    // Fits the dialog to its measured message, buttons, title bar and
    // padding (within the optional min/max bounds), then centers it in the
    // viewport. Additive convenience: the default explicit width/height
    // passed to factories is unchanged until this is called.
    void autoSize();
    void autoSize(const SizeLimits& limits);
    [[nodiscard]] LayoutSize getPreferredSize() const;
    [[nodiscard]] LayoutSize getPreferredSize(const SizeLimits& limits) const;

    // Optional geometry overrides (defaults preserve historical spacing).
    void setPaddings(int left, int top, int right, int bottom);
    void setButtonHeight(int height);
    void setTitleBarHeight(int height);

    [[nodiscard]] bool hasTitleBar() const { return m_hasTitleBar; }

    DialogType getDialogType() const { return m_type; }

    /// Returns the index of the clicked button (-1 if none)
    int getLastClickedButton() const { return m_lastClickedButton; }

    ComponentType getComponentTypeId() const override;

protected:
    void draw(SDL_Renderer* renderer) override;
    // Esc → callback(-1) + close (preserves DialogBox cancel semantics even
    // when a Cancel-role button is marked for other consumers).
    void onCancel() override;
    bool handleModalKey(const SDL_Event& e) override;
    // Pas przycisków jako StackLayout (wycentrowany poziomy strip na dole).
    void layoutChildren() override;

private:
    void createTitleBar(std::string_view title);
    void syncTitleLabelStyle();
    [[nodiscard]] LayoutSize computePreferredSize(const SizeLimits& limits) const;
    [[nodiscard]] int messageTop() const;

    Label* m_messageLabel = nullptr;
    Label* m_titleLabel = nullptr;
    std::vector<Button*> m_buttons;

    DialogType m_type;
    DialogCallback m_callback;
    std::string m_message;
    int m_lastClickedButton = -1;

    // Title bar
    bool m_hasTitleBar = false;
    int m_titleBarHeight = 30;

    // Layout metrics (theme-colored chrome lives in Style/Theme, not here).
    int m_paddingLeft = 10;
    int m_paddingTop = 10;
    int m_paddingRight = 10;
    int m_paddingBottom = 15;
    int m_contentGap = 12;
    int m_buttonHeight = 35;
    int m_buttonSpacing = 10;
    int m_minButtonWidth = 80;

    bool m_autoSized = false;
    std::optional<SDL_Color> m_appliedTitleColor;
};