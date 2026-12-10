# AGENTS.md

Compact orientation for agents working on `sdl_item` (SDL2 C++ graphics/media helper library).

## What this is

- Small shared library (`sdl_item`, CMake) used by World-of-Gnome; this directory is the `code/sdl_item` git submodule (`https://github.com/Bob-Z/sdl_item.git`).
- No tests, CI, lint, or formatting config in this repo. Verify changes by building.

## Build

- Normal build is via the parent World-of-Gnome repo (this dir is added with `add_subdirectory(sdl_item)`):
  - from `/home/fred/source_code/World-of-Gnome`: `cmake -S code -B build` (once) then `ninja -C build sdl_item` (or `ninja -C build` / build `wog_client`).
- CMake: `cmake_minimum_required(VERSION 3.10)`, project `sdl_item` `0.0.0`, builds `SHARED` lib from `*.cpp` + `media/*.cpp`.
- Deps resolved by pkg-config in `CMakeLists.txt`: `sdl2`, `SDL2_ttf>=2.0.12`, `libavformat>=53.21.1`, `libavcodec>=53.35.0`, `libavutil`, `libswscale>=2.1.0`, `libpng`, `libzip`. `giflib` is linked as `-lgif` (not pkg-config).

## Code map / behavior

- Public umbrella header: `include/SdlItemCore.h` (includes `sdl.h`, `SdlItem.h`, `SiAnim.h`, `SiKeyCallback.h`, `SiMouseEvent.h`).
- Main API: `include/sdl.h` (C-style free functions + globals-driven state) plus C++ types `SdlItem` (`include/SdlItem.h`), `SiAnim`, `SiTexture`.
- `ItemArray` is `std::vector<std::unique_ptr<SdlItem>>` (display list owns items); `SdlItem` also carries non-owning `userPtr`/callbacks.
- Media loading: `anim_load(path)` (`media/reader.cpp`) tries loaders in order `gif -> png -> zip -> libav`; returns `nullptr` on failure; on success computes/sets `totalDuration` from frame delays. `anim_create_color(w,h,rgba)` builds a 1-frame anim from an SDL surface.
- `sdl_init(title, vsync)` creates the global SDL window/renderer and calls `TTF_Init()`; on failure it exits; it registers `atexit(sdl_cleanup)` (`SDL_Quit()`).

## Gotchas

- Global mutable state lives in `sdl.cpp` (window, renderer, focus item, virtual camera/zoom, key/mouse callback registries). Many functions assume `sdl_init` has run and `sdl_get_renderer()` is non-null.
- Texture ownership: `SiTexture` wraps an `SDL_Texture*` and destroys it in its destructor; `SiAnim::pushTexture(SDL_Texture*)` takes ownership by wrapping into `shared_ptr<SiTexture>` (null kept, but size not queried) and updates anim width/height to the max frame size. `SiAnim::getTexture()` returns `nullptr` for out-of-range indices.
- Do not add a `const.h` with `true/false/TRUE/FALSE` macros (legacy hazard; the parent repo has its own `code/common/const.h`).
- Keep changes consistent with existing style/naming (`sdl_*` free functions, `Si*`/`SdlItem` classes, GPL file headers).
