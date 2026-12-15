# retiring

A small app for projecting your finances toward retirement. It plots your mortgage, investments, house value and net worth over the years in one interactive graph. It runs as a desktop app or in the browser.

**Try it online:** https://oacik.github.io/retiring/

The web version runs entirely in your browser; your inputs are stored only in your browser's local storage and are never sent anywhere.

Built in C/C++ with [Dear ImGui](https://github.com/ocornut/imgui) and [ImPlot](https://github.com/epezent/implot).

## Features

- **Mortgage**: amortization over the full loan term. Remaining debt is derived from the remaining duration.
- **Investment**: monthly-compounded growth with an optional monthly contribution.
- **House**: projected value and net equity (house value minus remaining mortgage debt).
- **Net worth**: investment plus house net equity.
- **Dutch Box 3 tax** (optional): estimated yearly wealth tax for a married couple, deducted from the investment each year.
- **Dividends** (optional): the monthly dividend for each year is shown in the hover tooltips.
- Years are numbered relative to today; a vertical line marks today.
- Inputs are saved and restored on startup (`inputs.txt` on desktop, browser local storage on the web).

## Building

Requirements: CMake 3.16+, a C/C++17 compiler and OpenGL. On Linux, GLFW also needs the X11/Wayland development packages.

GLFW, ImGui and ImPlot are downloaded automatically with CMake `FetchContent`.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/retiring
```

### Web build

Requires the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html).

```bash
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release
cmake --build build-web -j
python3 -m http.server -d build-web 8000   # then open http://localhost:8000
```

Every push to `main` builds the web version and deploys it to GitHub Pages (`.github/workflows/pages.yml`).

## Usage

- Click **Inputs** to expand or collapse the input panel.
- Click a legend entry to show or hide that line.
- Hover over a point to see its values.
- **Refit** re-fits the graph; **Reset to defaults** restores the default inputs.
- **Ctrl+Q** or **Ctrl+W** closes the app (desktop only).

## Project layout

| File | Purpose |
|---|---|
| `src/main.cpp` | GUI, input handling and plotting |
| `src/mortgage.h` | Mortgage payment and amortization schedule (header-only C) |
| `src/investment.h` | Monthly-compounded investment growth (header-only C) |
| `src/box3.h` | Dutch Box 3 tax estimate (header-only C) |
| `web/shell.html` | HTML page that hosts the web build |

## Disclaimer

This is a rough projection tool, not financial or tax advice. The Box 3 figures in `src/box3.h` are 2026 estimates held constant for all future years; update them as official rates change.
