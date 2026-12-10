// bench_mem — memory footprint of N mixed widgets.
//
// Headless and deterministic: forces the SDL "dummy" video driver, creates a
// scene of N widgets (same mix as bench_gui), renders one frame and reports
// process RSS from /proc/self/status at three points:
//
//   base      — SDLApp + GUIManager + theme, no widgets
//   built     — after the N widgets are constructed (before the first render)
//   rendered  — after one frame (render caches populated)
//
// RSS includes the SDL runtime itself, so the interesting column is the
// delta over base (widget overhead). Run it with a release build:
//
//   ./nob -r bench
//   ./output/bench_mem 100 1000 10000 50000
//
// Default counts: 100 1000 5000 10000 20000 50000.

#include "sdl_app.hpp"
#include "gui_manager.hpp"
#include "theme.hpp"
#include "constants.hpp"
#include "button.hpp"
#include "label.hpp"
#include "slider.hpp"
#include "checkbox.hpp"
#include "text_input.hpp"
#include "panel.hpp"
#include "std.hpp"

#include <cstdio>
#include <cstdlib>
#ifdef __linux__
#include <malloc.h>
#endif

namespace {

long readStatusKb(const char* key) {
    FILE* f = std::fopen("/proc/self/status", "r");
    if (!f) return -1;
    char line[256];
    long val = -1;
    const size_t klen = std::strlen(key);
    while (std::fgets(line, sizeof(line), f)) {
        if (std::strncmp(line, key, klen) == 0) {
            val = std::atol(line + klen + 1);
            break;
        }
    }
    std::fclose(f);
    return val;
}

void buildScene(GUIManager& mgr, int count, int W, int H) {
    const int cols = std::max(4, static_cast<int>(std::ceil(std::sqrt(count * 1.6))));
    const int cellW = W / cols;
    const int cellH = 64;

    for (int i = 0; i < count; ++i) {
        const int cx = (i % cols) * cellW;
        const int cy = (i / cols) * cellH;
        const int kind = i % 8;
        if (kind <= 1) {
            mgr.addElement(std::make_unique<Button>(mgr, cx + 4, cy + 8, cellW - 8, 40,
                                                    "Btn" + std::to_string(i)));
        } else if (kind == 2 || kind == 3) {
            mgr.addElement(std::make_unique<Label>(mgr, cx + 4, cy + 16,
                                                   "Lbl" + std::to_string(i), 16));
        } else if (kind == 4) {
            mgr.addElement(std::make_unique<Slider>(mgr, cx + 4, cy + 8, cellW - 8, 40,
                                                    0, 100, 50, Orientation::Horizontal));
        } else if (kind == 5) {
            mgr.addElement(std::make_unique<Checkbox>(mgr, cx + 4, cy + 12, 32, 32));
        } else if (kind == 6) {
            auto w = std::make_unique<TextInput>(mgr, cx + 4, cy + 8, cellW - 8, 40);
            w->setText("in" + std::to_string(i));
            mgr.addElement(std::move(w));
        } else {
            auto w = std::make_unique<Panel>(mgr, cx + 4, cy + 8, cellW - 8, 48);
            w->addChild(std::make_unique<Label>(mgr, 6, 12, "P" + std::to_string(i), 14));
            mgr.addElement(std::move(w));
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    setenv("SDL_GUI_HIDDEN", "1", 1);

    std::vector<int> counts;
    for (int i = 1; i < argc; ++i) {
        int n = std::atoi(argv[i]);
        if (n > 0) counts.push_back(n);
    }
    if (counts.empty()) counts = {100, 1000, 5000, 10000, 20000, 50000};

    constexpr int W = 1280, H = 800;

    std::printf("%8s | %8s | %8s | %8s | %10s | %9s\n",
                "widgets", "base MB", "built MB", "render MB", "widgets MB", "KB/widget");
    std::printf("---------+----------+----------+----------+------------+----------\n");

    try {
        for (int count : counts) {
#ifdef __linux__
            // The previous iteration freed its scene; return those pages so the
            // next `base` reflects a clean process, not the allocator's arena.
            malloc_trim(0);
#endif
            SDLApp app("bench_mem", W, H);
            SDL_Renderer* renderer = app.getRenderer();
            GUIManager mgr(renderer, Viewport{W, H});
            mgr.setTheme(Theme::createDefaultTheme());
            mgr.update();
            mgr.cleanup();
            const long base = readStatusKb("VmRSS:");

            buildScene(mgr, count, W, H);
            mgr.update();
            mgr.cleanup();
            const long built = readStatusKb("VmRSS:");

            SDL_SetRenderDrawColor(renderer, 35, 38, 48, 255);
            SDL_RenderClear(renderer);
            mgr.render();
            SDL_RenderPresent(renderer);
            const long rendered = readStatusKb("VmRSS:");

            const double widgetMb = (built - base) / 1024.0;
            std::printf("%8d | %8.1f | %8.1f | %8.1f | %10.1f | %9.2f\n",
                        count, base / 1024.0, built / 1024.0, rendered / 1024.0,
                        widgetMb, count ? widgetMb * 1024.0 / count : 0.0);
            std::fflush(stdout);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "bench_mem failed: %s\n", e.what());
        return 1;
    }
    return 0;
}
