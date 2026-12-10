# MenuList

Modalna lista w stylu MenuZ: nagłówek + siatka wierszy, wiersze disabled,
preselekcja, kod anulowania i opcjonalny timer. To nie jest `MenuBar` ani
`MenuPopup` — element jest overlayem i sam rysuje swoje wiersze.

```cpp
MenuList list(manager, 40, 40, 300, 200, "Main Menu", {
    {"New Game", 1, true},
    {"Load Game", 2, true},
    {"Preferences", 3, false},
    {"Quit", 4, true},
});
list.setColumns(2);            // pozycje w wierszu (row-major)
list.setPreselect(1);
list.setCancelId(99);
list.setOnSelect([&](int id, std::string_view) { /* ... */ });
list.setOnTick([&] { /* timer 100 ms */ });
list.setTimerMs(100);
```

- Klawiatura: strzałki, Tab/Shift+Tab, Enter, Esc, pierwsza litera.
  Wiersze disabled są pomijane, nawigacja zawija.
- Mysz: hover/press/click; klik w disabled nie zaznacza.

## Najważniejsze metody

| Metoda | Opis |
|--------|------|
| `void setItems(std::vector<Item> items)` | Zastępuje całą listę (`Item{text, id, enabled}`) |
| `void addItem(std::string_view text, int id, bool enabled = true)` | Dopisuje pozycję |
| `size_t getItemCount() const` / `const Item* getItem(size_t index) const` | Liczba pozycji / pozycja po indeksie (`nullptr` poza zakresem) |
| `void setColumns(int columns)` / `int getColumns() const` | Pozycje w wierszu, row-major (clamp ≥ 1) |
| `void setTitleWidth(int px)` | Minimalna szerokość nagłówka w pikselach (`0` = tylko tekst) |
| `void setDisabledMask(uint32_t mask)` / `uint32_t getDisabledMask() const` | Bit `i` wyłącza pozycję `i` (CivLin max 24) |
| `void setPreselect(int item_id)` | Wstępne zaznaczenie po id (`-1` = pierwsza wybieralna) |
| `void setCancelId(int item_id)` | Id raportowane po Esc |
| `void setTimerMs(uint32_t ms)` / `uint32_t getTimerMs() const` | Interwał ticka (`0` wyłącza timer) |
| `void setOnSelect(SelectCallback)` | `void(int item_id, std::string_view text)` — po Enter/kliku |
| `void setOnTick(TickCallback)` | `void()` — okresowo z timera managera |
| `void setRowCallback(RowCallback)` | Własne rysowanie wiersza `(renderer, row_rect, text, item_id, selected, enabled)`; rect w współrzędnych okna |
| `int getSelectedId() const` | Ostatnio aktywowany id (Enter) lub id anulowania (Esc); `-1` przed aktywacją |
| `int getSelectedIndex() const` | Indeks zaznaczonej pozycji (`-1` = brak) |

`MenuList` jest overlayem rysowanym direct (`wantsDirectRender`) —
nie buduje dzieci-widgetów; renderuje wiersze sam (`drawDirect` na
lease'ach tekstur), więc zmiana stanu nie przebudowuje hierarchii.

C API: `sdlgui_menu_list_*`.
