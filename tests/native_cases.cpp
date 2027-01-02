#include "branch_cases.h"
#ifdef GPUI_HAS_WINDOWS
#include <thread>
#include "../src/windows_drag.h"

// COM headers require the Windows types above.
#include <wrl/client.h>

namespace native_case {
inline constexpr auto window_size = 50;
inline constexpr auto editor_id = 7;
inline constexpr auto left = 10;
inline constexpr auto top = 15;
inline constexpr auto outer_width = 124;
inline constexpr auto height = 52;
inline constexpr auto ink = 0x112233;
inline constexpr auto paint_id = 90;
inline constexpr auto wheel = 12.25;
inline constexpr auto movement = 12.25f;
inline constexpr auto remainder = 7.75;
inline constexpr auto word_end = 7;
inline constexpr auto word_start = 5;
inline constexpr auto split_byte = 6;
inline constexpr auto hit = 5;
inline constexpr auto panel_id = 10;
inline constexpr auto long_length = 4100;
inline constexpr auto edits = 800;
inline constexpr auto undo_count = 80;
inline constexpr auto unbounded_height = 100000;
inline constexpr auto width = 100;
inline constexpr auto chip_width = 12;
inline constexpr auto chip_height = 16;
inline constexpr auto baseline = 10;
inline constexpr auto view_width = 200;
inline constexpr auto mouse_x = 20;
inline constexpr auto input_width = 120;
inline constexpr auto narrow_width = 50;
inline constexpr auto flow_width = 64;
inline constexpr auto scroll_step = 5;
}  // namespace native_case
namespace cases {
namespace {
using Drop = Input::Drop;
using Microsoft::WRL::ComPtr;
HRESULT WINAPI transport(HWND w, IDataObject* data, IDropSource*, DWORD allowed, DWORD* effect) {
  bool accept = true, deliver = false;
  Drop received = Drop::cancel;
  ComPtr<IDropTarget> t;
  t.Attach(detail::make_text_target(
      w,
      [&](float, float) {
        return accept;
      },
      [&](float, float, std::string s, Drop d) {
        if (s != "Привет")
          return false;
        received = d;
        return deliver;
      }));
  REQUIRE(t->QueryInterface(IID_IUnknown, nullptr) == E_POINTER);
  ComPtr<IUnknown> u;
  REQUIRE(SUCCEEDED(t.As(&u)));
  ComPtr<IDropTarget> q;
  REQUIRE(SUCCEEDED(u.As(&q)));
  ComPtr<IDataObject> wrong;
  REQUIRE(t.As(&wrong) == E_NOINTERFACE);
  DWORD e = allowed;
  REQUIRE(t->DragEnter(nullptr, 0, {}, &e) == S_OK && !e);
  REQUIRE(t->DragOver(0, {}, nullptr) == E_POINTER);
  REQUIRE(t->Drop(nullptr, 0, {}, &e) == S_OK && !e);
  e = allowed;
  REQUIRE(t->DragEnter(data, 0, {}, &e) == S_OK && e == DROPEFFECT_COPY);
  accept = false;
  REQUIRE(t->DragOver(0, {}, &e) == S_OK && !e);
  accept = true;
  e = DROPEFFECT_MOVE;
  REQUIRE(t->DragOver(0, {}, &e) == S_OK && e == DROPEFFECT_MOVE);
  REQUIRE(t->DragLeave() == S_OK);
  REQUIRE(t->DragOver(0, {}, &e) == S_OK && !e);
  e = allowed;
  REQUIRE(t->DragEnter(data, 0, {}, &e) == S_OK);
  REQUIRE(t->Drop(data, 0, {}, &e) == S_OK && !e && received == Drop::copy);
  deliver = true;
  *effect = allowed;
  REQUIRE(t->DragEnter(data, 0, {}, effect) == S_OK);
  *effect = allowed;
  REQUIRE(t->Drop(data, MK_SHIFT, {}, effect) == S_OK && received == Drop::move);
  return DRAGDROP_S_DROP;
}
void apartment_balance() {
  bool balanced = false;
  std::jthread worker([&] {
    {
      gpui_kit::detail::OleApartment first;
      gpui_kit::detail::OleApartment nested;
      if (!first.initialized() || !nested.initialized())
        return;
    }
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
      return;
    {
      gpui_kit::detail::OleApartment incompatible;
      if (incompatible.initialized()) {
        CoUninitialize();
        return;
      }
    }
    const auto again = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    balanced = again == S_FALSE;
    if (SUCCEEDED(again))
      CoUninitialize();
    CoUninitialize();
  });
  worker.join();
  REQUIRE(balanced);
}
void registration() {
  auto accept = [](float, float) {
    return true;
  };
  auto receive = [](float, float, std::string, Drop) {
    return true;
  };
  fails([&] {
    TextDropTarget t(nullptr, accept, receive);
  });
  std::unique_ptr<HWND__, decltype(&DestroyWindow)> window(CreateWindowExW(0,
                                                                           L"STATIC",
                                                                           L"",
                                                                           WS_POPUP,
                                                                           0,
                                                                           0,
                                                                           native_case::window_size,
                                                                           native_case::window_size,
                                                                           nullptr,
                                                                           nullptr,
                                                                           nullptr,
                                                                           nullptr),
                                                           DestroyWindow);
  auto w = window.get();
  REQUIRE(w);
  // A private, hidden HWND exercises the native UI Automation provider.
  REQUIRE(!LiveRegion::notify_window(w, "", Politeness::polite));
  REQUIRE(!LiveRegion::notify_window(w, "\xff", Politeness::polite));
  REQUIRE(LiveRegion::notify_window(w, "Workspace ready", Politeness::polite));
  REQUIRE(LiveRegion::notify_window(w, "Action needed", Politeness::assertive));
  fails([&] {
    TextDropTarget t(w, {}, receive);
  });
  fails([&] {
    TextDropTarget t(w, accept, {});
  });
  {
    TextDropTarget t(w, accept, receive);
    fails<std::runtime_error>([&] {
      TextDropTarget duplicate(w, accept, receive);
    });
    REQUIRE(detail::send_text(w, "", true, transport) == Drop::cancel);
    REQUIRE(detail::send_text(w, std::string("a\0b", 3), true, transport) == Drop::cancel);
    REQUIRE(detail::send_text(w, "Привет", true, transport) == Drop::move);
  }
  TextDropTarget t(w, accept, receive);
  window.reset();
}
void transfers(gpui::TextSystem& sys) {
  Input a(sys, native_case::input_width, true), b(sys, native_case::input_width),
      secret(sys, native_case::input_width, false, true);
  auto move = [](auto) {
    return Drop::move;
  };
  REQUIRE(a.drag(move) == Drop::cancel && !a.transfer(b, 0, Drop::move));
  a.commit("a\nbc");
  a.select({0, 2});
  REQUIRE(!a.transfer(b, 0, Drop::copy));
  a.select({2, 4});
  REQUIRE(a.drag({}) == Drop::cancel);
  REQUIRE(!a.transfer(b, 0, Drop::cancel) && !secret.transfer(b, 0, Drop::copy));
  REQUIRE(!a.transfer(b, 1, Drop::copy) && !a.transfer(a, 3, Drop::move));
  REQUIRE(a.transfer(a, 0, Drop::move) && a.model().text() == "bca\n");
  a.select({0, 1});
  REQUIRE(a.transfer(a, 1, Drop::copy) && a.model().text() == "bbca\n");
  b.mark({}, "s", {1, 1});
  REQUIRE(!a.transfer(b, 0, Drop::copy) && !b.transfer(a, 0, Drop::copy));
  REQUIRE(b.drag(move) == Drop::cancel && b.decorations().empty());
  REQUIRE(!b.handle(key(39)) && b.handle(key(27)));
  REQUIRE(!b.handle(key(27)));
  a.select({0, 2});
  REQUIRE(a.drag([&](auto) {
    a.select({0, 1});
    return Drop::move;
  }) == Drop::copy);
  REQUIRE(a.drag([&](auto) {
    a.commit("z");
    a.select({0, 1});
    return Drop::move;
  }) == Drop::copy);
  REQUIRE(a.drag([&](auto) {
    a.mark({}, "s", {1, 1});
    return Drop::move;
  }) == Drop::copy);
  a.focus(false);
  REQUIRE(!a.model().composition());
  a.select({0, 1});
  REQUIRE(a.drag(move) == Drop::move && a.model().text() == "bca\n");
  gpui::Scene s;
  secret.commit("secret");
  secret.paint(s, 1, box);
  REQUIRE(secret.decorations().empty() && s.nodes.front().text == "******");
}
void input(gpui::TextSystem& sys) {
  {
    Input draft(sys, native_case::width, true), single(sys, native_case::width),
        masked(sys, native_case::width, false, true);
    REQUIRE(draft.wheel(40) == 40 && single.wheel(-15) == -15);
    fails([&] {
      draft.wheel(inf);
    });
    draft.commit("one\ntwo\nthree\nfour\nfive\nsix\nseven");
    draft.select({0, 0});
    auto paint = [&](Input& input) {
      auto edit = input.present(native_case::editor_id, native_case::width, native_case::height);
      edit.bounds = {native_case::left, native_case::top, native_case::outer_width, native_case::height};
      edit.foreground = native_case::ink;
      gpui::Scene scene;
      input.paint_editor(scene, std::move(edit), native_case::paint_id);
      return scene;
    };
    auto first = paint(draft);
    REQUIRE(first.nodes.size() >= 2 && !first.nodes.front().paintText);
    REQUIRE(first.nodes.front().role == gpui::Role::edit);
    REQUIRE(first.nodes.front().text == draft.model().text());
    REQUIRE(first.nodes.at(1).foreground == 0x112233);
    REQUIRE(first.nodes.at(1).id == 90 && !first.nodes.at(1).hitTest);
    REQUIRE(draft.wheel(native_case::wheel) == 0);
    auto next = paint(draft);
    REQUIRE(first.nodes.at(1).bounds.y - next.nodes.at(1).bounds.y == native_case::movement);
    REQUIRE(draft.wheel(-20) == -native_case::remainder);
    const auto excess = draft.wheel(500);
    REQUIRE(excess > 0 && draft.scroll_offset() + excess == 500);
    draft.select({0, 0});
    REQUIRE(draft.scroll_offset() == 0);
    masked.commit("secret");
    auto hidden = paint(masked);
    REQUIRE(hidden.nodes.size() >= 2 && !hidden.nodes.front().paintText && hidden.nodes.front().text == "******");
    REQUIRE(hidden.nodes[1].paintText && hidden.nodes[1].text == "******" && hidden.nodes[1].clip);
  }
  Input a(sys, native_case::width, true, false, false);
  struct Clip : gpui::Clipboard {
    void write(std::string) override {}
    std::optional<std::string> read() override { return {}; }
  } clip;
  a.paste(clip);
  REQUIRE(!a.undo());
  a.commit("a  b\né");
  fails([&] {
    a.misspellings({{3, 1}});
  });
  fails([&] {
    a.misspellings({{native_case::split_byte, native_case::word_end}});
  });
  fails([&] {
    a.misspellings({{native_case::word_start, native_case::split_byte}});
  });
  a.focus(true);
  fails([&] {
    a.blink(-1ms);
  });
  REQUIRE(a.handle(key(36, true)));
  REQUIRE(a.handle(key(39, true)) && a.model().selection().first == 3);
  for (auto k : {37, 37, 39, 39, 39, 35, 36})
    REQUIRE(a.handle(key(k, true)));
  for (auto k : {37, 40, 40, 38, 35, 39})
    REQUIRE(a.handle(key(k)));
  for (auto k : {37, 39}) {
    a.select({0, 3});
    a.handle(key(k));
    REQUIRE(a.model().selected_text().empty());
  }
  a.pointer(Kind::move, native_case::hit, native_case::hit);
  a.mark({}, "X", {1, 1});
  REQUIRE(a.blink(700ms));
  a.pointer(Kind::down, 1, 0, true);
  REQUIRE(!a.model().composition());
  a.pointer(Kind::down, native_case::hit, 0, true);
  a.pointer(Kind::cancel, 0, 0);
  WindowRoot root;
  REQUIRE(root.route(key('A', true), 1, &a));
  REQUIRE(!root.route({Kind::leave}, 1, &a));
  auto owner = std::make_shared<int>();
  auto h = root.open({{native_case::panel_id, Layer::dialog, {1, 2}}, owner});
  REQUIRE(h.active());
  REQUIRE(!root.route(key(35), 2, &a));
  REQUIRE(root.route(key(35), 1, &a));
  a.select({0, 1});
  a.handle({Kind::input, 0, 0, "z"});
  REQUIRE(a.handle(key('Z', true)));
  REQUIRE(a.handle(key('Z', true, true)));
  Input b(sys, native_case::width);
  b.commit("a\r\nb");
  REQUIRE(b.model().text() == "ab");
  gpui::Scene scene;
  b.focus(true);
  b.paint(scene, 1, box);
  REQUIRE(scene.nodes.size() >= 3);
  b.commit(std::string(native_case::long_length, 'x'));
  b.paint(scene, 1, box);
  std::string long_text;
  for (int i = 0; i < native_case::edits; ++i)
    long_text += "abc\r\n\rxyz\n";
  a.commit(long_text);
  a.select({0, 0});
  const auto original = a.model().text();

  for (int i = 0; i < native_case::undo_count; ++i)
    REQUIRE(a.handle({Kind::input, 0, 0, "x"}));
  REQUIRE(a.model().can_undo() && !a.model().can_redo());
  REQUIRE(a.model().text() == std::string(80, 'x') + original);
  REQUIRE(a.undo() && a.model().text() == original);
  a.select({0, 0});
  REQUIRE(a.handle({Kind::input, 0, 0, "y"}));
  REQUIRE(!a.redo() && a.model().text() == "y" + original);
  a.select({0, a.model().text().size()});
  const auto& shape = a.model().shaped();
  REQUIRE(!shape.runs().empty());
  fails<std::out_of_range>([&] {
    shape.caret(a.model().text().size() + 1);
  });
  fails<std::out_of_range>([&] {
    shape.selection(1, 0);
  });
  fails<std::out_of_range>([&] {
    shape.selection(1, a.model().text().size() + 1);
  });
  a.paint(scene, 1, box);
  a.select({0, 0});
  a.paint(scene, 1, {0, 0, native_case::width, native_case::unbounded_height});
  REQUIRE(scene.nodes.size() > 500);
}
void flow(gpui::TextSystem& sys) {
  gpui::LayoutCache cache(sys);
  fails([] {
    InlineFlow empty(nullptr);
  });
  fails([&] {
    TextView empty(nullptr, sys, native_case::width);
  });
  bool hit = false;
  MarkdownExtensions ext{{}, {[&](auto, const MarkdownNode& node, auto) -> std::optional<InlineElement> {
                           if (node.kind != NodeKind::strong)
                             return {};
                           return InlineElement{
                               "x", native_case::chip_width, native_case::chip_height, native_case::baseline, [&] {
                                 hit = true;
                               }};
                         }}};
  auto d = std::make_shared<Document>(
      markdown("**hello** world\n\n~~~cpp\nint very_long_identifier = 17;\n~~~\n\nlast", ext));
  TextView v(d, sys, native_case::view_width);
  REQUIRE(v.activate(2, 4, {}) && hit);
  REQUIRE(!v.activate(-40, 20, {}));
  v.pointer(Kind::down, 0, 2, true);
  v.pointer(Kind::move, native_case::mouse_x, 2);
  v.pointer(Kind::leave, 1, 2);
  v.pointer(Kind::cancel, 0, 0);
  v.pointer(Kind::up, 0, 0);
  v.move(true, false);
  v.move(true, false);
  TextView link(std::make_shared<Document>(markdown("[a](test)")), sys, native_case::input_width);
  REQUIRE(!link.activate(1, 1, {}));
  InlineFlow f(d);
  constexpr auto infinity = std::numeric_limits<float>::infinity();
  fails([&] {
    f.layout_all(cache, 0);
  });
  fails([&] {
    f.layout_all(cache, native_case::narrow_width, {0});
  });
  fails([&] {
    f.layout_all(cache, infinity);
  });
  for (const auto height : {0.f, -1.f, std::numeric_limits<float>::quiet_NaN()})
    fails([&] {
      f.layout(cache, native_case::flow_width, height);
    });
  REQUIRE(!f.resize_object(999, 12, 16, 10));
  REQUIRE(!f.resize_object(0, -1, 16, 10));
  REQUIRE(!f.resize_object(0, 12, 0, 10));
  REQUIRE(!f.resize_object(0, 12, 16, -1));
  REQUIRE(!f.resize_object(0, infinity, 16, 10));
  REQUIRE(!f.resize_object(0, 12, 16, 10));
  REQUIRE(f.resize_object(0, 12, 16, 11));
  REQUIRE(f.resize_object(0, 12, 17, 11));
  f.layout_all(cache, native_case::flow_width);
  f.wheel(native_case::scroll_step);
  REQUIRE(f.hit(500, 500) <= d->display.size());
  REQUIRE(!f.selection({0, d->display.size()}).empty());
  gpui::Scene s;
  f.paint(s, view, 1);
  REQUIRE(!s.nodes.empty());
  const auto full_count = s.nodes.size();
  s.nodes.clear();
  const Rect clip{-500, -500, 10, 10};
  f.paint(s, clip, 1);
  REQUIRE(!s.nodes.empty() && s.nodes.size() < full_count);
  for (const auto& node : s.nodes)
    REQUIRE(clip.intersects(node.bounds));
}
}  // namespace
void native() {
  apartment_balance();
  registration();
  auto sys = gpui::windows_text();
  transfers(*sys);
  input(*sys);
  flow(*sys);
}
}  // namespace cases
#else
void cases::native() {}
#endif
