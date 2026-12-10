# ColorDialog

Modalny picker koloru RGB/HSV: 3 suwaki RGB + 3 suwaki HSV + pole HEX
(`#RRGGBB`) + podgląd stary/nowy kolor + 12 presetów + OK/Cancel. Złożony
z istniejących widgetów (`Slider`, `TextInput`, `Panel`, `Button`, `Label`),
dziedziczy po `ModalDialog` (overlay; Esc = Cancel, Enter = OK).

## Przeznaczenie

`ColorDialog` służy do wyboru koloru w aplikacjach narzędziowych
(narzędzia graficzne, edytory, ustawienia motywu). Kolor początkowy podaje
się w konstruktorze/fabryce; suwaki RGB, HSV i pole HEX synchronizują się
wzajemnie dwukierunkowo (złe HEX jest ignorowane). Dialog nie jest
wymienialny przez `WidgetFactory` — tworzy się go wyłącznie z kodu, jak
pozostałe dialogi kompozytowe.

## Tworzenie

```cpp
static ColorDialog* create(GUIManager& manager,
                           std::string_view title,
                           SDL_Color initial,
                           ColorCallback callback = nullptr);

ColorDialog(GUIManager& manager, int x, int y, int width, int height,
            std::string_view title, SDL_Color initial,
            ColorCallback callback = nullptr);
```

Fabryka `create()` **sama dodaje** dialog do managera, centruje go
w viewport i zwraca surowy wskaźnik (jak `FileDialog::createOpen`) —
nie dodawaj go ponownie przez `addElement`. Bezpośredni konstruktor
wymaga ręcznego `addElement`/`centerInViewport()`.

```cpp
SDL_Color initial{98, 114, 164, 255};
ColorDialog::create(manager, "Wybierz kolor", initial,
                    [](SDL_Color c) { /* zastosuj c */ });
```

## Najważniejsze metody

| Metoda | Opis |
|--------|------|
| `void setColor(SDL_Color c)` | Ustawia bieżący kolor i odświeża suwaki/HEX/podgląd |
| `SDL_Color getColor() const` | Bieżący (wybrany) kolor |
| `SDL_Color getInitial() const` | Kolor początkowy z konstruktora/fabryki |
| `static void rgbToHsv(uint8_t r, uint8_t g, uint8_t b, int& h, int& s, int& v)` | Konwersja RGB→HSV (`h` 0–360, `s`/`v` 0–100); publiczna do testów |
| `static void hsvToRgb(int h, int s, int v, uint8_t& r, uint8_t& g, uint8_t& b)` | Konwersja HSV→RGB |
| `static std::optional<SDL_Color> parseHex(std::string_view text)` | Parsuje `#RRGGBB`/`RRGGBB`; `nullopt` przy złym formacie |

Z `ModalDialog`: `close()` / `closeWithResult(int)` / `getResult()` /
`isOpen()` / `centerInViewport()` — patrz [composites.md](../composites.md).

## Callbacki / zdarzenia

- `ColorCallback = std::function<void(SDL_Color)>` — wywoływany raz,
  po kliknięciu OK (lub Enter), z bieżącym kolorem; dialog zamyka się sam.
- Cancel (przycisk lub Esc) zamyka dialog **bez** wywołania callbacka.
- Zmiana suwaka/HEX aktualizuje wyłącznie podgląd — callback leci dopiero
  przy zatwierdzeniu.

## Przykład

```cpp
auto* dlg = ColorDialog::create(manager, "Kolor tła", {40, 42, 54, 255},
                                [ref](SDL_Color c) {
                                    if (ref) ref->setBackgroundColor(
                                        ElementState::Normal, c);
                                });
```

Siada na wierzchu (overlay) tak jak pozostałe dialogi modalne — fokus
i interakcja nie wychodzą poza dialog do czasu zamknięcia.

## Uwagi

- Synchronizacja RGB↔HSV↔HEX jest strzeżona flagą (`m_syncing`):
  programowe `setValue`/`setText` suwaków i pola HEX nie rekurują.
  Konwersje liczone są tylko w ścieżce zdarzeń, nigdy co klatkę.
- Pole HEX przyjmuje samoistnie `#RRGGBB`; zły format nie zmienia koloru
  (brak błędu do raportowania — popraw wpis).
- 12 presetów to przyciski siatki: klik ustawia kolor jak suwak, ale
  nie zatwierdza dialogu.
- Wskaźnik z `create()` jest ważny tylko do zamknięcia dialogu — po OK/
  Cancel staje się dangling (usunięcie następuje w `cleanup()`).
- Dialog nie jest w `WidgetFactory` ani w parserach layoutu — ręczna
  konstrukcja w kodzie, precedens pozostałych dialogów kompozytowych.

C API: `sdlgui_color_dialog_create` + `sdlgui_color_dialog_set_color` /
`get_color` / `get_initial` — [c_api.md](../c_api.md#colordialog).
Przykład: `examples/67_color_dialog.cpp`, test: `tests/test_color_dialog.cpp`.
