# ListView

Lista tekstowa w jednej kolumnie, zbudowana na bazie `StringGrid` — ukrywa nagłówki i pasek poziomy, zostawiając przejrzystą, przewijaną listę wierszy. Użyj go do prostych list wyboru, logów, list plików itp.

## Przeznaczenie

ListView upraszcza `StringGrid` do jednej kolumny: wiersze dodaje się przez `addItem`/`insertItem` lub hurtowo przez `setItems`, a każdy element może nieść `RowMetadata` (id, enabled, kolory, ikona). Cała obsługa (przewijanie kółkiem, pasek pionowy, zaznaczanie, edycja, disabled rows, typeahead) działa jak w StringGrid. Kliknięcie wiersza wywołuje `setOnRowClick`, podwójne kliknięcie — `setOnRowDoubleClick` oraz `setOnRowActivate` (aktywacja), a `Enter`/`KP_Enter` na zaznaczonym włączonym wierszu — callbacki aktywacji. Nadaje się do list, z których wybiera się jeden element lub które służą jako wejście do dalszej akcji (np. otwarcie pliku po podwójnym kliknięciu), oraz do list z identyfikatorami wierszy (`*WithId`).

## Tworzenie

```cpp
ListView(GUIManager& manager, int x, int y, int width, int height);
```

```cpp
auto list = std::make_unique<ListView>(manager, 10, 10, 300, 200);
manager.addElement(std::move(list));

// albo przez skrót:
ListView* list = manager.create<ListView>(10, 10, 300, 200);
```

Typy pomocnicze (w `sdl_gui.hpp`; `RowMetadata`/`CellMetadata` opisane w
[StringGrid](StringGrid.md)):

```cpp
struct Item {
    std::string text;
    RowMetadata metadata;
};

using RowCallback = std::function<void(ListView*, size_t)>;
using RowIdCallback = std::function<void(ListView*, size_t, const std::string&)>;
```

## Najważniejsze metody

### Zarządzanie wierszami

| Metoda | Opis |
|--------|------|
| `void addItem(const std::string& text)` | Dopisuje wiersz na końcu listy |
| `void addItem(const Item& item)` | Dopisuje element z tekstem i metadata |
| `void addItem(const std::string& text, const RowMetadata& metadata)` | Dopisuje wiersz z podanym tekstem i metadata |
| `void insertItem(size_t index, const std::string& text)` | Wstawia wiersz na pozycji `index` (indeks poza zakresem = dopisanie na końcu) |
| `void insertItem(size_t index, const Item& item)` | Wstawia element z metadata na pozycji `index` |
| `void removeItem(size_t index)` | Usuwa wiersz o indeksie `index` (ignoruje błędny indeks); koryguje zaznaczenie |
| `void clearItems()` | Usuwa wszystkie wiersze i metadata (liczba kolumn/układ listy zostaje) |
| `size_t getItemCount() const` | Liczba wierszy |
| `std::string_view getItem(size_t index) const` | Tekst wiersza (widok ważny do następnej modyfikacji) |
| `void setItem(size_t index, const std::string& text)` | Nadpisuje tekst wiersza (zachowuje metadata) |
| `void updateItem(size_t index, const Item& item)` | Nadpisuje tekst i metadata istniejącego wiersza |
| `void setItemMetadata(size_t index, const RowMetadata& metadata)` | Ustawia metadata wiersza (puste `id` zachowuje dotychczasowe) |
| `void setItems(std::vector<Item> items)` | Ustawia całą listę (teksty + metadata; czyści zaznaczenie) |

### Zaznaczanie

| Metoda | Opis |
|--------|------|
| `void setSelectedRow(size_t row)` | Zaznacza wiersz programowo (jeśli istnieje i jest włączony) |
| `std::optional<size_t> getSelectedRow() const` | Indeks zaznaczonego wiersza (puste, gdy brak) |
| `void clearSelection()` | Czyści zaznaczenie |

ListView dziedziczy z `StringGrid` metody metadata (`setRowId`/`getRowId`,
`setRowEnabled`/`isRowEnabled`, `setRowSelected`/`isRowSelected`,
`setRowBackgroundColor`, `setRowTextColor`, `setRowIcon`, `getRowMetadata`,
`setCellMetadata`, `sortByColumn`, itd.) działające na kolumnie 0.

## Callbacki / zdarzenia

| Metoda | Typ callbacka | Kiedy wywoływany |
|--------|---------------|------------------|
| `void setOnRowClick(RowCallback cb)` | `std::function<void(ListView*, size_t)>` | Kliknięcie włączonego wiersza (indeks w drugim argumencie) |
| `void setOnRowDoubleClick(RowCallback cb)` | `std::function<void(ListView*, size_t)>` | Podwójne kliknięcie wiersza |
| `void setOnRowActivate(RowCallback cb)` | `std::function<void(ListView*, size_t)>` | Aktywacja wiersza: podwójne kliknięcie (po `setOnRowDoubleClick`) oraz `Enter`/`KP_Enter` na zaznaczonym włączonym wierszu |
| `void setOnRowClickWithId(RowIdCallback cb)` | `std::function<void(ListView*, size_t, const std::string& rowId)>` | Jak `setOnRowClick`, z `RowMetadata::id` |
| `void setOnRowDoubleClickWithId(RowIdCallback cb)` | `std::function<void(ListView*, size_t, const std::string& rowId)>` | Jak `setOnRowDoubleClick`, z id wiersza |
| `void setOnRowActivateWithId(RowIdCallback cb)` | `std::function<void(ListView*, size_t, const std::string& rowId)>` | Jak `setOnRowActivate`, z id wiersza |
| `void setOnRowSelectionChange(RowCallback cb)` | `std::function<void(ListView*, size_t)>` | Zmiana zaznaczenia wiersza (start zakresu; nie woła się przy `clearSelection`) |
| `void setOnRowSelectionChangeWithId(RowIdCallback cb)` | `std::function<void(ListView*, size_t, const std::string& rowId)>` | Jak `setOnRowSelectionChange`, z id wiersza |

Warianty `*WithId` są niezależne od zwykłych — przy ustawionych obu wołają się
oba. Identyfikator pochodzi z `RowMetadata::id` (domyślnie pusty). Wiersze
wyłączone (`enabled == false`) są przyciemnione i pomijane przez kliknięcia,
`setSelectedRow`, nawigację klawiaturą i typeahead.

### Nawigacja klawiaturą

ListView dziedziczy obsługę `StringGrid` dla pojedynczej kolumny: strzałki
góra/dół (z pomijaniem wierszy wyłączonych), `Home`/`End`, `PageUp`/`PageDown`,
typeahead (500 ms reset, nieczuły na wielkość liter) oraz `Enter`/`KP_Enter`
aktywujący zaznaczony włączony wiersz, gdy ustawiono callbacki aktywacji.
`Strzałki lewo/prawo` nie są przechwytywane (obsługa fokusa). Dwukrotne
kliknięcie w edytowalnej liście uruchamia edytor komórki (zachowanie
`StringGrid`).

### Metadata i identyfikatory wierszy

```cpp
RowMetadata meta;
meta.id = "file-42";
meta.icon = "assets/icons/file.png";

list->setItems({
    ListView::Item{"README.md", RowMetadata{.id = "file-1"}},
    ListView::Item{"main.cpp", meta}
});
list->setRowEnabled(1, false);   // wiersz przyciemniony i pomijany
```

Kolory/ikony z metadata są rysowane jak w `StringGrid` (ikona po lewej strony
tekstu, kolory nadpisują styl); sortowanie i operacje na wierszach utrzymują
metadata wyrównane z elementami.

## Przykład

```cpp
#include "sdl_gui.hpp"

int main(int, char**) {
    try {
        SDLApp app("ListView", 800, 600);
        GUIManager manager(app.getRenderer(), Viewport{800, 600});
        manager.setTheme(ThemePresets::createDarkTheme());

        ListView* list = manager.create<ListView>(10, 10, 300, 250);
        list->addItem("main.cpp");
        list->addItem("gui.hpp");
        list->addItem("theme.cpp");
        list->addItem("CMakeLists.txt");

        auto info = manager.create<Label>(10, 280, "Wybierz plik");
        auto infoRef = manager.makeRef(info);

        list->setOnRowClick([infoRef, list](ListView*, size_t row) {
            if (infoRef) {
                infoRef->setText("Zaznaczono: " + std::string(list->getItem(row)));
            }
        });
        list->setOnRowActivate([infoRef, list](ListView*, size_t row) {
            if (infoRef) {
                infoRef->setText("Otwieram: " + std::string(list->getItem(row)));
            }
        });

        manager.create<Button>(330, 10, 120, 30, "Dodaj plik")->setOnClickCallback([list](GUIElement*) {
            list->addItem("nowy_plik.txt");
        });
        manager.create<Button>(330, 50, 120, 30, "Usuń zaznaczony")->setOnClickCallback([list](GUIElement*) {
            if (auto sel = list->getSelectedRow()) {
                list->removeItem(*sel);
            }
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

- ListView dziedziczy wszystkie metody `StringGrid` (m.in. `setCellText`, `setEditable`, `setOnCellEdit`, `setVerticalScrollEnabled`, `setRowId`, `setRowEnabled`, `setRowBackgroundColor`, `sortByColumn`) — działa na kolumnie 0.
- Nagłówki i poziomy pasek przewijania są domyślnie ukryte; pionowy pasek i przewijanie kółkiem działają od razu.
- `setSelectedRow` ustawia stan z kodu (nie wywołuje `setOnRowClick`/`setOnRowActivate`, ale zmiana zaznaczenia woła `setOnRowSelectionChange`/`*WithId`; `clearSelection` nie woła callbacku zmiany zaznaczenia).
- W callbackach nie trzymaj surowych wskaźników do widgetów, które mogą zostać usunięte — używaj `ElementRef<T>`.
- `getItem` zwraca `std::string_view` — skopiuj tekst, jeśli chcesz go przechować po modyfikacji listy.
- `clearItems()` czyści teksty, metadata i zaznaczenie; `removeItem`/`insertItem`/sortowanie utrzymują metadata i korygują zaznaczenie.
- Wiersze wyłączone są przyciemnione i pomijane przez mysz, klawiaturę i typeahead; `Enter`/`KP_Enter` aktywuje zaznaczony włączony wiersz (jeśli ustawiono callback aktywacji), w przeciwnym razie zachowuje się jak `StringGrid`.
