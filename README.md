# sdl_item

Small SDL2-based rendering/input helper library used by World of Gnome.

## Build

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

## Install

```sh
cmake --install build --prefix /tmp/sdl_item-install
```

Installs:
- library target (`sdl_item`)
- CMake package config (`sdl_itemConfig.cmake`, `sdl_item::sdl_item`)
- public headers under `include/sdl_item/`

## CMake usage

```cmake
find_package(sdl_item CONFIG REQUIRED)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE sdl_item::sdl_item)
```

## Public vs internal headers

Public headers (installed):
- `include/sdl.h` - main SDL context/render/input API
- `include/SdlItem.h` - drawable/UI item
- `include/SiAnim.h` - animation container
- `include/SiTexture.h` - SDL texture RAII wrapper
- `include/SiKeyCallback.h`, `include/SiMouseEvent.h` - input callback types
- `media/reader.h` - media loading helpers (`anim_load`, `anim_create_color`)

Internal headers (not installed): media decoder implementation headers under `media/` except `reader.h`.
