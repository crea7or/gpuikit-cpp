# Building and testing on Windows

Install Visual Studio 2022 with Desktop development with C++, the C++ Clang tools for Windows, CMake tools, Ninja and a Windows SDK with FXC. Use CMake 3.25 or later. The build wrapper discovers Visual Studio through vswhere or uses the active x64 developer prompt. The C++ build needs no Rust toolchain.

## Dependencies

Run `git submodule update --init --recursive` for the default SOURCE provider. It builds the recreated [GPUI v0.0.1](https://github.com/crea7or/gpui-cpp/commit/7f91affc3948d9e0250479ac640912dddb1d4213) directly. Set `GPUIC_ROOT` to select a different source tree. Use a fresh build directory for each provider.

For a standalone SDK set `-DGPUI_KIT_PROVIDER=PACKAGE` and point `gpui_DIR` at the installed `lib/cmake/gpui` directory. Install both libraries to the same prefix or give consumers both prefixes. For separate installations, pass `-GpuiPrefix <GPUI-install-directory>` to the installed `verify-install.ps1`. It checks each package location against the supplied directories.

If you installed the original GPUI v0.0.1, rebuild from the new pin and install to an empty prefix. The version number is unchanged, but the original SDK lacks `gpui/capture.h` and other required interfaces. Clear stale CMake caches and rebuild consumers.

For a parent build define gpui::gpui before adding Kit. The TARGET provider is then selected automatically. Kit compiles its own layout backend. GPUI receives no Kit definitions, sources or link dependencies. Use the same runtime, architecture and build configuration for all targets.

Run `scripts/check-sources.ps1` to verify the bundled Taffy, MD4C and LunaSVG sources against `third_party/sources.sha256`. In a Git checkout it also checks the GPUI revision and tracked build inputs against the submodule pin. Use `-Update` only after reviewing dependency changes.

The external sources below are bundled, including PlutoVG 1.3.3 in the LunaSVG revision. To refresh them, export the CMake build inputs, sources, headers and licenses from these exact revisions. For local experiments, CMake accepts compatible `GPUIC_ROOT`, `TAFFY_ROOT`, `MD4C_ROOT` and `LUNASVG_ROOT` overrides.

| Dependency | CMake setting | Revision |
|---|---|---|
| Taffy | `TAFFY_ROOT` | `c039beaf1caa8d4078868f6bc811a5b237631e3a` |
| [MD4C](https://github.com/mity/md4c) | `MD4C_ROOT` | `f9e5eb232b95b737373ae706648cb75bd259ed1a` |
| [LunaSVG](https://github.com/sammycage/lunasvg) with its PlutoVG submodule | `LUNASVG_ROOT` | `e8220ed1ab269860dc20d2de4e95e5560be26c68` |

The bundled MD4C adds the opt-in `MD_FLAG_NO_TABLE_PADDING` in `src/md4c.h` and guards the missing-cell loop in `src/md4c.c`. Preserve these changes when refreshing the dependency. Kit counts missing cells from the table width and applies its padding budget once per row. An unmodified MD4C override produces the same document but still visits every missing cell.

## Build and install

Compiler warnings fail the build for Kit, the gallery, the examples, the tests and the coverage executable. Dependencies retain their own policies. Linking `gpui_kit::gpui_kit` does not impose this setting on applications.

From the source root on Windows, run `./build.cmd` to build and run CTest. For the full preview checks, run the following instead.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/preview.ps1
```

The preview script checks dependencies, configures a fresh Release cache, builds with one worker, runs tests and enforces coverage floors of 98% lines and 93% branches. Windows CI runs the same checks.

The script installs under `build-preview/windows`, renames the complete SDK directory to a path containing spaces and verifies the installed metadata. It builds and runs the minimal example with MSVC and clang-cl. A separate consumer verifies both package discovery orders and exercises layout, styled text, SVG, focus, editing and capture. CI also builds Kit without a GPUI source tree and verifies separate installation prefixes. The final log line gives the verified SDK path.

For individual steps in an x64 developer shell with LLVM on PATH, use the following commands.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release -DTAFFY_BUILD_TESTS=ON
cmake --build build --parallel 1
ctest --test-dir build --parallel 1 --output-on-failure --no-tests=error
cmake --build build --target coverage --parallel 1
cmake --install build --prefix ./install
```

Windows CTest covers the text atlas, UI Automation, two-process OLE transfer, popup menu cancellation and a clipboard round trip. Live IME and mixed-DPI tests can skip when the required input method or displays are unavailable. Clipboard writes require a fresh private window station. Access denial skips that test and leaves the interactive clipboard untouched.

The separate Clang coverage target writes `build/coverage-html/index.html`. It instruments Kit sources and excludes dependencies, GPUI sources, the gallery and test code from the report.

## Check the installed package

The standalone CMake project in `tests/consumer` uses the installed targets and public headers.

```powershell
cmake -S tests/consumer -B build-consumer -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$((Resolve-Path ./install).Path)"
cmake --build build-consumer --parallel 1
.\build-consumer\consumer.exe
```

Run `.\install\bin\kit_gallery.exe` for the interactive example. The gallery also accepts `--check`, `--native-check` and `--hardware-check`.
