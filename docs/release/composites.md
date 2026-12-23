# Komponenty złożone

Gotowe, wyższej klasy komponenty dialogowe zbudowane z podstawowych widgetów
(Panel, Label, Button, TextInput, StringGrid, ListView). `DialogBox`,
`FileDialog`, `ColorDialog`, `FormDialog` i `ListDialog`/`ChoiceDialog`
dziedziczą wspólną bazę `ModalDialog` (`MessageBox` to statyczny helper na
`DialogBox`) — wszystkie są **overlayami** (`isOverlay()` zwraca `true`), więc
GUIManager renderuje je w warstwie overlay nad zwykłymi elementami. Dialogi
nie potrzebują własnego okna SDL — żyją wewnątrz jednego renderera.

Modalność jest osobną cechą od warstwy renderowania (`isOverlay` vs
`isModal`): menu, `ContextMenu` i edytor `StringGrid` są overlayami, ale nie
blokują interakcji; otwarty i widoczny dialog (`isModal()` = `true`) jest
**aktywnym modalem**. Aktywny modal blokuje wszystko poza swoim poddrzewem:
zdarzenia wskaźnika (w tym kółko i kontekstowe), klawiaturę, hover/kursor
tła oraz focus. Gdy otwartych jest kilka modalnych dialogów, wygrywa
najwyższy (ostatni dodany) — patrz sekcja [ModalDialog](#modaldialog).

Baza `ModalDialog : Panel` daje:
`close()` (oznacza do usunięcia w `cleanup()`), `closeWithResult(int)` +
`getResult()` (kod wyniku, domyślnie `-1`), `isOpen()`, `isModal()`,
`centerInViewport()` (viewport z managera), `renderOverlay`, opcjonalny scrim
oraz ścieżkę klawiszy: najpierw dzieci, potem role przycisków (Default/Cancel)
i fallback `handleModalKey()` (Esc → Cancel/`onCancel()`, Enter/KP_ENTER →
Default/`onConfirm()`).

## ModalDialog

Wspólna baza wszystkich dialogów (`DialogBox`, `FileDialog`, `ColorDialog`,
`FormDialog`, `ListDialog`).

### Modalność i focus

- `isOverlay()` — zawsze `true`; decyduje o warstwie renderowania
  (`GUIManager` rysuje overlaye w osobnym przebiegu `renderOverlay`).
- `isModal()` — `true` tylko gdy dialog jest otwarty, widoczny i nie jest
  oznaczony do usunięcia (`m_isOpen && m_visible && !isMarkedForDeletion()`).
  Ukrycie dialogu (`setVisible(false)`) natychmiast zdejmuje blokadę i
  przywraca wcześniejszy fokus; ponowne pokazanie reaktywuje modal.
- `GUIManager::getActiveOverlay()` zwraca najwyższy widoczny overlay (także
  niemodalny), a `getActiveModal()` — najwyższy widoczny, nieskasowany overlay
  z `isModal() == true` (albo `nullptr`). `GUIElement::isOverlay()` /
  `isModal()` są wirtualne, więc własne overlaye mogą rozdzielić te pojęcia.
- **Blokada tła**: gdy aktywny jest modal, zdarzenia poza jego poddrzewem są
  konsumowane: klawiatura (w tym skróty menu i gesty menu kontekstowego),
  przyciski/ruch/kółko myszy, hover i kształt kursora tła. Przechwycenie
  myszy (capture) poza modalem jest zwalniane, a stan hover tła czyszczony
  bez wołania callbacków wskaźnika. Zdarzenia w poddrzewie modala działają
  normalnie (pointer callbacks, hover, kursor, fokus).
- **Focus trap**: `Tab`/`Shift+Tab` cyklicznie przechodzą tylko przez
  fokusowalne elementy w poddrzewie aktywnego modala (sam korzeń dialogu nie
  jest dodatkowym przystankiem; fokus spoza modala jest ściągany z powrotem
  do niego). `getKeyboardFocus()` spoza modala nie odbiera klawiszy — są
  kierowane do aktywnego modala.
- **Zapis/przywracanie fokusu**: aktywacja modala zapisuje poprzedni fokus i
  przenosi go na pierwszy fokusowalny element potomny (albo na sam dialog,
  gdy żaden nie istnieje). Fokus jest przywracany na zamknięciu (`close()`,
  `closeWithResult()`), ukryciu (`setVisible(false)`), odłączeniu/zniszczeniu
  oraz przy sprzątaniu osieroconych zakresów w `cleanup()`. Scopes są
  warstwowe: zamknięcie zagnieżdżonego dialogu przywraca fokus do
  poprzedniego modala; podwójne `close()` nie zdejmuje zakresu dwa razy.
  Zapisane uchwyty są generacyjne — usunięty element nie zostawia wiszącego
  wskaźnika. Zakresy żyją w jednym `FocusManager` (owner-tagged, wspólne z
  `ContextMenu`/menu bar); legacy `pushFocusScope()`/`popFocusScope()`
  managera nadal działają dla wywołań bez właściciela. `cleanup()` usuwa
  osierocone zakresy (ukryty/usunięty właściciel), przywracając fokus tylko
  gdy zdejmowany zakres był wierzchołkiem stosu i zapisany element jest nadal
  focusowalny, widoczny i włączony; inaczej czyści fokus.

### Role przycisków i Enter/Esc

```cpp
enum class DialogButtonRole : uint8_t { None = 0, Default, Cancel };
void setDialogButtonRole(DialogButtonRole role);   // GUIElement
DialogButtonRole getDialogButtonRole() const;
```

- `handleModalKey(const SDL_Event&)` (wirtualne): `Enter`/`KP_ENTER` szuka
  pierwszego włączonego, efektywnie widocznego `Button` z rolą `Default`
  (DFS) i wywołuje `Button::performClick()`; gdy brak — `onConfirm()`.
  `Esc` analogicznie szuka `Button` z rolą `Cancel` i woła `performClick()`;
  gdy brak — `onCancel()`. `Enter`/`Esc` z powtórzeniem (`key.repeat`) są
  ignorowane.
- Zdarzenia klawiszy trafiają najpierw do fokusa/dzieci; `Enter` skonsumowany
  przez fokusowany `TextInput` nie uruchamia przycisku Default. Dopiero
  nieobsłużone klawisze spadają do `handleModalKey()`.
- `Button::performClick()` / `Button::click()`: programowy klik tym samym
  torem co rola — odpala `onClick` dokładnie raz, tylko gdy przycisk jest
  włączony, efektywnie widoczny, nieskasowany i nie ma wyłączonego/znaczącego
  do usunięcia przodka; czyści stan `Pressed` i zwalnia capture. Zwraca `true`
  gdy klik dostarczono.

### Scrim

```cpp
void setScrimEnabled(bool enabled);
bool isScrimEnabled() const;
void setScrimColor(SDL_Color color);
SDL_Color getScrimColor() const;
```

- Opcjonalna pełnoekranowa półprzezroczysta zasłona rysowana **za** dialogiem
  w `renderOverlay` (mieszana w trybie `SDL_BLENDMODE_BLEND`, przywraca kolor
  i blendmode renderera). Domyślnie **wyłączona** (`false`) — dotychczasowy
  obraz pikselowy się nie zmienia. Domyślny kolor: `{0, 0, 0, 128}`.
- Scrim obejmuje cały viewport managera i rysuje się tylko gdy dialog jest
  widoczny; działa dla każdego dialogu pochodnego od `ModalDialog` (także
  `ListDialog`, `FormDialog`, `FileDialog`, `ColorDialog`).

### Klawisze i zamykanie

- `close()` jest idempotentne: zamyka modala (zdejmuje zakres/fokus tylko na
  przejściu otwarty → zamknięty), ukrywa element (`setVisible(false)`) i
  oznacza do usunięcia (`markForDeletion()`); usunięcie następuje w
  `cleanup()`.
- `closeWithResult(int result)` zapisuje wynik (`getResult()`) i zamyka.
  Wynik jest ważny do zniszczenia dialogu — odczytaj go przed `cleanup()`.
- `centerInViewport()` centruje dialog w bieżącym viewporcie managera.
- `onConfirm()`/`onCancel()` to wirtualne hooki (domyślnie `onCancel()` woła
  `close()`).

## DialogBox

Dialog z tytułem (opcjonalnie), komunikatem i zestawem przycisków akcji.
Uniwersalny komponent — `Confirm` (Tak/Nie), `Alert` (OK) i `Custom`
(dowolna liczba przycisków). Dziedziczy po `ModalDialog` (a przez niego
`Panel`), więc działa na nim cała baza `GUIElement` (style, anchor,
tooltip itd.) oraz modalne `close()`/`isOpen()`/`closeWithResult()`.

### Tworzenie

Dialogi tworzy się przez **statyczne fabryki**, które zwracają
`std::unique_ptr<DialogBox>` — tak jak zwykłe widgety trzeba je dodać przez
`manager.addElement(std::move(dialog))`. Konstruktor publiczny istnieje, ale
fabryki pokrywają wszystkie praktyczne przypadki.

```cpp
static std::unique_ptr<DialogBox> createConfirm(
    GUIManager& manager,
    std::string_view message,
    std::string_view yesLabel = "Tak",
    std::string_view noLabel = "Nie",
    std::function<void(bool confirmed)> callback = nullptr,
    int width = 400, int height = 150);

static std::unique_ptr<DialogBox> createAlert(
    GUIManager& manager,
    std::string_view message,
    std::string_view okLabel = "OK",
    DialogCallback callback = nullptr,
    int width = 350, int height = 120);

static std::unique_ptr<DialogBox> createCustom(
    GUIManager& manager,
    std::string_view message,
    const std::vector<std::string>& buttonLabels,
    DialogCallback callback = nullptr,
    int width = 400, int height = 150);

static std::unique_ptr<DialogBox> createWithTitle(
    GUIManager& manager,
    std::string_view title,
    std::string_view message,
    const std::vector<std::string>& buttonLabels,
    DialogCallback callback = nullptr,
    int width = 400, int height = 180);
```

- `createConfirm` — dwa przyciski; callback otrzymuje `bool` (`true` = Tak,
  `false` = Nie).
- `createAlert` — jeden przycisk; callback otrzymuje indeks `0`.
- `createCustom` — przyciski z listy `buttonLabels`; callback otrzymuje indeks
  klikniętego przycisku (0-based).
- `createWithTitle` — jak `createCustom`, plus pasek tytułu.

Role przycisków (`DialogButtonRole`) są nadawane automatycznie:

- `Confirm`: przycisk 0 (Tak) = `Default`, przycisk 1 (Nie) = `Cancel`;
- `Alert`: pojedynczy OK = `Default`;
- `Custom` / `WithTitle`: pierwszy przycisk = `Default`, ostatni = `Cancel`
  gdy przycisków jest co najmniej 2 (środkowe = `None`);
- `MessageBox` dziedziczy role po fabrykach `DialogBox` (info/error/warning =
  jeden `Default`; question = `Default` + `Cancel`).

`Enter`/`KP_ENTER` uruchamia przycisk `Default` (np. Tak/OK). `DialogBox`
nadpisuje `Esc` tak, aby zawsze wywołać `onCancel()` → callback(`-1`) +
`close()`, niezależnie od roli przycisku `No`/`Cancel` (zachowanie
dotychczasowe: anulowanie raportuje `-1`, a nie indeks przycisku). Pasek
tytułu i komunikat są theme-driven (brak lokalnych kolorów); komunikat
zawija się do szerokości wnętrza z auto-wysokością.

```cpp
auto dialog = DialogBox::createConfirm(manager, "Czy na pewno usunąć plik?",
                                       "Tak", "Nie",
                                       [](bool confirmed) {
                                           if (confirmed) { /* usuwanie */ }
                                       });
manager.addElement(std::move(dialog));
```

### Najważniejsze metody

| Metoda | Opis |
|--------|------|
| `void setMessage(std::string_view message)` | Zmienia treść komunikatu |
| `void setTitle(std::string_view title)` | Ustawia/zmienia tytuł okna |
| `void autoSize()` / `void autoSize(const SizeLimits& limits)` | Dopasowuje rozmiar do zmierzonego komunikatu, przycisków, paska tytułu i paddingów (opcjonalne `minWidth`/`maxWidth`/`minHeight`/`maxHeight`, zero = bez ograniczenia), potem centruje w viewporcie; kolejne `setMessage`/`setTitle`/zmiany metryk powtarzają auto-size |
| `LayoutSize getPreferredSize() const` / `getPreferredSize(const SizeLimits& limits) const` | Preferowany rozmiar bez mutacji dialogu |
| `void setPaddings(int left, int top, int right, int bottom)` | Nadpisuje domyślny padding (10/10/10/15) |
| `void setButtonHeight(int height)` / `void setTitleBarHeight(int height)` | Wysokość przycisków (domyślnie 35) / paska tytułu (domyślnie 30) |
| `bool hasTitleBar() const` | Czy dialog ma pasek tytułu |
| `void close()` | Zamyka dialog (oznacza do usunięcia; wymaga `cleanup()` w pętli) |
| `bool isOpen() const` | `true` dopóki dialog nie został zamknięty |
| `DialogType getDialogType() const` | Typ dialogu: `Confirm`, `Alert` lub `Custom` |
| `int getLastClickedButton() const` | Indeks ostatnio klikniętego przycisku, `-1` jeśli brak |
| `bool isOverlay() const` | Zawsze `true` — dialog jest overlayem |
| `bool isModal() const` | `true` gdy otwarty, widoczny i nieskasowany |

```cpp
enum class DialogType { Confirm, Alert, Custom };
```

### Callbacki / zdarzenia

- **Confirm**: `std::function<void(bool confirmed)>` — `true` = kliknięto
  `yesLabel`, `false` = kliknięto `noLabel`.
- **Alert / Custom**: `std::function<void(int buttonIndex)>` — indeks
  klikniętego przycisku (0-based, wg kolejności w `buttonLabels`).
- Callback jest opcjonalny (`nullptr` dozwolony).
- Po kliknięciu dowolnego przycisku dialog zamyka się sam; wartość indeksu
  można też odczytać później przez `getLastClickedButton()`.

### Uwagi

- W callbacku nie dotykaj obiektu dialogu — po kliknięciu przycisku jest on
  oznaczony do usunięcia. Jeśli potrzebujesz dostępu do innych widgetów,
  użyj `ElementRef` utworzonego przed `std::move()`.
- `close()` nie usuwa elementu natychmiast — zniknie po `manager.cleanup()`.
- Dialog jest centrowany w oknie automatycznie (nie podajesz pozycji w
  fabryce).
- Dialog jest aktywnym modalem (`isModal()`), dopóki jest otwarty i widoczny:
  blokuje tło i łapie Tab w swoim poddrzewie; może włączyć scrim przez
  `setScrimEnabled(true)` (domyślnie wyłączony).

## MessageBox

Statyczna klasa pomocnicza do szybkich komunikatów — jedna linijka kodu bez
tworzenia i dodawania `DialogBox`. Fabryki **same dodają** element do managera
i zwracają surowy `GUIElement*` (np. do późniejszej manipulacji stylem).
Wymiary okna są dobierane automatycznie do długości tekstu.

### Metody statyczne

```cpp
static GUIElement* showInfo(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> callback = nullptr);

static GUIElement* showError(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> callback = nullptr);

static GUIElement* showWarning(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> callback = nullptr);

static GUIElement* showQuestion(
    GUIManager& manager,
    std::string_view message,
    std::function<void()> onYes,
    std::function<void()> onNo = nullptr);

static GUIElement* showCustom(
    GUIManager& manager,
    std::string_view title,
    std::string_view message,
    std::string_view buttonText = "OK",
    IconType icon = IconType::None,
    std::function<void()> callback = nullptr);
```

```cpp
enum class IconType { None, Info, Warning, Error, Question };
```

### Callbacki / zdarzenia

- `showInfo` / `showError` / `showWarning` — jeden przycisk (OK); callback
  wywoływany po kliknięciu.
- `showQuestion` — dwa przyciski: `onYes` (Tak) i opcjonalny `onNo` (Nie).
- `showCustom` — własny tytuł, treść i tekst przycisku; `IconType` jest
  parametrem zarezerwowanym na przyszłość (ikony nie są jeszcze rysowane).

### Przykład

```cpp
MessageBox::showInfo(manager, "Plik został zapisany.",
                     []() { /* po kliknięciu OK */ });

MessageBox::showError(manager, "Nie można otworzyć pliku.");

MessageBox::showWarning(manager, "Czy chcesz kontynuować?",
                        []() { /* Tak */ },
                        []() { /* Nie */ });

MessageBox::showQuestion(manager, "Zapisać zmiany?",
                         []() { /* Zapisz */ });
```

### Uwagi

- Nie dodawaj zwróconego elementu przez `addElement` — jest już dodany.
- Wewnętrznie `MessageBox` używa `DialogBox`, więc zachowuje się jak overlay
  i aktywny modal; dziedziczy role przycisków (`Default`/`Cancel`), więc
  Enter/Esc działają zgodnie ze ścieżką `ModalDialog`.
- `showCustom` bez argumentów tekstowych przycisku pokaże przycisk „OK".

## FileDialog

Pełnoprawny dialog wyboru pliku: lewy panel z katalogami (wpis „.." wchodzi do
katalogu nadrzędnego), prawy panel z plikami (filtrowane wg wzorca), pasek
bieżącej ścieżki, pole nazwy pliku oraz przyciski akcji
(Open/Save + Cancel). Dwa tryby: `Open` i `Save`.

### Tworzenie

Fabryki **same dodają** dialog do managera i zwracają surowy wskaźnik
`FileDialog*` (nie `unique_ptr` — to wyjątek od reguły widgetów).

```cpp
enum class Mode { Open, Save };
using Callback = std::function<void(const std::string& path)>;

static FileDialog* createOpen(
    GUIManager& manager,
    std::string_view title,
    Callback callback,
    std::string_view startPath = {},
    std::string_view filter = "*.*");

static FileDialog* createSave(
    GUIManager& manager,
    std::string_view title,
    Callback callback,
    std::string_view startPath = {},
    std::string_view filter = "*.*");
```

- `title` — tytuł okna (wyświetlany w pasku tytułu).
- `callback` — wywoływana po potwierdzeniu wyboru; otrzymuje **pełną ścieżkę**
  do pliku. Po wywołaniu callbacka dialog sam się zamyka.
- `startPath` — katalog początkowy; pusty = bieżący katalog roboczy.
- `filter` — wzorzec plików, np. `"*.cpp"` (porównanie rozszerzenia,
  niewrażliwe na wielkość liter); `"*"` lub `"*.*"` = wszystkie pliki.

```cpp
FileDialog* fd = FileDialog::createOpen(
    manager, "Otwórz plik",
    [](const std::string& path) { /* path = np. "/home/user/doc.txt" */ },
    "/home/user", "*.txt");
```

### Najważniejsze metody

| Metoda | Opis |
|--------|------|
| `void setCurrentPath(std::string_view path)` | Programowa nawigacja do katalogu |
| `const std::string& getCurrentPath() const` | Bieżący katalog |
| `const std::string& getSelectedFile() const` | Nazwa zaznaczonego pliku |
| `void close()` | Zamyka dialog (oznacza do usunięcia; wymaga `cleanup()`) |
| `bool isOpen() const` | `true` dopóki dialog jest otwarty |
| `bool isOverlay() const` | Zawsze `true` — dialog jest overlayem |

### Callbacki / zdarzenia

- Tryb `Open`: `callback(path)` wywoływana tylko dla istniejącego, zwykłego
  pliku (ścieżka z katalogu + nazwy, lub absolutna jeśli wpisano absolutną).
- Tryb `Save`: `callback(path)` wywoływana bez weryfikacji istnienia pliku.
- Cancel (lub `close()`) nie wywołuje callbacka.
- Po potwierdzeniu wyboru dialog zamyka się automatycznie.

### Uwagi

- Wskaźnik `FileDialog*` jest ważny tylko dopóki dialog jest otwarty. Po
  `close()`/potwierdzeniu wyboru staje się dangling — nie zapisuj go do
  późniejszego użycia.
- Jeśli w trybie `Open` pole nazwy pliku jest puste przy kliknięciu Open,
  używane jest ostatnie zaznaczenie (`getSelectedFile()`).
- `startPath` i `setCurrentPath()` akceptują ścieżki względne i absolutne.

## ColorDialog

Modalny picker koloru RGB/HSV — pełna strona:
[widgets/ColorDialog.md](widgets/ColorDialog.md).

```cpp
ColorDialog::create(manager, "Wybierz kolor", SDL_Color{98, 114, 164, 255},
                    [](SDL_Color c) { /* zastosuj c po OK */ });
```

Fabryka sama dodaje dialog do managera i centruje go (jak `FileDialog`);
callback `void(SDL_Color)` leci raz po OK (Enter), Cancel/Esc zamyka bez
callbacka. Kolor bieżący/początkowy: `getColor()` / `getInitial()`,
ustawianie programowe: `setColor(c)`. Przykład: `examples/67_color_dialog.cpp`.

## FormDialog

`FormDialog` (generyczny host dialogu z rejestrem control-id) ma własną
stronę: [widgets/FormDialog.md](widgets/FormDialog.md). Wspólna baza
`ModalDialog` opisana jest powyżej.

- **Default/Cancel role**: `setDefaultButton(int id)` / `setCancelButton(int id)`
  (gettery `getDefaultButtonId()`/`getCancelButtonId()`) przypisują rolę
  `DialogButtonRole` zarejestrowanemu przyciskowi, a zmiana id czyszczą rolę
  na poprzednim przycisku. `Enter`/`KP_ENTER` uruchamia przycisk Default
  (przez `performClick()` → `on_command(id)`), `Esc` — Cancel; brak przycisku
  z rolą spada do `onConfirm()`/`onCancel()`.
- **Zarządzana linia przycisków**: `addButtonRow(firstId, labels, y = -1,
  buttonHeight = 28, buttonWidth = 90, spacing = 10)` tworzy przyciski o
  kolejnych id (od `firstId`) i układa je wyśrodkowanym pasem `StackLayout`;
  `y < 0` przypina pas nad dolnym marginesem. `layoutButtonRow(ids, y, spacing,
  sideMargin)` dodaje zarządzany wiersz dla istniejących id. `layoutChildren()`
  przelicza wiersze po zmianie rozmiaru; elementy umieszczone jawnie (poza
  wierszem) zachowują swoje recty.
- Formularz **nie jest przeciągalny** i używa stylu `ComponentType::FormDialog`
  (motyw definiuje go we wszystkich presetach).

## ListDialog / ChoiceDialog

Modalny dialog wyboru jednej pozycji z listy (`ModalDialog` + `ListView` +
OK/Cancel). Pełny opis: [widgets/ListDialog.md](widgets/ListDialog.md).

```cpp
ListDialog* dialog = ListDialog::create(manager, "Cel", "Wybierz pozycję", {
    {"north", "North", true, false},
    {"south", "South", true, true},
});
dialog->setOnSelect([](ListDialog* d, const std::string& id, size_t index) { /* ... */ });
```

- Fabryka centruje dialog, dodaje go jako top-level overlay i zwraca surowy
  wskaźnik; `ChoiceDialog` to alias `ListDialog`.
- Wynik: indeks potwierdzonej pozycji (`>= 0`) lub `-1` po anulowaniu.
- Pozycje niosą `id`, `text`, `enabled`, `current`; `current` jest wyliczane z
  zaznaczenia `ListView` (`getItems()` zwraca wektor po wartości). Wyłączone
  wiersze są pomijane przez nawigację i nie mogą zostać wybrane/potwierdzone;
  brak wybieralnej pozycji → OK/Enter/`confirmSelection()` to no-op.
- Fokus startuje na `ListView`, Tab cykl `ListView` → OK → Cancel; Esc
  anuluje z dowolnego fokusu.
- Styl: powierzchnia `ComponentType::ListDialog`, dzieci z motywów
  `ListView`/`Label`/`Button`; wszystkie presety mają wpis `ListDialog`.
- Rejestracja: `WidgetFactory`/`LayoutParser` (`"ListDialog"`/`"ChoiceDialog"`,
  propsy `title`, `prompt`, `items`, `selectedIndex`), C API
  `sdlgui_list_dialog_*`, przykład C++ `examples/71_list_dialog.cpp` i C
  `examples/c/17_game_features.c`.
