#include <bit>
#include <span>
#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>

#include "../src/windows_drag.h"

// COM headers require the Windows types above.
#include <oleacc.h>
#include <propvarutil.h>
#include <array>
#include <uiautomation.h>
#include <wrl/client.h>

#include <cstdlib>
#include <iostream>
#include <new>
#include <thread>

#include <gpui/capture.h>
namespace desktop_case {
inline constexpr auto window_width = 400;
inline constexpr auto window_height = 200;
inline constexpr auto second_row_y = 40.f;
inline constexpr auto radius = 4.f;
inline constexpr auto atlas_height = 80;
inline constexpr auto row_height = 40;
inline constexpr auto pixel_threshold = 80;
inline constexpr auto min_pixels = 10;
inline constexpr auto green = 0x00ff00;
inline constexpr auto long_label_length = 300;
inline constexpr auto blue = 0x0000ffU;
inline constexpr auto red = 0xff0000U;
inline constexpr auto wrap_width = 154;
inline constexpr auto atlas_width = 160;
inline constexpr auto half_width = 60;
inline constexpr auto half_height = 40;
inline constexpr auto monitor_width = 120;
inline constexpr auto monitor_height = 80;
inline constexpr auto standard_dpi = 96.f;
inline constexpr auto epsilon = .001f;
inline constexpr auto ime_width = 200;
inline constexpr auto ime_height = 40;
inline constexpr auto skip = 77;
inline constexpr auto timer_ms = 20;
inline constexpr auto menu_y = 15;
inline constexpr auto point = 10;
inline constexpr auto path_capacity = 32768;
inline constexpr auto wait_ms = 15000;
inline constexpr auto editor_height = 50;
inline constexpr auto clip_x = 20;
inline constexpr auto clip_inset = 40;
inline constexpr auto clip_bottom = 8;
inline constexpr auto origin_x = 12;
inline constexpr auto origin_y = 8;
inline constexpr auto wheel_step = .5f;
inline constexpr auto outside_x = 38;
inline constexpr auto width = 37;
inline constexpr auto height = 19;
inline constexpr auto red_shift = 16;
inline constexpr auto channel_bits = 8;
inline constexpr auto opaque = 255;
inline constexpr auto label_width = 341;
inline constexpr auto label_height = 49;
inline constexpr auto line_count = 300;
inline constexpr auto wide_line = 190;
inline constexpr auto caret_byte = 8;
inline constexpr auto expected_lines = 301;
inline constexpr auto editor_width = 240;
}  // namespace desktop_case
namespace {
using namespace gpui;
namespace kit = gpui_kit;
using Microsoft::WRL::ComPtr;
using Drop = kit::Input::Drop;
void check(bool ok, const char* what) {
  if (!ok)
    throw std::runtime_error(std::string(what) + " " + std::to_string(GetLastError()));
}
struct Window {
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;
  Window(Window&&) = delete;
  Window& operator=(Window&&) = delete;

  HWND h = CreateWindowExW(0,
                           L"STATIC",
                           L"Kit",
                           WS_POPUP,
                           0,
                           0,
                           desktop_case::window_width,
                           desktop_case::window_height,
                           nullptr,
                           nullptr,
                           nullptr,
                           nullptr);
  Window() { check(h != nullptr, "window"); }
  ~Window() { DestroyWindow(h); }
};
constexpr auto sample = "Привет 😀";
int atlas_test(Mode mode) {
  struct Labels final : View {
    std::string text = "Shared label";
    unsigned ink = 0xff0000;
    float width = 160;
    bool colored = false, rounded = false, placeholder = false;
    std::string title() const override { return "Atlas"; }
    void event(const Event&, Id) override {}
    Scene render(float, float, Id) override {
      Scene scene;
      // Rounded corners expose the backdrop. Keep it black for channel checks.
      scene.add(Element{3, {0, 0, desktop_case::atlas_width, desktop_case::atlas_height}, "", Role::group, 0, 0});
      for (Id id : {1, 2}) {
        Element e{id,
                  {0, id == 1 ? 0.f : desktop_case::second_row_y, width, desktop_case::row_height},
                  text,
                  Role::group,
                  0,
                  rounded ? desktop_case::radius : 0.f};
        e.foreground = id == 1 ? ink : desktop_case::blue;
        if (colored) {
          TextRun run{0, text.size()};
          run.color = desktop_case::green;
          e.runs.push_back(run);
        }
        if (placeholder) {
          e.role = Role::edit;
          e.accessibleName = std::exchange(e.text, {});
        }
        scene.add(std::move(e));
      }
      return scene;
    }
  } view;
  gpui::NativeCapture draw(desktop_case::atlas_width, desktop_case::atlas_height, mode);
  std::vector<unsigned char> pixels;
  auto capture = [&] {
    draw.draw(view, pixels);
  };
  auto verify = [&](int top, int bottom) {
    for (int row = 0; row < 2; ++row) {
      int channel = row ? bottom : top;
      unsigned lit = 0;
      for (int i = row * desktop_case::atlas_width * desktop_case::row_height * 4;
           i < (row + 1) * desktop_case::atlas_width * desktop_case::row_height * 4;
           i += 4) {
        if (pixels[i + channel] > desktop_case::pixel_threshold)
          ++lit;
        check(!pixels[i + (channel + 1) % 3] && !pixels[i + (channel + 2) % 3], "unexpected text tint");
      }
      check(lit > desktop_case::min_pixels, "missing label");
    }
  };
  capture();
  verify(0, 2);
  const auto initial = pixels;
  view.ink = desktop_case::green;
  capture();
  verify(1, 2);
  view.rounded = true;
  capture();
  verify(1, 2);
  view.rounded = false;
  view.ink = desktop_case::red;
  view.placeholder = true;
  capture();
  verify(0, 2);
  view.placeholder = false;
  view.colored = true;
  capture();
  verify(1, 1);
  view.colored = false;
  view.text = sample;
  capture();
  capture();
  view.text.assign(desktop_case::long_label_length, 'X');
  capture();
  capture();
  view.text = "Identical";
  view.ink = desktop_case::blue;
  capture();
  verify(2, 2);
  view.ink = desktop_case::red;
  view.text = "Shared label";
  view.width = desktop_case::wrap_width;
  capture();
  view.width = desktop_case::atlas_width;
  capture();
  check(initial == pixels, "stale atlas content");
  return 0;
}
int mixed_dpi() {
  check(SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) != nullptr, "per-monitor DPI context");
  Window window;
  auto life = std::make_shared<int>();
  DesktopWindow owner(window.h, life, {});
  const auto displays = windows_displays();
  check(!displays.empty(), "no display");
  auto move = [&](const Desktop& display) {
    const auto& box = display.work;
    check(SetWindowPos(window.h,
                       nullptr,
                       int(box.x + box.w / 2) - desktop_case::half_width,
                       int(box.y + box.h / 2) - desktop_case::half_height,
                       desktop_case::monitor_width,
                       desktop_case::monitor_height,
                       SWP_NOACTIVATE | SWP_NOZORDER),
          "move hidden window");
    const auto state = owner.snapshot();
    const auto dpi = GetDpiForWindow(window.h);
    check(dpi && state.display == display.id &&
              std::abs(state.scale - float(dpi) / desktop_case::standard_dpi) < desktop_case::epsilon,
          "monitor or scale mismatch");
    std::cout << "display dpi=" << dpi << '\n';
    return dpi;
  };
  const auto first = move(displays.front());
  bool changed = false;
  for (const auto& display : displays)
    if (move(display) != first)
      changed = true;
  check(move(displays.front()) == first, "scale after return");
  if (!changed)
    std::cerr << "Two distinct monitor scales required\n";
  return changed ? 0 : desktop_case::skip;
}

int live_ime() {
  const auto layout = GetKeyboardLayout(0);
  if (!ImmIsIME(layout) || !(ImmGetProperty(layout, IGP_SETCOMPSTR) & SCS_CAP_COMPSTR)) {
    std::cerr << "The active input method does not support IMM composition injection\n";
    return desktop_case::skip;
  }
  Window host;
  auto edit = CreateWindowExW(0,
                              L"EDIT",
                              L"",
                              WS_CHILD,
                              0,
                              0,
                              desktop_case::ime_width,
                              desktop_case::ime_height,
                              host.h,
                              nullptr,
                              GetModuleHandleW(nullptr),
                              nullptr);
  check(edit != nullptr, "IME editor");
  // Isolate composition from the default context of any other control.
  auto context = ImmCreateContext();
  check(context != nullptr, "IME context");
  auto previous = ImmAssociateContext(edit, context);
  std::wstring text = L"abc";
  const bool started =
      ImmSetOpenStatus(context, TRUE) &&
      ImmSetCompositionStringW(
          context, SCS_SETSTR, text.data(), static_cast<DWORD>(text.size() * sizeof(wchar_t)), nullptr, 0);
  const auto length = ImmGetCompositionStringW(context, GCS_COMPSTR, nullptr, 0);
  const bool cancelled = started && ImmNotifyIME(context, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
  const auto remaining = ImmGetCompositionStringW(context, GCS_COMPSTR, nullptr, 0);
  ImmAssociateContext(edit, previous);
  check(ImmDestroyContext(context), "IME cleanup");
  check(started && length > 0 && cancelled && (remaining == 0 || remaining == IMM_ERROR_NODATA),
        "live IMM composition and cancellation");
  return 0;
}
int station() {
  auto name = L"Kit-" + std::to_wstring(GetCurrentProcessId());
  auto original = GetProcessWindowStation();
  auto thread = GetThreadDesktop(GetCurrentThreadId());
  auto station = CreateWindowStationW(name.c_str(), CWF_CREATE_ONLY, MAXIMUM_ALLOWED, nullptr);
  if (!station && GetLastError() == ERROR_ACCESS_DENIED) {
    std::cerr << "Private clipboard station denied. Leaving the interactive "
                 "clipboard untouched.\n";
    return desktop_case::skip;
  }
  check(station != nullptr, "create station");
  check(SetProcessWindowStation(station), "set station");
  auto desk = CreateDesktopW(L"Default", nullptr, nullptr, 0, GENERIC_ALL, nullptr);
  check(desk && SetThreadDesktop(desk) && GetProcessWindowStation() == station && station != original &&
            GetThreadDesktop(GetCurrentThreadId()) == desk,
        "private desktop");
  {
    Window a, b;
    auto life = std::make_shared<int>();
    DesktopWindow source(a.h, life, {}), target(b.h, life, {});
    source.clipboard(ClipboardData{sample});
    check(target.clipboard(false).text == sample, "clipboard");
  }
  check(SetThreadDesktop(thread) && SetProcessWindowStation(original), "restore");
  CloseDesktop(desk);
  CloseWindowStation(station);
  return 0;
}
bool& entered() {
  static thread_local bool value{};
  return value;
}
LRESULT CALLBACK menu_proc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
  if (message == WM_INITMENUPOPUP) {
    entered() = GetMenuItemCount(std::bit_cast<HMENU>(wp)) == 1;
    // Cancel before Windows displays the menu on the interactive desktop.
    EndMenu();
  }
  if (message == WM_TIMER) {
    // TPM_NONOTIFY suppresses WM_INITMENUPOPUP on some Windows versions.
    GUITHREADINFO info{sizeof(info)};
    entered() =
        GetGUIThreadInfo(GetCurrentThreadId(), &info) && (info.flags & GUI_POPUPMENUMODE) && info.hwndMenuOwner == hwnd;
    EndMenu();
  }
  return DefWindowProcW(hwnd, message, wp, lp);
}
int menu_test() {
  {
    Window w;
    check(SetWindowLongPtrW(w.h, GWLP_WNDPROC, std::bit_cast<LONG_PTR>(&menu_proc)) != 0, "menu procedure");
    kit::NativeMenu menu;
    auto owner = std::make_shared<int>(0);
    menu.add({1, "Copy", true}, owner, [&] {
      ++*owner;
    });
    check(SetTimer(w.h, 1, desktop_case::timer_ms, nullptr) != 0, "menu timer");
    check(!menu.popup(w.h, desktop_case::point, desktop_case::menu_y) && entered() && !*owner,
          "native menu cancellation");
    KillTimer(w.h, 1);
  }
  return 0;
}
struct Ole {
  Ole(const Ole&) = delete;
  Ole& operator=(const Ole&) = delete;
  Ole(Ole&&) = delete;
  Ole& operator=(Ole&&) = delete;

  Ole() { check(SUCCEEDED(OleInitialize(nullptr)), "OLE"); }
  ~Ole() { OleUninitialize(); }
};
IDropTarget*& receiver() {
  static thread_local IDropTarget* value{};
  return value;
}
DWORD& keys() {
  static thread_local DWORD value{};
  return value;
}
HRESULT WINAPI deliver(HWND, IDataObject* data, IDropSource*, DWORD allowed, DWORD* effect) {
  POINTL p{desktop_case::point, desktop_case::point};
  *effect = allowed;
  if (FAILED(receiver()->DragEnter(data, keys(), p, effect)) || !*effect)
    return E_FAIL;
  *effect = allowed;
  if (FAILED(receiver()->DragOver(keys(), p, effect)) || !*effect)
    return E_FAIL;
  if (!keys())
    return SUCCEEDED(receiver()->DragLeave()) ? DRAGDROP_S_CANCEL : E_FAIL;
  *effect = allowed;
  return SUCCEEDED(receiver()->Drop(data, keys(), p, effect)) ? DRAGDROP_S_DROP : E_FAIL;
}
int sender(LRESULT token) {
  Ole ole;
  Window w;
  ComPtr<IDropTarget> proxy;
  check(SUCCEEDED(ObjectFromLresult(token, IID_IDropTarget, 0, IID_PPV_ARGS_Helper(proxy.GetAddressOf()))),
        "COM proxy");
  receiver() = proxy.Get();
  for (auto key : {MK_CONTROL, MK_SHIFT, 0}) {
    keys() = key;
    check(kit::detail::send_text(w.h, sample, true, deliver) == (key == MK_CONTROL ? Drop::copy
                                                                 : key             ? Drop::move
                                                                                   : Drop::cancel),
          "transfer");
  }
  return 0;
}
int transfer() {
  Ole ole;
  Window w;
  auto native = windows_text();
  kit::Input input(*native, desktop_case::editor_width);
  std::vector<Drop> received;
  ComPtr<IDropTarget> target;
  target.Attach(kit::detail::make_text_target(
      w.h,
      [](float x, float y) {
        return x >= 0 && y >= 0;
      },
      [&](float, float, std::string s, Drop action) {
        input.commit(std::move(s));
        received.push_back(action);
        return true;
      }));
  check(SUCCEEDED(RegisterDragDrop(w.h, target.Get())), "register");
  auto token = LresultFromObject(IID_IDropTarget, 0, target.Get());
  std::array<wchar_t, desktop_case::path_capacity> path{};
  check(GetModuleFileNameW(nullptr, path.data(), desktop_case::path_capacity) > 0, "module");
  auto args = L"\"" + std::wstring(path.data()) + L"\" send " + std::to_wstring(token);
  STARTUPINFOW start{sizeof(start)};
  PROCESS_INFORMATION child{};
  check(CreateProcessW(
            path.data(), args.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &start, &child),
        "spawn");
  CloseHandle(child.hThread);
  while (MsgWaitForMultipleObjects(1, &child.hProcess, FALSE, desktop_case::wait_ms, QS_ALLINPUT) ==
         WAIT_OBJECT_0 + 1) {
    MSG m;
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE))
      DispatchMessageW(&m);
  }
  DWORD status = 1;
  GetExitCodeProcess(child.hProcess, &status);
  CloseHandle(child.hProcess);
  RevokeDragDrop(w.h);
  check(!status && received == std::vector<Drop>{Drop::copy, Drop::move} &&
            input.model().text() == std::string(sample) + sample,
        "cross-process drop");
  return 0;
}
bool inspect(HWND hwnd) {
  ComPtr<IUIAutomation> u;
  if (FAILED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&u))))
    return false;
  ComPtr<IUIAutomationElement> root, found;
  ComPtr<IUIAutomationCondition> match;
  VARIANT v{};
  if (FAILED(InitVariantFromString(L"input-1", &v)))
    return false;
  auto hr = u->CreatePropertyCondition(UIA_AutomationIdPropertyId, v, &match);
  VariantClear(&v);
  if (FAILED(hr) || FAILED(u->ElementFromHandle(hwnd, &root)) || !root ||
      FAILED(root->FindFirst(TreeScope_Descendants, match.Get(), &found)) || !found)
    return false;
  BSTR name{};
  found->get_CurrentName(&name);
  bool ok = name && std::wstring_view(name) == L"Draft";
  SysFreeString(name);
  CONTROLTYPEID role{};
  BOOL enabled{}, focusable{};
  ok = ok && SUCCEEDED(found->get_CurrentControlType(&role)) && role == UIA_EditControlTypeId &&
       SUCCEEDED(found->get_CurrentIsEnabled(&enabled)) && enabled &&
       SUCCEEDED(found->get_CurrentIsKeyboardFocusable(&focusable)) && focusable;
  auto has_control = [&](const wchar_t* label, CONTROLTYPEID expected) {
    if (FAILED(InitVariantFromString(label, &v)))
      return false;
    match.Reset();
    hr = u->CreatePropertyCondition(UIA_NamePropertyId, v, &match);
    VariantClear(&v);
    found.Reset();
    return SUCCEEDED(hr) && SUCCEEDED(root->FindFirst(TreeScope_Descendants, match.Get(), &found)) && found &&
           SUCCEEDED(found->get_CurrentControlType(&role)) && role == expected;
  };
  return ok && has_control(L"Import progress", UIA_ProgressBarControlTypeId) &&
         has_control(L"Star 1 / 5", UIA_ButtonControlTypeId) &&
         has_control(L"Workspace overview", UIA_TabItemControlTypeId) &&
         has_control(L"Workspace ready", UIA_GroupControlTypeId) &&
         has_control(L"Project records", UIA_TableControlTypeId) && has_control(L"Minute", UIA_SpinnerControlTypeId) &&
         has_control(L"Code review", UIA_GroupControlTypeId) &&
         has_control(L"Docked notes", UIA_TabItemControlTypeId) &&
         has_control(L"Weekly revenue", UIA_ImageControlTypeId);
}
struct AutomationView final : View {
  std::unique_ptr<TextSystem> native = windows_text();
  std::unique_ptr<kit::Input> input;
  DesktopWindow desktop;
  bool ok = false;
  std::jthread worker;
  std::string title() const override { return "Kit accessibility test"; }
  void opened(DesktopWindow& w) override { desktop = w; }
  void event(const Event&, Id) override {}
  Scene render(float, float, Id) override {
    Scene scene;
    if (!input)
      input = std::make_unique<kit::Input>(*native, desktop_case::editor_width);
    auto e = input->present(1, desktop_case::editor_width, desktop_case::editor_height);
    e.accessibleName = "Draft";
    scene.add(std::move(e));
    kit::ProgressCircle progress;
    progress.label = "Import progress";
    progress.percent = desktop_case::second_row_y;
    scene.add(progress.present(2,
                               {0, desktop_case::second_row_y, desktop_case::row_height, desktop_case::row_height},
                               *kit::Theme{}.snapshot()));
    kit::Rating{}.paint(scene,
                        3,
                        {0, desktop_case::atlas_height, desktop_case::editor_width, desktop_case::row_height},
                        *kit::Theme{}.snapshot());
    constexpr Id tab_list = 10, overview = 11;
    kit::TabBar tabs;
    tabs.items = {{overview, "Workspace overview"}};
    tabs.selected = overview;
    tabs.paint(scene,
               tab_list,
               {0,
                desktop_case::atlas_height + desktop_case::row_height,
                desktop_case::editor_width,
                desktop_case::row_height},
               *kit::Theme{}.snapshot(),
               "Pages");
    constexpr Id region = 20;
    constexpr Id time_field_id = 40;
    kit::TimeField time;
    time.paint(scene,
               time_field_id,
               {0,
                desktop_case::atlas_height + 4 * desktop_case::row_height,
                desktop_case::editor_width,
                desktop_case::row_height},
               *kit::Theme{}.snapshot());
    constexpr Id review_id = 60;
    constexpr float review_row = 5;
    kit::Diff review;
    review.name = "Code review";
    review.reset({kit::DiffFile::compare("test", "A", "B")});
    review.paint(scene,
                 review_id,
                 {0,
                  desktop_case::atlas_height + review_row * desktop_case::row_height,
                  desktop_case::editor_width,
                  desktop_case::row_height},
                 *kit::Theme{}.snapshot());
    constexpr Id dock_id = 400;
    constexpr float dock_row = 6;
    kit::DockArea area;
    area.restore({{1, {{2, "notes", "Docked notes"}}}});
    area.paint(scene,
               dock_id,
               {0,
                desktop_case::atlas_height + dock_row * desktop_case::row_height,
                desktop_case::editor_width,
                desktop_case::row_height},
               *kit::Theme{}.snapshot());
    constexpr Id chart_id = 500;
    constexpr float chart_row = 7;
    kit::LineChart plot;
    plot.name = "Weekly revenue";
    plot.reset({{}, {{"Revenue", {1, 2}}}});
    plot.paint(scene,
               chart_id,
               {0,
                desktop_case::atlas_height + chart_row * desktop_case::row_height,
                desktop_case::editor_width,
                desktop_case::row_height},
               *kit::Theme{}.snapshot());
    kit::Table records;
    records.caption = "Project records";
    records.paint(scene,
                  region + 1,
                  {0,
                   desktop_case::atlas_height + 3 * desktop_case::row_height,
                   desktop_case::editor_width,
                   desktop_case::row_height},
                  *kit::Theme{}.snapshot());
    kit::LiveRegion{"Workspace ready"}.paint(scene,
                                             region,
                                             {0,
                                              desktop_case::atlas_height + 2 * desktop_case::row_height,
                                              desktop_case::editor_width,
                                              desktop_case::row_height},
                                             *kit::Theme{}.snapshot());
    return scene;
  }
  void drawn(DrawOutcome outcome) override {
    if (!outcome.attempts)
      return;
    auto hwnd = static_cast<HWND>(desktop.native_handle());
    if (worker.joinable())
      return;
    worker = std::jthread([this, hwnd] {
      if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
        ok = inspect(hwnd);
        CoUninitialize();
      }
      PostMessageW(hwnd, WM_CLOSE, 0, 0);
    });
  }
};
}  // namespace
int main(int argc, char** argv) try {
  const std::span arguments(argv, static_cast<size_t>(argc));
  if (argc < 2)
    return 2;
  std::string_view mode = arguments[1];
  if (mode == "station")
    return station();
  if (mode == "atlas")
    return atlas_test(Mode::warp);
  if (mode == "atlas-hardware")
    return atlas_test(Mode::hardware);
  if (mode == "mixed-dpi")
    return mixed_dpi();
  if (mode == "live-ime")
    return live_ime();
  if (mode == "replay") {
    struct Replay final : gpui::View {
      bool active = false;
      void event(const gpui::Event& e, gpui::Id id) override {
        if (id == 1 && e.kind == Kind::up)
          active = true;
      }
      Scene render(float w, float h, Id) override {
        Scene scene;
        scene.add({1, {0, 0, w, h}, "", Role::button, active ? desktop_case::red : desktop_case::blue, 0});
        return scene;
      }
    } view;
    constexpr unsigned replay_width = 37, replay_height = 19;
    NativeCapture capture(replay_width, replay_height, Mode::warp);
    std::vector<unsigned char> pixels;
    capture.draw(view, pixels);
    check(pixels[2] == uiDefaults::channelMax, "replay blue");
    for (auto kind : {Kind::down, Kind::up}) {
      Event e{kind, 4, 4};
      view.event(e, capture.frame().window.dispatch(e));
    }
    capture.draw(view, pixels);
    check(pixels[0] == uiDefaults::channelMax, "replayed click");
    return 0;
  }
  if (mode == "menu")
    return menu_test();
  if (mode == "capture") {
    struct Solid final : gpui::View {
      unsigned color = 0x123456;
      bool explicit_corners = false;
      bool clipped = false;
      std::string label;
      std::string title() const override { return "Capture"; }
      void event(const gpui::Event&, gpui::Id) override {}
      gpui::Scene render(float w, float h, gpui::Id) override {
        gpui::Scene scene;
        gpui::Element element{1, {0, 0, w, h}, label, gpui::Role::group, color, 0};
        if (explicit_corners)
          element.corners = gpui::Corners{};
        if (clipped)
          element.clip =
              gpui::Rect{desktop_case::clip_x, 3, w - desktop_case::clip_inset, h - desktop_case::clip_bottom};
        scene.add(std::move(element));
        return scene;
      }
    } view;

    gpui::NativeCapture draw(desktop_case::width, desktop_case::height, gpui::Mode::warp);
    std::vector<unsigned char> rgba;
    for (auto color : {0x123456u, 0xe30180u, 0xff9900u}) {
      view.color = color;
      draw.draw(view, rgba);
      gpui::Event wheel{gpui::Kind::wheel, 0, desktop_case::wheel_step};
      wheel.scroll =
          gpui::Event::Scroll{desktop_case::origin_x, desktop_case::origin_y, 0, desktop_case::wheel_step, true};
      check(draw.frame().window.dispatch(wheel) == 1, "capture wheel hit");
      wheel.scroll->originX = desktop_case::outside_x;
      check(!draw.frame().window.dispatch(wheel), "capture wheel miss");
      check(rgba.size() == desktop_case::width * desktop_case::height * 4, "capture size");
      for (size_t i = 0; i < rgba.size(); i += 4)
        check(rgba[i] == (color >> desktop_case::red_shift) &&
                  rgba[i + 1] == ((color >> desktop_case::channel_bits) & desktop_case::opaque) &&
                  rgba[i + 2] == (color & desktop_case::opaque) && rgba[i + 3] == desktop_case::opaque,
              "RGBA channels");
    }
    gpui::NativeCapture labels(desktop_case::label_width, desktop_case::label_height, gpui::Mode::warp);
    view.label = "A";
    labels.draw(view, rgba);
    const auto short_label = rgba;
    view.label = "An increasingly wide text upload";
    labels.draw(view, rgba);
    check(short_label != rgba, "wider text upload");
    const auto flat = rgba;
    view.explicit_corners = true;
    labels.draw(view, rgba);
    check(flat == rgba, "WARP flat and general shader pixels");
    view.clipped = true;
    labels.draw(view, rgba);
    const auto clipped = rgba;
    check(clipped != flat, "clip excludes background pixels");
    view.explicit_corners = false;
    labels.draw(view, rgba);
    check(clipped == rgba, "WARP clipped background and glyph pixels");
    view.clipped = false;
    view.label = "A";
    labels.draw(view, rgba);
    check(short_label == rgba, "retained text after upload growth");
    auto native = windows_text();
    kit::Input document(*native, desktop_case::editor_width, true, false, false);
    std::string source;
    const std::string line = "Short ASCII row";
    const std::string wide(96, 'W');
    for (int i = 0; i < desktop_case::line_count; ++i) {
      source += i == desktop_case::wide_line ? wide : line;
      source += "\r\n";
    }
    const size_t at = 190 * (line.size() + 2);
    document.commit(source);
    const auto& shape = document.model().shaped();
    auto expected = native->shape(wide, desktop_case::editor_width, false);
    const float top = 190 * native->shape(line, 240, false)->bounds().h;
    const auto caret = shape.caret(at + 8);
    check(caret.x == expected->caret(desktop_case::caret_byte).x && caret.y == top &&
              shape.hit(caret.x, caret.y + 1) == at + desktop_case::caret_byte,
          "offscreen caret and hit");
    check(shape.bounds().w == expected->bounds().w && shape.height() == shape.bounds().h &&
              shape.lines().size() == desktop_case::expected_lines && shape.stops().back() == source.size(),
          "deferred width and full row geometry");
    document.select({at, at});
    document.handle({Kind::input, 0, 0, "W"});
    check(document.model().shaped().bounds().w ==
              native->shape("W" + wide, desktop_case::editor_width, false)->bounds().w,
          "widest row after insertion");
    check(document.undo() && document.model().shaped().bounds().w == expected->bounds().w, "deferred width after undo");
    return 0;
  }
  if (mode == "transfer")
    return transfer();
  if (mode == "send" && argc == 3)
    return sender(std::stoll(arguments[2]));
  if (mode != "automation")
    return 2;
  gpui::App app;
  auto probe = std::make_shared<AutomationView>();
  auto status = gpui::windows(false, true)->run(app, {probe}, gpui::Mode::warp);
  if (probe->worker.joinable())
    probe->worker.join();
  return probe->ok ? status : 1;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
