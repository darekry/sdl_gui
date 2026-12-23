# FormDialog

Generyczny modalny host dialogu (odpowiednik okna dialogowego Win16) z
rejestrem elementów po `control id`. Dziedziczy po `ModalDialog`, więc jest
overlayem i zamyka się przez `close()/closeWithResult()`.

```cpp
FormDialog form(manager, 40, 40, 360, 160, "Options");
Button* ok = form.addButton(1, "OK", 150, 90, 80, 28);
TextInput* name = form.addEdit(2, "", 150, 20, 180, 26);
form.setOnCommand([&](int id) { if (id == 1) form.end(0); });
```

- `addWidget(id, child)` przyjmuje **tylko** elementy top-level i przepina je
  przez `GUIElement::addChild()`; rejestr nie jest właścicielem dzieci.
- `addStatic / addButton / addEdit / addCustom` tworzą i rejestrują elementy.
- `findItem / getItemRect / setItemVisible / setItemEnabled / setItemText /
  setItemRect` operują po `control id`.
- `setItemText` przywraca przypisany rect (Label nie może „uciec” z
  auto-size po zmianie tekstu).
- `setTitle(std::string_view)` / `getTitle()` — tytuł paska 30 px (ustawiany też w konstruktorze; pusty tytuł = brak paska).
- `end(result)` → `closeWithResult(result)`; `isClosed()`, `getResult()`.
- **Default/Cancel role**: `setDefaultButton(int id)` / `setCancelButton(int id)`
  (aliasy `setDefaultButtonId`/`setCancelButtonId`, gettery
  `getDefaultButtonId()`/`getCancelButtonId()`) nadają zarejestrowanemu
  przyciskowi rolę `DialogButtonRole::Default`/`Cancel`; zmiana id zdejmuje
  rolę z poprzedniego przycisku. `Enter`/`KP_ENTER` aktywuje przycisk Default
  (`performClick()` → `on_command(id)`), `Esc` — Cancel; brak takiego
  przycisku spada do `onConfirm()`/`onCancel()`.
- **Zarządzana linia przycisków**: `addButtonRow(firstId, labels, y = -1,
  buttonHeight = 28, buttonWidth = 90, spacing = 10)` tworzy przyciski o
  kolejnych id (od `firstId`) i zwraca ich listę; układa je wyśrodkowanym
  pasem `StackLayout`. `y < 0` przypina wiersz nad dolnym marginesem.
  `layoutButtonRow(ids, y = -1, spacing = 10, sideMargin = 10)` /
  `autoLayoutButtons(...)` robią to samo dla istniejących id (można wywołać
  ponownie po `setSize`; `layoutChildren()` przelicza zarządzane wiersze
  automatycznie). Elementy umieszczone jawnie poza wierszem zachowują swoje
  recty.
- Tytuł rysowany jest jako pasek 30 px (pusty = brak paska). W
  przeciwieństwie do `DialogBox` formularz **nie jest przeciągalny**.
- Style pochodzą z motywu (`ComponentType::FormDialog` — tło, obramowanie,
  `fillColor`/`textColor` paska tytułu); brak lokalnych kolorów, zmiana motywu
  działa w locie.
- `addButton` podłącza `on_command(id)`, ale nie wymusza zamknięcia.

C API: `sdlgui_form_*`, `sdlgui_form_create_from_items` /
`sdlgui_form_item_desc_t`, `sdlgui_dialog_close_with_result`.
