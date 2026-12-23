# ListDialog

Modalny dialog wyboru jednej pozycji z listy — cienka kompozycja
`ModalDialog` + `ListView` + przycisków OK/Cancel. Użyj go, gdy użytkownik ma
wybrać jedną wartość z listy (cel ruchu, rozmiar mapy, opcję itp.), a wynik ma
być dostępny jako indeks lub identyfikator pozycji. `ChoiceDialog` to alias
`ListDialog`.

## Przeznaczenie

Pozycje listy mają `id` (opcjonalny stabilny identyfikator), `text`, flagę
`enabled` oraz `current` (wstępne zaznaczenie). Wiersze wyłączone są
przyciemnione i pomijane przez nawigację klawiaturową; nie da się ich wybrać
ani potwierdzić. Potwierdzenie bez żadnej wybieralnej pozycji jest no-opem
(dialog zostaje otwarty, wynik się nie zmienia).

Konwencja wyniku (dziedziczona z `ModalDialog::getResult()`):

- potwierdzony wybór — zero-based indeks pozycji (`>= 0`),
- anulowanie przez Esc/Cancel — `-1`.

Fokus startuje na `ListView`; Tab cyklicznie przechodzi przez
`ListView` → OK → Cancel → `ListView`. Wygląd pochodzi z motywu: powierzchnia
dialogu z `ComponentType::ListDialog`, lista z `ListView`, teksty z `Label`,
przyciski z `Button` — brak lokalnych, zaszytych kolorów.

## Tworzenie

```cpp
struct ListDialogItem {
    std::string id;
    std::string text;
    bool enabled = true;
    bool current = false;
};

static ListDialog* create(GUIManager& manager,
                          std::string_view title = "",
                          std::string_view prompt = "",
                          std::vector<ListDialogItem> items = {},
                          int width = 460, int height = 340);

ListDialog(GUIManager& manager, int x, int y,
           int width = 460, int height = 340,
           std::string_view title = "", std::string_view prompt = "");
```

`create` centruje dialog w viewporcie, dodaje go do managera jako top-level
overlay, ustawia listę pozycji i fokus na `ListView`, po czym zwraca surowy
wskaźnik (`ListDialog*`). Podobnie jak inne dialogi powinien być elementem
top-level — nie dodawaj go jako dziecka zwykłego panelu. Konstruktor tworzy
dialog w podanych współrzędnych, przelicza layout, ustawia fokus na
`ListView` i nie dodaje go do managera. Dialog jest przeciągalny
(`setDraggable(true)`).

```cpp
std::vector<ListDialogItem> items = {
    {"north", "North settlement", true, false},
    {"east", "East settlement", true, false},
    {"ruins", "Ruins (unavailable)", false, false},
    {"south", "South settlement", true, true},
};

ListDialog* dialog = ListDialog::create(guiManager, "Choose destination",
                                        "Pick one enabled entry.", std::move(items));
```

Typy pomocnicze klas:

```cpp
using Item = ListDialogItem;
using SelectCallback =
    std::function<void(ListDialog*, const std::string& id, size_t index)>;
using CancelCallback = std::function<void(ListDialog*)>;
using SelectionChangeCallback =
    std::function<void(ListDialog*, const std::string& id, size_t index)>;
```

`kDefaultWidth = 460`, `kDefaultHeight = 340`.

## Najważniejsze metody

### Tytuł, prompt i pozycje

| Metoda | Opis |
|--------|------|
| `void setTitle(std::string_view title)` / `const std::string& getTitle() const` | Tytuł (pusty = ukryty) |
| `void setPrompt(std::string_view prompt)` / `const std::string& getPrompt() const` | Prompt pod tytułem (pusty = ukryty) |
| `void setItems(std::vector<ListDialogItem> items)` | Zastępuje listę; zaznacza pierwszy włączony element z `current`, a gdy go brak — pierwszy włączony |
| `void addItem(ListDialogItem item)` | Dopisuje pozycję; `current` zaznacza nową pozycję, brak zaznaczenia wybiera pierwszy włączony |
| `void clearItems()` | Czyści pozycje i zaznaczenie |
| `std::vector<ListDialogItem> getItems() const` | Bieżące pozycje budowane po wartości z `ListView` (`id`, `text`, `enabled`, `current` wyliczone z zaznaczenia) |

`ListDialog` nie utrzymuje lustrzanej kopii listy: źródłem prawdy jest
`ListView` (`RowMetadata::id`/`enabled`, tekst i zaznaczenie). `current` w
zwracanych pozycjach jest wyliczane z zaznaczonego wiersza; wyłączony element z
`current` jest ignorowany przy `setItems`/`addItem`. Puste `text` nie jest
filtrowane w API C++.

### Wybór i potwierdzenie

| Metoda | Opis |
|--------|------|
| `bool setSelectedId(std::string_view id)` | Zaznacza pierwszy włączony element o danym `id`; `false` gdy brak lub wyłączony |
| `std::optional<size_t> getSelectedIndex() const` | Indeks zaznaczonej włączonej pozycji; puste gdy brak/disabled |
| `std::optional<std::string> getSelectedId() const` | Identyfikator zaznaczonej włączonej pozycji; puste gdy brak |
| `bool confirmSelection()` | Potwierdza włączone zaznaczenie: ustawia wynik `index`, woła `onSelect`, zamyka dialog. `false` (dialog otwarty) gdy brak wyboru lub już zamknięty |
| `void setButtonLabels(std::string_view okLabel, std::string_view cancelLabel)` | Zmienia etykiety przycisków (min. szerokość 84 px, przelicza layout) |
| `ListView* getListView() const` | Wewnętrzna lista (własność dialogu) |
| `Button* getOkButton() const` / `Button* getCancelButton() const` | Przyciski akcji (własność dialogu) |
| `ComponentType getComponentTypeId() const` | `ComponentType::ListDialog` |

Metody bazowe z `ModalDialog`: `close()`, `closeWithResult(int)`,
`getResult()`, `isOpen()`, `centerInViewport()`, `isOverlay()`, `isModal()` oraz
API scrim (`setScrimEnabled`/`setScrimColor`, patrz
[composites.md](../composites.md)).

## Callbacki / zdarzenia

| Metoda | Typ | Kiedy wywoływany |
|--------|-----|------------------|
| `void setOnSelect(SelectCallback cb)` | `void(ListDialog*, const std::string& id, size_t index)` | Po potwierdzeniu (OK, Enter na liście, dwuklik wiersza); przed zamknięciem |
| `void setOnCancel(CancelCallback cb)` | `void(ListDialog*)` | Po anulowaniu (Esc, przycisk Cancel) |
| `void setOnSelectionChange(SelectionChangeCallback cb)` | `void(ListDialog*, const std::string& id, size_t index)` | Zmiana zaznaczenia `ListView` na włączony wiersz |

`confirmSelection()` ustawia wynik przed callbackiem `onSelect`, więc
`getResult()` jest już dostępny w callbacku. Anulowanie ustawia wynik `-1`
przed callbackiem `onCancel`. `close()` wywołane bezpośrednio nie odpala
`onCancel` (domyka dialog bez callbacku).

### Klawiatura i mysz

- `ListView` dziedziczy nawigację `StringGrid`: strzałki góra/dół (pomijają
  wiersze wyłączone), `PageUp`/`PageDown`, `Home`/`End`, typeahead oraz
  `Enter`/`KP_Enter` aktywujący zaznaczony włączony wiersz — w dialogu oznacza
  to potwierdzenie wyboru.
- Dwuklik wiersza potwierdza ten wiersz (o ile jest włączony).
- `Esc` anuluje dialog niezależnie od tego, czy fokus jest na liście, OK,
  Cancel czy samym dialogu.
- Fokus na przycisku OK/Cancel obsługuje standardowe zachowanie `Button`
  (Enter/Space aktywuje przycisk po zwolnieniu klawisza).
- Tab/Shift+Tab cykl tylko w obrębie dialogu (focus trap aktywnego
  `ModalDialog`); kliknięcia/ruch/kółko poza dialogiem są blokowane.

## Motyw i layout

- `setTitle`/`setPrompt` zawijają tekst do szerokości wnętrza dialogu przez
  `Label::setWrapWidth` i automatyczną wysokość; ukrywają pusty tytuł/prompt.
- `ListView` wypełnia środek dialogu; przyciski OK i Cancel są układane w
  prawym dolnym rogu pasem poziomym (`StackLayout`).
- Rozmiar zmieniony przez `setSize` przelicza layout przez `layoutChildren()`
  (lista i etykiety dopasowują się do nowej szerokości/wysokości).
- Style w presetach motywów: Win95 (płaska powierzchnia Face + granatowy pasek
  w stylu `Style::fillColor`/`textColor`), Light/Dark/HighContrast — dialog
  używa `ComponentType::ListDialog`, dzieci własnych typów. Zmiana motywu
  działa w czasie działania programu.

## Przykład

```cpp
#include "sdl_gui.hpp"

int main(int, char**) {
    try {
        SDLApp app("ListDialog", 640, 480);
        GUIManager manager(app.getRenderer(), Viewport{640, 480});
        manager.setTheme(ThemePresets::createDarkTheme());

        auto status = manager.create<Label>(20, 20, "Wybierz cel");
        auto statusRef = manager.makeRef(status);

        Button* open = manager.create<Button>(20, 60, 200, 36, "Wybierz...");
        open->setOnClickCallback([&manager, statusRef](GUIElement*) {
            std::vector<ListDialogItem> items = {
                {"north", "North settlement", true, false},
                {"east", "East settlement", true, false},
                {"ruins", "Ruins (unavailable)", false, false},
                {"south", "South settlement", true, true},
            };
            ListDialog* dialog = ListDialog::create(manager, "Cel podróży",
                                                    "Wybierz jedną pozycję.",
                                                    std::move(items));
            dialog->setOnSelect([statusRef](ListDialog* d, const std::string& id,
                                            size_t index) {
                if (statusRef) {
                    statusRef->setText("Wybrano " + id + " (index " +
                                       std::to_string(index) + ", result " +
                                       std::to_string(d->getResult()) + ")");
                }
            });
            dialog->setOnCancel([statusRef](ListDialog* d) {
                if (statusRef) {
                    statusRef->setText("Anulowano (result " +
                                       std::to_string(d->getResult()) + ")");
                }
            });
        });

        bool quit = false;
        SDL_Event e;
        while (!quit) {
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) quit = true;
                manager.processEvent(e);
            }
            manager.update();
            manager.cleanup();
            SDL_SetRenderDrawColor(app.getRenderer(), 40, 42, 54, 255);
            SDL_RenderClear(app.getRenderer());
            manager.render();
            SDL_RenderPresent(app.getRenderer());
        }
    } catch (const std::runtime_error& ex) {
        std::fprintf(stderr, "%s\n", ex.what());
        return 1;
    }
    return 0;
}
```

## Uwagi

- **Wynik czytaj przed `cleanup()`**: `confirmSelection()`/`onCancel()` zamykają
  dialog (`markForDeletion()`); po zamknięciu i `cleanup()` wskaźnik dialogu
  staje się wiszący. W callbackach nie zapisuj wskaźnika dialogu na później —
  użyj `ElementRef` do innych widgetów.
- **Brak wybieralnej pozycji**: pusta lista lub wszystkie wiersze wyłączone
  oznaczają `getSelectedIndex()`/`getSelectedId()` = puste, a OK/Enter/`confirmSelection()`
  nic nie robią (dialog zostaje otwarty z wynikiem `-1`).
- **Rejestracja w parserze/fabryce**: `WidgetFactory`/`LayoutParser` znają
  typy `"ListDialog"` i `"ChoiceDialog"` z propsami `title`, `prompt`, `items`
  (lista obiektów `{text, id, enabled, current}` lub lista tekstów po
  przecinku) i `selectedIndex` (wybiera włączoną pozycję, oznaczając ją
  `current`). `ListDialog::create` oraz fabryka C (`sdlgui_list_dialog_create`)
  dodają dialog jako top-level; tworzenie przez `WidgetFactory` zwraca element,
  który trzeba dodać samodzielnie (`addElement` lub drzewo parsera).
- **C API**: `sdlgui_list_dialog_*` (pełny opis w [c_api.md](../c_api.md)).
- Przykład C++: `examples/71_list_dialog.cpp`; przykład C:
  `examples/c/17_game_features.c`.
