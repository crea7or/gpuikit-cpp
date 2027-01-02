# GPUI Kit for C++20

**Windows x64 developer preview · 0.0.1**

This preview uses the recreated [GPUI v0.0.1](https://github.com/crea7or/gpui-cpp/releases/tag/v0.0.1) through a pinned checkout, an installed SDK or an existing parent target. See the [build guide](docs/build.md).

GPUI Kit is a C++20 port of the desktop subset of [Longbridge GPUI Kit](https://github.com/longbridge/gpui-kit). It provides controls, text editing, Markdown rendering and virtualized message lists on a Direct3D 11 and DirectWrite backend. The Windows backend uses [GPUI C++](https://github.com/crea7or/gpui-cpp) as a Git submodule. Building and running Kit requires no Rust toolchain.

This preview targets Windows 11 x64. Public APIs and binary compatibility may change. See the [preview notes](docs/preview.md) for installation, runtime requirements and known limitations.

## Try the gallery

Run `build\kit_gallery.exe --charts` to explore seven chart types, hover over values and switch between trends and breakdowns.

Run `build\kit_gallery.exe --dock` to rearrange workspace tabs, resize nested panes, zoom a group and restore a saved layout.

Run `build\kit_gallery.exe --editing` to edit code, compare it in split or unified view, select review notes and inspect element bounds.

Run `build\kit_gallery.exe --dates` to select a travel date range, browse two months and edit departure times.

Run `build\kit_gallery.exe --data` to search 10,000 projects, filter by status in a tree, sort table columns and rearrange grid items.

Run `build\kit_gallery.exe --overlays` to try the command palette, menus, notifications and nested dialogs.

Run `build\kit_gallery.exe --workspace` to explore navigation, tabs, a carousel, disclosures and searchable preferences.

Run `build\kit_gallery.exe --settings` to explore theme switching, ratings, a stepper, numeric editing, color selection and a split save button.

After building, run `build\kit_gallery.exe --display` for [display controls](docs/api.md), including interactive pagination, avatars and loading indicators. The offline SVG catalog includes Lucide icons. See `third_party/lucide/LICENSE` in the source tree or `share/doc/gpui_kit/lucide/LICENSE` in the SDK.

Install the [Windows build tools](docs/build.md). For a new checkout, run these commands in PowerShell.

```powershell
git clone --recurse-submodules https://github.com/crea7or/gpuikit-cpp.git
cd gpuikit-cpp
```

From the repository root, initialize any missing submodules, build and launch the gallery.

```powershell
git submodule update --init --recursive
.\build.cmd
.\build\kit_gallery.exe
```

The build script configures a Release build, compiles with one worker and runs CTest. If you already have an installed SDK, launch `bin\kit_gallery.exe` inside it.

Scroll either conversation, select a message or type `@` in a draft to see completions. Use Ctrl+C to copy selected text or Ctrl+Shift+C to copy its source. The menu opens settings, an image preview and offline sign-in examples. Use synthetic data in the gallery.

## Use Kit in a CMake project

Install the build with `.\build.cmd cmake --install build --prefix ./install`. Set `CMAKE_PREFIX_PATH` to the absolute path of the resulting `install` directory and link the exported target.

```cmake
cmake_minimum_required(VERSION 3.25)
project(hello_kit LANGUAGES CXX)
find_package(gpui_kit 0.0.1 CONFIG REQUIRED)
add_executable(hello_kit main.cpp)
target_link_libraries(hello_kit PRIVATE gpui_kit::gpui_kit)
```

For a minimal console example, save the following as `main.cpp`.

```cpp
#include <gpui_kit/kit.h>
#include <iostream>

int main() {
  gpui::App app;
  gpui_kit::init(app);
  std::cout << gpui_kit::markdown("Hello **Kit**").display << '\n';
}
```

Build for x64 Release with the dynamic MSVC runtime (`/MD`). The source example in `examples/minimal` also composes a layout. The SDK includes it in `share/gpui_kit/minimal`.

## Documentation

- [Windows preview](docs/preview.md) covers SDK verification, migration and limitations.
- [Build and test guide](docs/build.md) covers prerequisites, dependencies, coverage and installation checks.
- [API guide](docs/api.md) covers object lifetimes, text ranges, controls and conversations.

## Reporting issues

Include the Kit version, Windows build, compiler, GPU or WARP, display scale and a minimal reproduction. For text input problems, include the keyboard layout and input method. Remove personal information from examples and screenshots.

## Licensing

The C++ port uses the [MIT license](LICENSE). Adapted behavior and tests originate in Longbridge GPUI Kit 1.1.0 under [Apache-2.0](docs/licenses/LICENSE-APACHE). The SDK includes dependency licenses for GPUI, Taffy, MD4C, LunaSVG and PlutoVG.
