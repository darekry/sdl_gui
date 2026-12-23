# TextArea

Wielolinijkowe pole tekstowe z zawijaniem wierszy (word wrap), pionowym
paskiem przewijania, zaznaczaniem i obsługą schowka. Do edycji dłuższych
tekstów, notatek i dzienników zdarzeń.

## Przeznaczenie

TextArea **dziedziczy po `TextEditable`**, więc tekst, kursor, selekcję,
schowek, blokadę (`setLocked`), menu kontekstowe (RMB) i fokus klawiatury ma
wspólne z `TextInput` — wszystkie pozycje to **indeksy w znakach UTF-8, nie
bajtach**. Własna jest tylko warstwa wielolinijkowa: podział na linie,
zawijanie wierszy (`setWordWrap`), pionowe przewijanie (kółkiem, klawiaturą
i własnym paskiem przewijania) oraz nawigacja góra/dół między wierszami. Font
można podać jawnie w konstruktorze albo pozostawić rozwiązanie z motywu
i composed style (`TextArea(manager, x, y, w, h)`). Enter wstawia nową linię,
strzałki góra/dół przechodzą między wierszami, kółko myszy i pasek przewijają
zawartość. Domyślnie włączone jest zawijanie wierszy (`setWordWrap(true)`).

## Tworzenie

```cpp
// Jawny font (ścieżka TTF + rozmiar w pikselach):
TextArea(GUIManager& manager, int x, int y, int w, int h,
         std::string_view font_path, int font_size);

// Font z motywu / composed style (rozwiązywany dynamicznie):
TextArea(GUIManager& manager, int x, int y, int w, int h);
```

```cpp
auto area = std::make_unique<TextArea>(manager, 20, 20, 600, 300, "assets/fonts/font.ttf", 16);
area->setText("Pierwsza linia\nDruga linia");
manager.addElement(std::move(area));

// lub wariant z fontem motywu:
auto themed = manager.create<TextArea>(20, 20, 600, 300);
```

Wariant bez ścieżki fontu używa `Style::fontName`/`Style::fontSize` z
composed style elementu (lokalny override → motyw → domyślny styl motywu),
z fallbackiem do domyślnej ścieżki fontu i rozmiaru `16`. Font jest
rozwiązywany na nowo przy zmianie motywu, lokalnego stylu lub stanu; zmiana
stylu może więc odświeżyć układ linii i tekstury. `getFontPath()` i
`getFontSize()` zwracają efektywną specyfikację (jawną dla konstruktora z
`font_path`, dynamicznie rozwiązaną dla wariantu motywowego).

## Najważniejsze metody

Metody własne (wielolinijkowe):

| Metoda | Opis |
|--------|------|
| `void setText(std::string_view text)` | Ustawia treść (nadpisuje wersję z `TextEditable`, odświeża podział na linie) |
| `void setText(std::string&& text)` | Ustawia treść (przeniesienie) |
| `void setText(const char* text)` | Ustawia treść (łańcuch C) |
| `void setWordWrap(bool enabled)` | Włącza/wyłącza zawijanie wierszy do szerokości pola |
| `bool getWordWrap() const` | Czy zawijanie jest włączone |
| `std::string getFontPath() const` / `int getFontSize() const` | Efektywna ścieżka fontu i rozmiar (jawny lub z composed style/motywu) |
| `void setScrollbarVisible(bool visible)` / `bool isScrollbarVisible() const` | Wymusza/wyłącza pionowy pasek; domyślnie widoczny automatycznie przy overflow |
| `int getScrollRange() const` / `int getScrollOffset() const` | Zakres przewijania w pikselach i bieżące przesunięcie (`0..range`) |
| `void setScrollOffset(int offset)` | Ustawia przesunięcie pionowe (clampowane do `0..getScrollRange()`) |
| `SDL_Rect getScrollbarTrackRect() const` / `SDL_Rect getScrollbarThumbRect() const` | Geometria toru/uchwytu paska w koordynatach lokalnych widgetu |
| `void setOnTextChanged(const std::function<void(TextArea*)>& callback)` | Rejestruje callback zmiany treści (argument to `TextArea*`; przesłania wersję z `TextEditable`) |
| `void setLocked(bool locked)` | Tryb tylko do odczytu: blokuje mutacje, zostawia zaznaczanie, przewijanie i kopiowanie; chowa kursor/hover |
| `bool isLocked() const` | Czy pole jest zablokowane |

Odziedziczone z `TextEditable` (wspólne z `TextInput` — tekst, kursor,
selekcja, schowek, menu RMB, fokus):

| Metoda | Opis |
|--------|------|
| `const std::string& getText() const` | Zwraca aktualną treść |
| `bool hasSelection() const` | Czy istnieje zaznaczenie |
| `std::string getSelection() const` | Zaznaczony fragment (indeksy w znakach UTF-8) |
| `void clearSelection()` | Czyści zaznaczenie |
| `void setSelection(size_t start, size_t end)` | Zaznacza zakres (indeksy w znakach UTF-8) |
| `bool copyToClipboard()` / `cutToClipboard()` / `pasteFromClipboard()` | Operacje schowka |
| `void selectAll()` | Zaznacza cały tekst |
| `void setContextMenuEnabled(bool enabled)` | Włącza/wyłącza domyślne menu RMB |

### Pasek przewijania

Pionowy pasek jest rysowany własnym kodem przy prawej krawędzi pola (tor
o szerokości 10 px, margines 2 px; uchwyt ma co najmniej 16 px i proporcjonalną
wysokość). Domyślnie jest włączony w trybie automatycznym: pojawia się, gdy
zawartość nie mieści się w widocznej wysokości, i znika przy braku overflow.
Gdy pasek jest włączony, rezerwuje 10 px szerokości na zawijaną treść
(gutter); `setScrollbarVisible(false)` wyłącza pasek i zwalnia to miejsce.

`setScrollbarVisible(true)` **wymusza** widoczność także bez overflow;
`setScrollbarVisible(false)` wyłącza pasek całkowicie. Publiczne API bool
mapuje się na tryby `Always`/`Hidden` (stan startowy `Auto`); API nie
udostępnia powrotu do trybu automatycznego po ręcznym ustawieniu.
`getScrollRange()` zwraca maksymalne przesunięcie w pikselach
(0, gdy treść się mieści), `getScrollOffset()` bieżące przesunięcie z zakresu
`0..range`; `setScrollOffset()` clampuje wartość. `getScrollbarTrackRect()` i
`getScrollbarThumbRect()` zwracają prostokąty w koordynatach lokalnych widgetu
(przydatne do testów/hit-testingu). Kliknięcie toru centruje uchwyt w tym
punkcie, przeciąganie uchwytu przewija proporcjonalnie; gest korzysta z
przechwycenia myszy (`captureMouse`). Zmiana rozmiaru pola przelicza
zawijanie i clampuje przesunięcie.

### Tryb tylko do odczytu (`setLocked`)

`setLocked(true)` blokuje **mutacje** (wpisywanie, wklejanie, wycinanie,
Backspace/Delete, Enter), ale pole pozostaje interaktywne do odczytu:

- kliknięcie nadal ustawia fokus klawiatury i pozycję kursora, a przeciąganie
  zaznacza tekst (bez zmiany treści),
- działają strzałki, Shift+strzałki, Home/End, Ctrl+Home/End,
  PageUp/PageDown (przewijanie i zaznaczanie) — również Shift+PageUp/PageDown,
- `Ctrl+C` kopiuje zaznaczenie, `Ctrl+A` zaznacza całość,
- kółko myszy przewija zawartość, gdy wskaźnik jest nad polem,
- menu kontekstowe (RMB / Menu / Shift+F10) oferuje tylko `Copy`
  (aktywne przy zaznaczeniu) i `Select All` (aktywne przy niepustym tekście) —
  bez `Cut`/`Paste`,
- kursor nie jest rysowany (zaznaczenie tak), a stan hover nie jest
  pokazywany (`isHovered()` pozostaje `false`); wewnętrznie pole śledzi
  położenie wskaźnika na potrzeby kółka myszy.

Programowe `setText()` nadal ustawia treść. `setLocked(false)` przywraca
edycję; jeśli pole miało fokus w chwili blokowania, zachowuje go (blokada nie
odbiera fokusu, inaczej niż w bazowym `TextEditable`).

## Callbacki / zdarzenia

- `setOnTextChanged(const std::function<void(TextArea*)>& callback)` —
  wywoływany po każdej zmianie treści: wpisanie znaku, Enter, wklejenie,
  usunięcie, `setText`. Odbiorca otrzymuje wskaźnik do zmienionego obszaru.
- Obsługa klawiatury (przy fokusie): Ctrl+C / Ctrl+V / Ctrl+X (schowek),
  Ctrl+A (zaznacz wszystko), Backspace/Delete (usuwają zaznaczenie
  w całości), strzałki góra/dół (zmiana wiersza), lewo/prawo, Home/End
  (początek/koniec wiersza), Ctrl+Home/Ctrl+End (początek/koniec dokumentu),
  PageUp/PageDown (strona wierszy + przewinięcie), Shift + powyższe
  (rozszerzanie zaznaczenia).
- Mysz: kliknięcie ustawia kursor i włącza SDL text input, przeciąganie
  zaznacza (z przechwyceniem myszy, także poza polem), kółko myszy przewija
  pionowo. Kliknięcie w tor/uchwyt paska przewijania obsługuje drag.

## Przykład

Notatnik z blokadą edycji i przełącznikiem zawijania wierszy; licznik znaków
aktualizowany z `onTextChanged`.

```cpp
#include "sdl_gui.hpp"

int main(int, char**) {
    try {
        SDLApp app("Notatnik", 700, 500);
        GUIManager manager(app.getRenderer(), Viewport{700, 500});
        manager.setTheme(ThemePresets::createDarkTheme());

        auto area = std::make_unique<TextArea>(manager, 20, 20, 660, 400,
                                               "assets/fonts/font.ttf", 16);
        area->setText("Witaj w notatniku!\nZawijanie wierszy jest domyślnie włączone.");

        auto counter = std::make_unique<Label>(manager, 20, 430, "Znaki: 0");
        auto counterRef = manager.makeRef(counter.get());
        auto areaRef = manager.makeRef(area.get());

        area->setOnTextChanged([counterRef](TextArea* ta) {
            if (ta && counterRef) {
                counterRef->setText("Znaki: " + std::to_string(ta->getText().length()));
            }
        });

        auto wrapLabel = std::make_unique<Label>(manager, 50, 467, "Zawijanie wierszy");
        auto wrap = std::make_unique<Checkbox>(manager, 20, 465, 24, 24);
        wrap->setChecked(true);
        wrap->setOnChange([areaRef](Checkbox*, bool checked) {
            if (areaRef) areaRef->setWordWrap(checked);
        });

        auto lockLabel = std::make_unique<Label>(manager, 290, 467, "Tylko do odczytu");
        auto lock = std::make_unique<Checkbox>(manager, 260, 465, 24, 24);
        lock->setOnChange([areaRef](Checkbox*, bool checked) {
            if (areaRef) areaRef->setLocked(checked);
        });

        manager.addElement(std::move(wrapLabel));
        manager.addElement(std::move(lockLabel));
        manager.addElement(std::move(counter));
        manager.addElement(std::move(wrap));
        manager.addElement(std::move(lock));
        manager.addElement(std::move(area));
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

- **Font**: konstruktor z `font_path` wymaga istniejącego pliku TTF (np.
  `"assets/fonts/font.ttf"`), a `font_size` to rozmiar w pikselach; jeśli font
  się nie załaduje, obszar się nie rysuje. Konstruktor
  `TextArea(manager, x, y, w, h)` rozwiązuje font dynamicznie z composed style
  i motywu (domyślnie font z motywu i rozmiar `16`; lokalny `fontSize`/
  `fontName` ma pierwszeństwo); `getFontPath()`/`getFontSize()` pokazują
  efektywne wartości.
- **Edycja wymaga fokusu klawiatury** (jak w `TextInput`): kliknięcie ustawia
  fokus, Tab przechodzi między polami, utrata fokusu (klik poza obszarem)
  chowa kursor i wyłącza SDL text input. Sam hover nie wystarcza do pisania.
- **Enter wstawia nową linię** (w przeciwieństwie do `TextInput`) — callbacku
  "Enter wciśnięty" nie ma; nowa linia jest tylko zmianą treści.
- **Selekcja/schowek/blokada/menu RMB są dziedziczone z `TextEditable`** —
  te same metody i semantyka (indeksy w znakach UTF-8) co w `TextInput`.
  `setSelection` liczy indeksy w znakach UTF-8, nie bajtach. Menu otwiera też
  klawisz Menu/Shift+F10, wybierany hit-testem pod kursorem.
- **Zawijanie obejmuje wszystkie paragrafy** (każdy fragment między `\n`
  zawijany osobno); wspólny helper `text_layout` (używany też przez `Label`)
  zachowuje wielokrotne spacje/taby wewnątrz wiersza i twardo łamie zbyt
  długie słowa po znakach. `\r\n` traktowane jak pojedynczy break.
- **Kółko myszy i pasek przewijania** przewijają pionowo: kółko gdy wskaźnik
  jest nad obszarem (także w trybie zablokowanym), pasek przez przeciąganie
  uchwytu lub kliknięcie toru. `setScrollbarVisible(true)` wymusza widoczność
  paska nawet bez overflow; `false` wyłącza go i zwalnia 10 px szerokości
  treści. `setScrollOffset()`/`getScrollRange()` działają w pikselach i są
  clampowane; zmiana rozmiaru pola przelicza zawijanie i przycina offset.
- `setLocked(true)` nie wyłącza całej interakcji: blokuje tylko mutacje treści
  (wpisywanie, Backspace/Delete, Enter, Ctrl+V/X). Nadal można ustawić fokus,
  zaznaczać myszą/klawiaturą (Shift+strzałki, Home/End, PageUp/PageDown),
  przewijać kółkiem/paskiem/klawiaturą, kopiować Ctrl+C i zaznaczać wszystko
  Ctrl+A; menu kontekstowe zawiera tylko `Copy` i `Select All`. Kursor jest
  ukryty, hover nieaktywny; programowe `setText()` nadal działa.
- Pasek przewijania jest wbudowany w widget (nie dodawaj własnego). Pole nie
  współdzieli cache'u renderowania z innymi polami (`canShareRenderCache()`
  zwraca `false`), więc zmiany treści są widoczne natychmiast.
