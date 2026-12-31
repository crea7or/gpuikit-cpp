# GPUI Kit development guide

This repository ports the desktop subset of [Longbridge GPUI Kit](https://github.com/longbridge/gpui-kit) to C++20. The first developer preview targets Windows 11 x64, Direct3D 11 and DirectWrite. Keep the public build self-contained apart from the documented Windows tools and Git submodule. API and ABI compatibility can change between previews.

## Working agreements

- Work on Windows only. Do not build or test on Linux unless explicitly requested. The C++ build needs no Rust toolchain. Use upstream Rust sources and existing measurements as references. Do not compile Rust as part of routine verification.
- Use **one logical CPU**. Run builds, analyzers, tests and coverage sequentially. Use one worker and retain the CMake and CTest parallelism limits. For a strict CPU limit, pin the working PowerShell process to one available logical processor before launching tools.
- For implementation requests, inspect the relevant behavior first, implement the code, write or update tests, then build, run tests and measure coverage. Complete the requested sequence without routine approval stops. Fix failures and rerun affected checks.
- Follow the C++ Core Guidelines. Prefer RAII, explicit ownership, bounded views and meaningful named constants. Preserve public behavior and document API or lifetime changes.
- Preserve unrelated work. Keep plans in ignored `plans/`, internal tools and investigations in ignored `internal/`, and generated output in ignored build directories. Public builds and CI must work without those private directories. Do not create ZIP artifacts. Commit, tag, push or publish only when requested.

## Where to work

| Area | Files and responsibilities |
| --- | --- |
| Public API | `include/gpui_kit/` with umbrella header `kit.h`. Keep [API documentation](docs/api.md) in sync. |
| Controls and services | `src/controls.cpp`, `widgets.cpp`, `services.cpp` and `key_codes.h` cover controls, themes, focus, overlays, menus and background services. |
| Text and input | `src/editor.cpp`, `paragraphs.cpp`, `text.cpp` and `flow.cpp` cover editing, shaping, Markdown, selection and inline objects. |
| Layout and scrolling | `src/backend.cpp` integrates retained layout and SVG rendering. `src/scroll.cpp` handles virtualized rows, measurement and scrolling. |
| Windows integration | `src/windows_drag.*` and `src/windows_drop.cpp` implement native transfer and menu handling. Rendering and text measurement use public GPUI interfaces. |
| Examples and tests | `examples/gallery.cpp` and `gallery_view.h` exercise the desktop UI. `examples/minimal/` is the installed example. `tests/` contains behavioral, native, coverage and SDK checks. `cmake/tests.cmake` registers tests and the coverage target. |

## Dependency boundaries

- Initialize the pinned GPUI submodule with git submodule update --init --recursive for SOURCE builds.
- Link the ordinary gpui::gpui target through SOURCE, PACKAGE or TARGET. Keep all component code, the Taffy adapter and private dependencies in Kit. Never patch, copy or inject code into GPUI. Verify both package discovery orders and parent builds.
- Taffy, MD4C, LunaSVG and PlutoVG are bundled. Run `scripts/check-sources.ps1` to verify the GPUI pin, tracked build inputs and bundled source hashes. Use `-Update` only after reviewing intentional dependency changes. Preserve dependency licenses and original attribution.
- Match GPUI headers and binaries. Test SDK relocation with both package discovery orders.

## Behavioral invariants

- Access UI state and application services on the GPUI application thread. Keep immutable theme snapshots per frame. Retain one layout tree per independent root and use stable, unique nonzero element IDs for reorderable content.
- Keep owner tokens alive for callbacks and panels. Account for synchronous dismissal, focus restoration and callbacks that can destroy their owner. Respect reduced motion and use elapsed time for animation.
- `Input` owns its edit history and borrows its text system. Text offsets are UTF-8 bytes except for the UTF-16 arguments to `mark`. Preserve Unicode cluster boundaries, bidi caret order, composition cancellation, undo and redo. Measurement, paint, hit testing and IME placement must agree on shaping, scrolling and inline metrics.
- Retain a selection scope per document group. Lazy selection loaders run synchronously during copy. Keep captured state alive until detach. Applications own link dispatch and remote resources. Use trusted SVG input.
- Retain one `MessageScroller` per conversation. Require positive logical heights and unique nonzero row keys. Include width, font and other measurement inputs in the layout revision. Capture the generation before scheduling remeasurement and reject stale results. Preserve scroll anchors and propagate unused wheel deltas.
- Check the active Win32 storage type before accessing a `STGMEDIUM` union member. Preserve COM ownership and release rules across success, cancellation and failure. Keep clipboard tests isolated from the interactive clipboard.

## Build and verify

Use Visual Studio 2022 with Desktop development with C++, Clang tools, CMake 3.25 or later, Ninja and a Windows SDK with FXC. Use x64 Release and the dynamic MSVC runtime (`/MD`). Run commands from the repository root in PowerShell.

For the routine build, tests and separate coverage target, run these commands in order. Stop on a failed command and resolve the failure before continuing.

```powershell
git submodule update --init --recursive
.\scripts\check-sources.ps1
.\build.cmd
.\build.cmd cmake --build build --target coverage --parallel 1
```

`build.cmd` configures a Release build with clang-cl, builds with one worker and runs CTest. To rerun just the tests, use `.\build.cmd ctest --test-dir build --parallel 1 --output-on-failure --no-tests=error`.

For a release candidate, run the same complete check as [Windows CI](.github/workflows/windows.yml).

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/preview.ps1
```

The preview script refreshes the Release configuration, builds, runs CTest, enforces coverage, installs the SDK and verifies relocation. It prints the verified SDK location. The default reports are `build-preview/windows/results.xml` and `build-preview/windows/coverage-html/index.html`.

### Quality checks

- Apply the supplied `.clang-format` to project-owned C++ files and verify with `clang-format --dry-run --Werror`. Include headers, examples, tests and C++ include fragments. Leave third-party and generated sources alone.
- Run clang-tidy with the supplied `.clang-tidy` and actual Windows compilation flags. Check project-owned headers beyond the default header filter, including test helpers. Fix diagnostics at the source. Keep exceptions narrow and documented. The Windows storage helpers have two scoped exceptions for tagged union access.
- Port applicable upstream Rust regression tests, preserving assertions and source attribution. Add focused C++ tests for Windows behavior, ownership, invalid inputs, reentrancy and regressions. Never lower coverage gates to pass a change.
- The separate LLVM coverage target enforces **98% line coverage and 93% branch coverage** for Kit sources and public headers. Dependencies, GPUI, examples and tests are excluded. Use the HTML report to identify untested behavior.

## Performance and native acceptance

- Compare equivalent Windows Release workloads, input data, viewport, fonts, scaling, renderer and repetition counts. Record the baseline and resulting latency or throughput. Investigate improvements above 10% and verify them by rerunning the same workloads. Report cold and warm measurements separately.
- Measure cold editor startup and first edit, large-document editing, scrolling, gallery rendering and input-to-frame latency. Distinguish scene construction from rendered frames. Report software WARP and hardware D3D11 separately. WARP provides a reproducible software path when GPU hardware is unavailable. It cannot establish hardware performance or full UI parity.
- The gallery supports `--check`, `--native-check`, `--hardware-check` and `--acceptance`. Use synthetic data. Follow [live Windows acceptance](docs/preview.md) for Narrator, clipboard, IME and mixed-DPI behavior. Manual copy tests replace the test desktop clipboard.
- Report passed, failed and skipped tests separately. A private window station, two different monitor scales or a compatible active IME may be unavailable. Record the specific limitation. Automated UI Automation and replay checks alone cannot establish spoken output, real candidate placement or physical monitor transitions.

## Preview release checklist

- Keep the preview version consistent across CMake, package metadata, consumer assertions, [README](README.md) and [preview notes](docs/preview.md). Document supported controls, known limitations and migration requirements.
- Verify a complete installation in a fresh prefix containing spaces. Preserve relocatable CMake and pkg-config metadata. Check licenses, examples, documentation links and absence of internal files or build artifacts.
- Build and run the installed minimal example with both MSVC and clang-cl. Run the gallery checks and the standalone integration consumer with a competing GPUI installation on the search path.
- Inspect Git status, the submodule pin and the public file list before publication. Report actual verification results, remaining manual checks and publication state. Previous results are historical evidence only.
