# Windows x64 developer preview 0.0.1

This preview targets the desktop subset of Longbridge GPUI Kit. The SDK includes static C++ libraries, matching GPUI headers, CMake exports, dependency notices, a console example and the interactive gallery. The gallery demonstrates local conversations, rich text selection, native text editing, suggestions, settings, OTP and image preview. It does not connect to a messaging or sign-in service.

## Install the SDK

Use Windows 11 x64 with system fonts and Direct3D 11 hardware or WARP. Install the x64 Visual C++ 2015–2022 Redistributable for the dynamic Release runtime. Building a consumer requires Visual Studio 2022 C++ x64 tools, a Windows SDK, CMake 3.25 or later and Ninja. Use the x64 Release configuration with the dynamic MSVC runtime (/MD). No Rust installation is required.

Follow the [build prerequisites](build.md), then run these commands from the source root in PowerShell. Use an empty installation directory. The development gallery is unsigned.

```powershell
git submodule update --init --recursive
.\build.cmd
.\build.cmd cmake --install build --prefix '.\install\GPUI Kit'
& '.\install\GPUI Kit\share\gpui_kit\verify-install.ps1' -Compiler cl
& '.\install\GPUI Kit\bin\kit_gallery.exe'
```

The verification script builds a copy of `share/gpui_kit/minimal` in a new temporary directory, checks package discovery and runs the console example and hidden WARP gallery. The console prints `Hello Kit`. Supply the SDK root as `CMAKE_PREFIX_PATH` to your own CMake project. See the [API guide](api.md) for lifetime rules.

## Compatibility and migration

Preview APIs and ABI can change between builds. Install each preview to an empty prefix, clear old CMake package selections, and rebuild the application and any plug-ins that link Kit or GPUI. Use the same compatible GPUI package and runtime configuration throughout the application. CMake exposes the numeric version for package discovery and `gpui_kit_VERSION_STRING` for the preview identifier.

InlineFlow::layout now requires the height of the view and lays out only the visible paragraphs. Replace earlier calls by layout_all to keep a complete layout with an exact height, or add the view height and adopt scroll and measure. InlineFlow::paint now reserves two element IDs per displayed byte instead of one per painted item. LayoutCache can no longer be copied or moved.

Checkbox and Choices no longer react to the Space or Enter press itself. They change on the activation that GPUI sends when the key is released, like Button and Switch. Forward that event if an application passed only key presses. For single-line fields (including passwords) and unwrapped multiline fields drawn with Input::paint or Input::paint_editor, add horizontal_offset to positions passed to the text model directly, as with scroll_offset.

Masked inputs no longer support undo and redo, so an earlier password cannot be restored. Other inputs drop the oldest undo steps once the replaced text exceeds 16 MiB. Large Markdown tables can omit blank cells at the end of short rows.

## Known limitations

- Windows x64 is the only desktop target in this preview. A subset of the Rust controls and behaviors is covered. Text shaping, wrapping, theme fidelity and accessibility can vary by application and system.
- WARP uses CPU rendering. Startup time and scrolling performance vary with display size, graphics drivers and available CPU time.
- UI Automation and simulated composition tests do not establish speech quality, candidate placement in a live IME or physical mixed-monitor behavior. A private clipboard test can skip when station creation is denied.

## Live Windows acceptance

Use a dedicated test desktop with two monitors set to different scaling percentages, an active Japanese or Chinese IME, and Narrator. Use synthetic input. The copy step replaces the test desktop clipboard. Run `bin\kit_gallery.exe --acceptance` from a terminal. Record the source revision, Windows build, adapter, monitor scales, IME and results with the candidate.

1. Start Narrator and focus each draft. Check that each editor has a distinct name, the edit role and the expected text. Open settings and check that the toggle names and state changes are announced. Close settings and check focus restoration.
2. In an empty draft type `kit-check`, select all and copy. Paste into the other empty draft. Check the exact text and undo once. Also try copying a Unicode selection with an emoji.
3. Start composing in a draft, verify the candidate follows the caret, and cancel. Confirm the original text and selection remain. Compose again and commit. Check for one insertion, no unexpected send and one-step undo.
4. Move the window to the other display and back. Verify editor size, caret, hit testing, focus and selection on both displays. Repeat during composition.
5. Close the window. The process prints event flags and returns nonzero for missing signals. The flags record IME messages, a matching ASCII copy and paste, a DPI round trip and an accessibility client connection. They cannot confirm spoken output, exact visual geometry or human interaction quality. Record those observations separately.
