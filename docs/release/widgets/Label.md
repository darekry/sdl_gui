# Label

Nieinteraktywny tekst statyczny. Użyj go do tytułów, opisów, wartości i komunikatów w interfejsie.

## Przeznaczenie

Label renderuje tekst z cache'owaną teksturą (dirty-flag) — rozmiar elementu wylicza się automatycznie z tekstu (`recalculateSize()`), więc konstruktor nie przyjmuje szerokości/wysokości. Tekst można zmieniać w trakcie działania przez `setText()`; najczęściej robi się to z callbacka innego widgetu przez `ElementRef`.

## Tworzenie

```cpp
Label(GUIManager& manager, int x, int y, std::string_view text, int font_size = -1);
```

`font_size = -1` oznacza domyślny rozmiar czcionki motywu.

```cpp
auto label = std::make_unique<Label>(manager, 10, 10, "Witaj, świecie!", 18);
guiManager.addElement(std::move(label));

// lub krócej:
Label* label = manager.create<Label>(10, 10, "Witaj, świecie!", 18);
```

## Najważniejsze metody

| Metoda | Opis |
|--------|------|
| `void setText(std::string_view text)` | Ustawia nową treść i przelicza rozmiar elementu (z uwzględnieniem zawijania) |
| `const std::string& getText() const` | Zwraca aktualną treść |
| `void setAlignment(TextHAlign h, TextVAlign v)` | Wyrównanie tekstu wewnątrz elementu (`TextHAlign::{Left,Center,Right}`, `TextVAlign::{Top,Middle,Bottom}`); tylko `markDirty()` — bez auto-size |
| `void setHAlign(TextHAlign h)` / `void setVAlign(TextVAlign v)` | Wyrównanie tylko poziome / tylko pionowe |
| `TextHAlign getHAlign() const` / `TextVAlign getVAlign() const` | Bieżąca składowa wyrównania |
| `void setFontSize(int font_size)` | Zmienia rozmiar fontu w trakcie działania (`-1` = dziedziczony z motywu) i przelicza auto-rozmiar |
| `int getFontSize() const` | Bieżący rozmiar fontu (`-1` = motyw) |
| `void setWrapWidth(int wrap_width)` / `int getWrapWidth() const` | Włącza zawijanie do `wrap_width` px (`<= 0` wyłącza) i przelicza rozmiar |
| `void setAutoHeight(bool enabled)` / `bool isAutoHeight() const` | Automatyczna wysokość dla zawijanego labela (domyślnie `true`); bez wpływu na niezawijane |
| `LayoutSize getPreferredSize(int maxWidth = -1) const` | Pomiar rozmiaru bez mutacji labela; `maxWidth > 0` dodaje ograniczenie zawijania |
| `void setTextColor(ElementState state, SDL_Color color)` | Kolor tekstu per stan (dziedziczone z GUIElement) |
| `void setPosition(int x, int y)` / `void setSize(int w, int h)` | Pozycja/rozmiar (dziedziczone; rozmiar zwykle nadpisze `setText`) |
| `void setTooltip(const std::string& text)` | Tooltip (dziedziczone) |
| `void setID(std::string_view id)` | Identyfikator (dziedziczone) |
| `void setAnchor(const Anchor& anchor)` | Responsywne pozycjonowanie (dziedziczone) |

Typ `getComponentTypeId()`: `ComponentType::Label`.

### Zawijanie wierszy i wysokość automatyczna

`setWrapWidth(w)` włącza zawijanie do szerokości `w` pikseli; wartość `<= 0`
wyłącza zawijanie. Jawne `\n` dzielą tekst na akapity i są zachowywane (także
puste linie), a `\r\n` liczy się jak pojedyncze złamanie. Zbyt długie słowa są
twardo łamane na granicach znaków UTF-8 (bez rozcinania sekwencji bajtów).

Przy aktywnym zawijaniu rozmiar automatyczny to:

- szerokość — najszersza linia wizualna (nie większa niż `wrap_width`),
- wysokość — liczba linii wizualnych × `TTF_GetFontHeight(font)`.

`setAutoHeight(true)` jest domyślne. Wyłączenie (`setAutoHeight(false)`) wpływa
wyłącznie na label z włączonym zawijaniem: wysokość zostaje wtedy taka, jak
została ustawiona (`setSize`), a szerokość nadal podąża za zawijanym blokiem.
Włączenie z powrotem przelicza wysokość. Labely bez zawijania są niezależne od
`auto-height`.

`getPreferredSize(maxWidth = -1)` jest czystym pomiarem — nie zmienia rozmiaru
labela, zawinięcia ani klucza cache. Używa tego samego rozwiązania fontu
i reguł układu co rysowanie. `maxWidth > 0` dodaje ograniczenie zawijania:
wygrywa węższe z `maxWidth` i własnego `getWrapWidth()`; gdy label nie ma
własnego zawijania, samo `maxWidth` je włącza dla pomiaru. Wysokość to pełna
wysokość treści, niezależnie od ręcznej/automatycznej wysokości labela. Pusty
tekst zwraca `{0, 0}`.

Poziome wyrównanie działa per linia wizualna (krótsze linie zawijanego bloku
wyrównują się w obrębie szerokości bloku), a pionowe dla całego bloku.
Przy automatycznym rozmiarze blok zajmuje dokładnie treść, więc pełny efekt
wyrównania w obu osiach widać po ręcznym ustawieniu większego rozmiaru
(`setSize`).
Wszystkie zmiany (treść, font, zawijanie, auto-height, wyrównanie) trafiają do
suffixu klucza cache renderowania i automatycznie wołają `markDirty()`.

## Callbacki / zdarzenia

Label nie ma własnych callbacków i nie przyjmuje zdarzeń (nie jest klikalny). Zmieniaj jego treść z zewnątrz — z callbacka innego widgetu:

```cpp
Label* label = manager.create<Label>(10, 10, "0");
auto ref = manager.makeRef(label);

// np. w callbacku przycisku:
btn->setOnClickCallback([ref](GUIElement*) {
    if (ref) ref->setText("Wartość zmieniona");
});
```

`ElementRef` musi być utworzony **przed** `std::move` i sprawdza żywotność elementu przy każdym dostępie — bezpieczny po ewentualnym usunięciu widgetu.

## Przykład

```cpp
#include "sdl_gui.hpp"

int main(int, char**) {
    try {
        SDLApp app("Etykieta", 400, 200);
        GUIManager manager(app.getRenderer(), Viewport{400, 200});
        manager.setTheme(ThemePresets::createDarkTheme());

        auto title = manager.create<Label>(20, 20, "Licznik", 24);
        title->setTextColor(ElementState::Normal, {98, 114, 164, 255});

        auto counter = manager.create<Label>(20, 60, "0");
        auto ref = manager.makeRef(counter);

        auto btn = manager.create<Button>(20, 100, 140, 40, "Dodaj");
        btn->setOnClickCallback([ref](GUIElement*) {
            static int n = 0;
            if (ref) ref->setText(std::to_string(++n));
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

- Rozmiar labela wynika z tekstu — `setSize()` ma sens tylko wtedy, gdy tekst się nie zmienia lub gdy element ma anchor.
- Tekst jest cache'owany jako tekstura i odświeżany tylko przy zmianie (treść/kolor/rozmiar fontu) — zmiana stylu przez bezpośrednią modyfikację `Style` wymaga `markDirty()`.
- Rozmiar fontu zmienisz w trakcie działania przez `setFontSize(n)` (z ponownym przeliczeniem rozmiaru); `-1` przywraca rozmiar z motywu. `setAlignment`/`setHAlign`/`setVAlign` działają tylko dla ręcznie ustawionego rozmiaru (`setSize`) — label o rozmiarze automatycznym zajmuje dokładnie blok tekstu, więc nie ma w nim zapasu na wyrównanie pionowe (poziomo krótsze linie zawijanego bloku wyrównują się w obrębie najszerszej linii).
- **Wiele linii**: znak `\n` w tekście łamie linię. Szerokość elementu to szerokość najszerszej linii, wysokość to liczba linii × wysokość fontu (`TTF_GetFontHeight`). Puste linie (`"\n\n"`) i wiodący/kończący `\n` liczą się jako linie; sekwencja `\r\n` jest traktowana jak pojedyncze złamanie. Każda linia rysowana jest w naturalnym rozmiarze i wyrównywana zgodnie z `setAlignment` wewnątrz elementu (przy automatycznym rozmiarze linie krótsze od elementu wyrównują się do lewej krawędzi bloku); tekst jednolinijkowy zachowuje dotychczasowe zachowanie (rozciągnięcie do rozmiaru elementu po ręcznym `setSize()`).
- **Zawijanie**: `setWrapWidth(w)` włącza zawijanie do `w` px (`<= 0` wyłącza); `setWrapWidth` i `setAutoHeight` przeliczają rozmiar od razu. Dla zawijanego labela szerokość to najszersza linia wizualna (przycięta do `wrap_width`), a domyślna wysokość to liczba linii wizualnych × wysokość fontu. `setAutoHeight(false)` zostawia wysokość pod kontrolą `setSize` (szerokość nadal się przelicza); `getPreferredSize(maxWidth)` mierzy bez mutacji, z `maxWidth` jako dodatkowym ograniczeniem zawijania. Szerokość i wysokość zawijanego bloku są uwzględniane w kluczu cache renderowania, więc zmiana zawijania/auto-height unieważnia cache.
