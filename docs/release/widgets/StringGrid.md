# StringGrid

Tabela komórek tekstowych z sortowaniem, zaznaczaniem zakresów, edycją w miejscu, nagłówkami kolumn i wierszy oraz wbudowanymi paskami przewijania. Użyj go wszędzie tam, gdzie potrzebujesz danych w formie siatki (tabele, arkusze, przeglądarki danych).

## Przeznaczenie

StringGrid renderuje dane jako siatkę wierszy × kolumn. Wiersze i kolumny dodaje się przez `setRowCount`/`setColumnCount`, a zawartość ustawia przez `setCellText` lub hurtowo przez `setRows`/`setRow`/`insertRow`. Każdy wiersz i każda komórka mogą mieć metadata (identyfikator wiersza, włączony/wyłączony, kolory, ikona, stan zaznaczenia). Kliknięcie nagłówka kolumny sortuje dane (cykl: brak → rosnąco → malejąco → brak); można też sortować programowo i podpiąć własne funkcje porównujące per kolumna — metadata wierszy i komórek przesuwa się razem z danymi. Kliknięcie i przeciągnięcie zaznacza komórkę lub prostokątny zakres; `Ctrl+C` kopiuje zaznaczenie do schowka. Wyłączone wiersze są przyciemnione i pomijane przy zaznaczaniu, nawigacji klawiaturą oraz typeaheadzie. Po włączeniu `setEditable(true)` komórkę edytuje się w miejscu (Enter rozpoczyna edycję lub wywołuje callback aktywacji, Escape przerywa). Poziome i pionowe przewijanie realizują wbudowane paski (`Slider`), działa też kółko myszy. Jest to największy widget biblioteki — większość jego zachowań można sterować przez settery i callbacki (w tym warianty `*WithId` z identyfikatorem wiersza).

## Tworzenie

```cpp
StringGrid(GUIManager& manager, int x, int y, int width, int height,
           size_t initialRows = 0, size_t initialCols = 0);
```

`initialRows`/`initialCols` to opcjonalny wstępny rozmiar siatki (można pominąć i ustawić wymiary później). Widget dziedziczy po `Panel` (można go dodać jako dziecko innego elementu; współrzędne są wtedy względne rodzica).

```cpp
auto grid = std::make_unique<StringGrid>(manager, 10, 10, 560, 300, 5, 4);
manager.addElement(std::move(grid));

// albo przez skrót:
StringGrid* grid = manager.create<StringGrid>(10, 10, 560, 300, 5, 4);
```

Typy pomocnicze (w `sdl_gui.hpp`):

```cpp
enum class SortDirection { None, Ascending, Descending };

struct CellCoord {
    size_t row;
    size_t col;
    [[nodiscard]] bool isValid() const;              // row != SIZE_MAX && col != SIZE_MAX
    static CellCoord invalid();                      // {SIZE_MAX, SIZE_MAX}
    bool operator==(const CellCoord&) const;
    bool operator!=(const CellCoord&) const;
};

struct SelectionRange {
    CellCoord start;
    CellCoord end;
    [[nodiscard]] bool isValid() const;              // oba końce poprawne
    [[nodiscard]] SelectionRange normalized() const; // start <= end (po wierszach i kolumnach)
};

struct CellMetadata {
    std::optional<SDL_Color> backgroundColor;
    std::optional<SDL_Color> textColor;
    std::optional<std::string> icon;                 // ścieżka tekstury (TextureManager)
};

struct RowMetadata {
    std::string id;                                  // stabilny identyfikator wiersza (callbacki *WithId)
    bool enabled = true;
    bool selected = false;                           // pochodne: wyliczane przy odczycie z zaznaczenia
    bool current = false;                            // pochodne: wskazuje wiersz aktywnej komórki
    std::optional<SDL_Color> backgroundColor;
    std::optional<SDL_Color> textColor;
    std::optional<std::string> icon;
};

struct GridRow {
    std::vector<std::string> cells;
    RowMetadata metadata;
};
```

`RowMetadata`/`CellMetadata` są opcjonalne: brak koloru oznacza dziedziczenie
z niższego poziomu (komórka → wiersz → styl/motyw). `icon` to ścieżka tekstury
ładowanej przez `TextureManager`; ikona komórki ma pierwszeństwo przed ikoną
wiersza i jest rysowana po lewej stronie tekstu.

## Najważniejsze metody

### Dane

| Metoda | Opis |
|--------|------|
| `void setRowCount(size_t rows)` | Ustawia liczbę wierszy (dodaje/pomniejsza siatkę) |
| `void setColumnCount(size_t cols)` | Ustawia liczbę kolumn |
| `size_t getRowCount() const` | Liczba wierszy |
| `size_t getColumnCount() const` | Liczba kolumn |
| `void setCellText(size_t row, size_t col, std::string_view text)` | Wstawia tekst do komórki |
| `std::string_view getCellText(size_t row, size_t col) const` | Zwraca tekst komórki (widok ważny do następnej modyfikacji siatki) |
| `void clear()` | Czyści wszystkie wiersze i metadata (liczba kolumn zostaje) |
| `void setRows(std::vector<GridRow> rows)` | Ustawia całą zawartość i metadata (liczba kolumn rozszerza się do najdłuższego wiersza; czyści zaznaczenie) |
| `void setRow(size_t row, const std::vector<std::string>& cells, const RowMetadata& metadata = {})` | Nadpisuje komórki i metadata istniejącego wiersza; puste `metadata.id` zachowuje dotychczasowy id |
| `void insertRow(size_t row, const std::vector<std::string>& cells = {}, const RowMetadata& metadata = {})` | Wstawia wiersz na pozycji `row` (poza zakresem = na końcu); metadata przesuwa się z wierszami |
| `void removeRow(size_t row)` | Usuwa wiersz i jego metadata; koryguje zaznaczenie i woła callbacki zmiany zaznaczenia, gdy się zmieni |

### Metadata wierszy i komórek

| Metoda | Opis |
|--------|------|
| `void setRowMetadata(size_t row, const RowMetadata& metadata)` / `RowMetadata getRowMetadata(size_t row) const` | Ustawia/zwraca pełne metadata wiersza (puste `id` zachowuje istniejące) |
| `void setRowId(size_t row, std::string id)` / `std::string_view getRowId(size_t row) const` | Stabilny identyfikator wiersza przekazywany w callbackach `*WithId` |
| `void setRowEnabled(size_t row, bool enabled)` / `bool isRowEnabled(size_t row) const` | Włącza/wyłącza wiersz; wyłączenie zaznaczonego wiersza czyści zaznaczenie |
| `void setRowSelected(size_t row, bool selected)` / `bool isRowSelected(size_t row) const` | Zaznacza/odznacza wiersz; `true` wybiera komórkę (0,0) i respektuje `enabled` |
| `void setCurrentRow(size_t row)` / `bool isRowCurrent(size_t row) const` | Bieżący wiersz (aktywna komórka); `setCurrentRow` jest równoważne `setRowSelected(row, true)` |
| `void setRowBackgroundColor(size_t row, std::optional<SDL_Color> color)` | Tło całego wiersza (nadpisywane przez kolor komórki) |
| `void setRowTextColor(size_t row, std::optional<SDL_Color> color)` | Kolor tekstu wiersza (nadpisywany przez kolor komórki) |
| `void setRowIcon(size_t row, std::optional<std::string> icon)` | Ikona wiersza (nadpisywana przez ikonę komórki) |
| `void setCellMetadata(size_t row, size_t col, const CellMetadata& metadata)` / `CellMetadata getCellMetadata(size_t row, size_t col) const` | Pełne metadata komórki |
| `void setCellBackgroundColor(size_t row, size_t col, std::optional<SDL_Color> color)` / `void setCellTextColor(size_t row, size_t col, std::optional<SDL_Color> color)` / `void setCellIcon(size_t row, size_t col, std::optional<std::string> icon)` | Skróty ustawiające pojedyncze pole `CellMetadata` |

Dane trzymane są w jednym rekordzie wiersza (komórki, `RowMetadata`, metadata
komórek i lease'y tekstur); `setRows`/`setRow`/`insertRow`/`removeRow` i
sortowanie przenoszą cały rekord atomowo. `selected`/`current` w
`RowMetadata` są wyliczane przy odczycie (`getRowMetadata`/`isRow*`) z bieżącego
zaznaczenia. Zmniejszenie liczby wierszy lub kolumn przycina zaznaczenie
(aktywną komórkę i zakres) do nowych granic; gdy wymiar spada do zera,
zaznaczenie jest czyszczone. Resize nie woła callbacków zaznaczenia.
`clear()` usuwa wiersze razem z metadata (liczba kolumn zostaje). Wiersze
wyłączone (`enabled == false`) są rysowane przyciemnione
(tło × 0,82, tekst × 0,5), odrzucane przez programowe i myszowe zaznaczanie,
pomijane przez nawigację klawiaturą i typeahead; kliknięcie takiego wiersza
nie woła callbacków kliknięcia. Ikona może nie istnieć w zasobach — wtedy
rysowany jest sam tekst.

```cpp
RowMetadata meta;
meta.id = "row-42";
meta.backgroundColor = SDL_Color{40, 44, 52, 255};

CellMetadata cell;
cell.textColor = SDL_Color{255, 220, 120, 255};
cell.icon = "assets/icons/warn.png";

grid->setRows({GridRow{{"A", "B"}, meta}});
grid->setCellMetadata(0, 0, cell);
```

### Sortowanie

| Metoda | Opis |
|--------|------|
| `void sortByColumn(size_t col, SortDirection dir)` | Sortuje wiersze wg tekstu kolumny `col` |
| `SortDirection getSortDirection() const` | Aktualny kierunek sortowania |
| `size_t getSortColumn() const` | Indeks sortowanej kolumny |
| `void setCustomComparator(size_t col, CompareFunc func)` | Własny komparator dla kolumny; `CompareFunc = std::function<bool(const std::string& a, const std::string& b)>` — zwraca `true`, gdy `a` ma być przed `b` (dla sortowania rosnącego) |
| `void clearCustomComparator(size_t col)` | Usuwa komparator dla kolumny |
| `void clearAllCustomComparators()` | Usuwa wszystkie komparatory |
| `bool hasCustomComparator(size_t col) const` | Czy kolumna ma własny komparator |

Kliknięcie nagłówka kolumny również sortuje (cykl `None → Ascending → Descending → None`), z użyciem komparatora, jeśli ustawiony.

### Geometria i nagłówki

| Metoda | Opis |
|--------|------|
| `void setColumnWidth(size_t col, int width)` | Szerokość kolumny w pikselach |
| `void setRowHeight(int height)` | Wysokość wiersza (domyślnie 24) |
| `void setHeaderHeight(int height)` | Wysokość nagłówków kolumn (domyślnie 28) |
| `void setRowHeaderWidth(int width)` | Szerokość nagłówków wierszy (domyślnie 50) |
| `void setColumnHeader(size_t col, std::string_view text)` | Tekst nagłówka kolumny |
| `void setShowRowHeaders(bool show)` | Pokaż/ukryj nagłówki wierszy |
| `void setShowColumnHeaders(bool show)` | Pokaż/ukryj nagłówki kolumn |

### Zaznaczanie

| Metoda | Opis |
|--------|------|
| `void setSelectedCell(size_t row, size_t col)` | Zaznacza pojedynczą komórkę |
| `void setSelectionRange(size_t startRow, size_t startCol, size_t endRow, size_t endCol)` | Zaznacza prostokątny zakres |
| `void clearSelection()` | Czyści zaznaczenie |
| `std::optional<CellCoord> getSelectedCell() const` | Zaznaczona komórka (puste, gdy brak) |
| `std::optional<SelectionRange> getSelectionRange() const` | Zaznaczony zakres (puste, gdy brak) |

Zaznaczenie myszą: klik = pojedyncza komórka, przeciągnięcie = zakres.
Zaznaczenie programowe i myszą odrzuca wiersze wyłączone (`isRowEnabled() ==
false`): `setSelectedCell` wymaga włączonego wiersza, `setSelectionRange` —
włączonych wierszy początkowego i końcowego, a kliknięcie wyłączonego wiersza
nie zmienia zaznaczenia ani nie woła callbacków. Wyłączenie wiersza objętego
zaznaczeniem automatycznie czyści zaznaczenie. Pola wiersza
`selected`/`current` (w `getRowMetadata`) są wyliczane z zaznaczenia:
`selected` obejmuje wszystkie wiersze zakresu, `current` wskazuje wiersz
aktywnej komórki.

### Edycja w miejscu

| Metoda | Opis |
|--------|------|
| `void setEditable(bool editable)` | Włącza/wyłącza edycję (domyślnie włączona) |
| `bool isEditable() const` | Czy edycja włączona |
| `void startEditing(size_t row, size_t col)` | Rozpoczyna edycję komórki (nad komórką pojawia się `TextInput`) |
| `void stopEditing()` | Kończy edycję (wywołuje callback `setOnCellEdit`) |
| `bool isEditing() const` | Czy trwa edycja |

Skróty klawiszowe: `Enter`/`KP_Enter` na zaznaczonej komórce wywołuje
callbacki aktywacji (`setOnCellActivate`/`setOnCellActivateWithId`), jeśli są
ustawione; w przeciwnym razie (przy `setEditable(true)`) rozpoczyna edycję.
`Escape` przerywa edycję.

### Nawigacja klawiaturą i typeahead

Przy fokusie klawiatury i istniejącym zaznaczeniu:

- `Strzałki lewo/prawo` zmieniają kolumnę, `Strzałki góra/dół` — wiersz
  (pomijając wiersze wyłączone).
- `Home`/`End` skaczą do pierwszego/ostatniego włączonego wiersza.
- `PageUp`/`PageDown` przesuwają o visible stronę wierszy (wysokość obszaru
  komórek / wysokość wiersza), pomijając wiersze wyłączone.
- `Ctrl+C` kopiuje zaznaczenie do schowka; `Enter`/`Escape` patrz edycja.
- Typeahead: drukowalne znaki ASCII (bez Ctrl/Alt/GUI) budują bufor
  wyszukiwania nieczuły na wielkość liter; pasuje prefiks dowolnej komórki
  wiersza, wyszukiwanie zaczyna się po bieżącym wierszu i zawija, pomijając
  wiersze wyłączone. Po 500 ms bez kolejnego znaku bufor jest resetowany.
  Typeahead zaznacza dopasowany wiersz w bieżącej kolumnie (lub 0) i działa
  także bez wcześniejszego zaznaczenia.

### Przewijanie

| Metoda | Opis |
|--------|------|
| `void setHorizontalScrollEnabled(bool enabled)` | Pokaż/ukryj poziomy pasek przewijania |
| `void setVerticalScrollEnabled(bool enabled)` | Pokaż/ukryj pionowy pasek przewijania |
| `bool isHorizontalScrollEnabled() const` | Czy poziomy pasek aktywny |
| `bool isVerticalScrollEnabled() const` | Czy pionowy pasek aktywny |
| `int getVerticalSliderMax() const` | Maksymalna wartość pionowego paska |
| `int getVerticalScrollOffset() const` | Aktualne przesunięcie pionowe w pikselach |
| `int getRowHeight() const` | Wysokość wiersza |

### Kolory

| Metoda | Opis |
|--------|------|
| `void setSelectionColor(SDL_Color color)` | Kolor tła zaznaczenia |
| `void setSelectedCellBorderColor(SDL_Color color)` | Kolor obramowania zaznaczonej komórki |
| `SDL_Color getSelectionColor() const` | Aktualny kolor zaznaczenia |
| `SDL_Color getSelectedCellBorderColor() const` | Aktualny kolor obramowania |

## Callbacki / zdarzenia

```cpp
using CellCallback = std::function<void(StringGrid*, CellCoord)>;
using EditCallback = std::function<void(StringGrid*, CellCoord, std::string)>;
using SelectionCallback = std::function<void(StringGrid*, SelectionRange)>;
using CellIdCallback = std::function<void(StringGrid*, CellCoord, const std::string& rowId)>;
using EditIdCallback = std::function<void(StringGrid*, CellCoord, const std::string& text, const std::string& rowId)>;
using SelectionIdCallback = std::function<void(StringGrid*, SelectionRange, const std::string& rowId)>;
using CellDrawHook = std::function<void(StringGrid*, SDL_Renderer*, CellCoord, const SDL_Rect&)>;
```

| Metoda | Typ callbacka | Kiedy wywoływany |
|--------|---------------|------------------|
| `void setOnCellClick(CellCallback cb)` | `std::function<void(StringGrid*, CellCoord)>` | Kliknięcie komórki (wiersz włączony) |
| `void setOnCellDoubleClick(CellCallback cb)` | `std::function<void(StringGrid*, CellCoord)>` | Podwójne kliknięcie komórki |
| `void setOnCellEdit(EditCallback cb)` | `std::function<void(StringGrid*, CellCoord, std::string)>` | Zakończenie edycji (nowy tekst w trzecim argumencie) |
| `void setOnSelectionChange(SelectionCallback cb)` | `std::function<void(StringGrid*, SelectionRange)>` | Zmiana zaznaczenia (klik/przeciągnięcie/programowa; dla pojedynczej komórki `start == end`) |
| `void setOnCellClickWithId(CellIdCallback cb)` | `std::function<void(StringGrid*, CellCoord, const std::string& rowId)>` | Jak `setOnCellClick`, z `RowMetadata::id` wiersza |
| `void setOnCellDoubleClickWithId(CellIdCallback cb)` | `std::function<void(StringGrid*, CellCoord, const std::string& rowId)>` | Jak `setOnCellDoubleClick`, z id wiersza |
| `void setOnCellEditWithId(EditIdCallback cb)` | `std::function<void(StringGrid*, CellCoord, const std::string& text, const std::string& rowId)>` | Jak `setOnCellEdit`, z id wiersza |
| `void setOnSelectionChangeWithId(SelectionIdCallback cb)` | `std::function<void(StringGrid*, SelectionRange, const std::string& rowId)>` | Jak `setOnSelectionChange`, z id wiersza początkowego zakresu (dla komórki — jej wiersza) |
| `void setOnCellActivate(CellCallback cb)` | `std::function<void(StringGrid*, CellCoord)>` | `Enter`/`KP_Enter` na zaznaczonej komórce |
| `void setOnCellActivateWithId(CellIdCallback cb)` | `std::function<void(StringGrid*, CellCoord, const std::string& rowId)>` | Jak `setOnCellActivate`, z id wiersza |

Warianty `*WithId` są niezależne od zwykłych — jeśli ustawisz oba, przy
zdarzeniu wywołają się oba callbacks. Identyfikator pochodzi z
`RowMetadata::id` (domyślnie pusty łańcuch). W callbackach nie trzymaj surowych
wskaźników do innych widgetów, które mogą zostać usunięte — użyj
`ElementRef<T>` (patrz przykład).

### Hook rysowania komórki

| Metoda | Opis |
|--------|------|
| `void setCellDrawHook(CellDrawHook hook)` | Ustawia hook per komórka; typ `std::function<void(StringGrid*, SDL_Renderer*, CellCoord, const SDL_Rect&)>` |
| `void clearCellDrawHook()` | Usuwa hook |
| `bool hasCellDrawHook() const` | Czy hook jest ustawiony |

Hook jest wołany dla każdej rysowanej komórki po jej tle, ikonie i tekście,
a przed nakładką zaznaczenia. `SDL_Rect` to prostokąt komórki w koordynatach
okna. Hook jest przycięty do prostokąta komórki (przecięcie z aktywnym
clipe'em obszaru komórek), więc dekoracja nie może wyciec do sąsiednich
komórek; po wywołaniu hooka przywracany jest poprzedni clip. Hook może
domalować dekorację lub zamalować komórkę (np. pasek postępu, znacznik stanu);
nie zmienia danych ani zaznaczenia. Wyłączone wiersze nadal są rysowane
(przyciemnione), więc hook otrzymuje również ich komórki.

## Przykład

```cpp
#include "sdl_gui.hpp"

int main(int, char**) {
    try {
        SDLApp app("StringGrid", 800, 600);
        GUIManager manager(app.getRenderer(), Viewport{800, 600});
        manager.setTheme(ThemePresets::createDarkTheme());

        StringGrid* grid = manager.create<StringGrid>(10, 10, 560, 300, 5, 4);
        grid->setColumnHeader(0, "Nazwa");
        grid->setColumnHeader(1, "Typ");
        grid->setColumnHeader(2, "Wartość");

        const char* data[5][3] = {
            {"Płyn", "ciecz", "100"},
            {"Woda", "ciecz", "50"},
            {"Żelazo", "ciało stałe", "20"},
            {"Hel", "gaz", "5"},
            {"Stal", "ciało stałe", "80"},
        };
        for (size_t r = 0; r < 5; ++r)
            for (size_t c = 0; c < 3; ++c)
                grid->setCellText(r, c, data[r][c]);

        grid->setCustomComparator(2, [](const std::string& a, const std::string& b) {
            return std::stoi(a) < std::stoi(b);   // sortowanie numeryczne po "Wartość"
        });

        auto status = manager.create<Label>(10, 330, "Kliknij komórkę lub nagłówek");
        auto statusRef = manager.makeRef(status);

        grid->setOnCellClick([statusRef](StringGrid*, CellCoord c) {
            if (statusRef) {
                statusRef->setText("Klik: [" + std::to_string(c.row) + ", "
                                   + std::to_string(c.col) + "]");
            }
        });
        grid->setOnCellEdit([](StringGrid* g, CellCoord c, std::string text) {
            g->setCellText(c.row, c.col, text);   // zapis nowej wartości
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

- Kliknięcie nagłówka kolumny sortuje automatycznie (cykl kierunków). Domyślnie sortowanie próbuje porównania numerycznego (`double`), a gdy się nie da — leksykograficznego; dla własnej kolejności ustaw komparator per kolumna (`setCustomComparator`). Sortowanie jest stabilne i przenosi razem z danymi metadata wierszy i komórek.
- `Ctrl+C` kopiuje zaznaczenie do schowka (kolumny rozdzielone tabulatorem, wiersze nową linią); strzałki przesuwają zaznaczenie; `Enter`/`Escape` sterują aktywacją/edycją; typeahead wyszukuje po prefiksie i resetuje się po 500 ms bezczynności.
- `getCellText` zwraca `std::string_view`, który traci ważność po każdej modyfikacji siatki — skopiuj, jeśli chcesz przechować tekst.
- Kółko myszy przewija pionowo (gdy aktywny pionowy pasek); paski są wewnętrznymi `Slider`ami sterowanymi przez widget — nie dodawaj własnych.
- Zakończenie edycji zamyka wbudowany `TextInput` i woła `setOnCellEdit` (oraz `*WithId`) — nowa wartość NIE jest wpisywana do siatki automatycznie, musisz zrobić to w callbacku (jak wyżej). `Enter` przy ustawionym callbacku aktywacji nie rozpoczyna edycji.
- `clear()` czyści wszystkie wiersze i ich metadata (liczba kolumn zostaje); do zmiany liczby kolumn użyj `setColumnCount`. Metadata (id, kolory, ikony, enabled) jest utrzymywana w wyrównaniu przy `setRows`/`setRow`/`insertRow`/`removeRow`, zmianach rozmiaru i sortowaniu.
- Wiersze wyłączone są przyciemnione i pomijane przy kliknięciach, zaznaczaniu programowym/myszą, nawigacji klawiaturą i typeaheadzie. Ikony i kolory z `RowMetadata`/`CellMetadata` są rysowane w miejsce domyślnych stylów (komórka ma pierwszeństwo przed wierszem).
- RMB lub klawisz Menu/Shift+F10 (hit-test pod kursorem) otwiera własne menu siatki z akcją Copy; `ListView` dziedziczy to menu.
- StringGrid jest bazą dla `ListView` — zob. dokumentacja ListView.
