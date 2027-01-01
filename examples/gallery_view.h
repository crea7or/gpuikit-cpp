#pragma once

#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>

#include <bit>
#include <deque>
#include <iostream>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "acceptance.h"
namespace gallery_ui {
inline constexpr auto tall_row = 66.f;
inline constexpr auto short_row = 44.f;
inline constexpr auto wheel_step = 12;
inline constexpr auto cache_limit = 128;
inline constexpr auto draft_width = 320;
inline constexpr auto seed_count = 10000;
inline constexpr auto first_post = 10001;
inline constexpr auto post_height = 72;
inline constexpr auto credential_width = 240;
inline constexpr auto minimum_width = 360;
inline constexpr auto minimum_height = 300;
inline constexpr auto thread_message = 2000012;
inline constexpr auto suggestion = 1000003;
inline constexpr auto send = 1000002;
inline constexpr auto last_frame = 6;
inline constexpr auto image_width = 640;
inline constexpr auto image_height = 360;
inline constexpr auto escape = 27;
inline constexpr auto tab = 9;
inline constexpr auto enter = 13;
inline constexpr auto space = 32;
inline constexpr auto del = 46;
inline constexpr auto backspace = 8;
inline constexpr auto verification = 32;
inline constexpr auto channel_input = 1000001;
inline constexpr auto thread_input = 2000001;
inline constexpr auto minimum_pane_width = 2.f;
inline constexpr auto title_height = 44;
inline constexpr auto pane_inset = 20;
inline constexpr auto draft_limit = 100;
inline constexpr auto draft_minimum = 40.f;
inline constexpr auto pane_padding = 10;
inline constexpr auto header_top = 8;
inline constexpr auto messages_top = 52;
inline constexpr auto width_bits = 32;
inline constexpr auto row_inset = 22;
inline constexpr auto scrollbar = 5;
inline constexpr auto jump_button = 6;
inline constexpr auto marker_base = 500000;
inline constexpr auto highlight_alpha = .35f;
inline constexpr auto editor_base = 700000;
inline constexpr auto send_width = 66;
inline constexpr auto send_height = 40;
inline constexpr auto suggestion_offset = 40;
inline constexpr auto toast_base = 70;
inline constexpr auto dialog_width = 340.f;
inline constexpr auto shade_alpha = .55f;
inline constexpr auto preview = 43;
inline constexpr auto preview_top = 48;
inline constexpr auto close_inset = 84;
inline constexpr auto close_width = 80.f;
inline constexpr auto button_height = 36;
inline constexpr auto dialog_height = 220;
inline constexpr auto heading = 37;
inline constexpr auto heading_top = 8;
inline constexpr auto settings = 31;
inline constexpr auto first_row = 56;
inline constexpr auto second_row = 102;
inline constexpr auto login_top = 56.f;
inline constexpr auto password_top = 102.f;
inline constexpr auto control_layer = 5;
inline constexpr auto otp_top = 70;
inline constexpr auto field_inset = 24;
inline constexpr auto field_height = 38;
inline constexpr auto otp = 60;
inline constexpr auto close_top = 164;
inline constexpr auto sign_in = 39;
inline constexpr auto password = 42;
inline constexpr auto login = 41;
inline constexpr auto close_button = 35;
inline constexpr auto backdrop = 30;
inline constexpr auto theme_button = 33;
inline constexpr auto motion_button = 34;
inline constexpr auto thread_base = 2000000;
inline constexpr auto channel_base = 1000000;
inline constexpr auto padding = 12;
inline constexpr auto vertical_padding = 6;
inline constexpr auto message_base = 10;
inline constexpr auto toast_ms = 2500;
}  // namespace gallery_ui
using namespace gpui;
namespace kit = gpui_kit;
namespace {
struct Pane {
  static constexpr float row_minimum(Id id) {
    return id <= gallery_ui::seed_count && id % 3 == 0 ? gallery_ui::tall_row : gallery_ui::short_row;
  }
  struct Mounted {
    Rect box;
    std::shared_ptr<const kit::Document> doc;
    std::shared_ptr<const TextLayout> layout;
    std::shared_ptr<const Element> presentation;
  };
  std::map<Id, Mounted> mounted;
  Rect composer{};
  size_t measured = 0;
  std::map<Id, Mounted> prepared;
  std::deque<Id> insertion_order;
  std::optional<double> measured_offset;
  size_t stable_frames = 0;
  void retire_rows(bool changed) {
    constexpr size_t idle_frames = 16;
    if (changed)
      stable_frames = 0;
    else if (stable_frames < idle_frames && ++stable_frames == idle_frames) {
      std::erase_if(insertion_order, [&](Id key) {
        if (mounted.contains(key))
          return false;
        prepared.erase(key);
        return true;
      });
      cache.trim(mounted.size());
    }
  }
  float last_width = 0, last_font = 0;
  Mounted prepare(Id key, float width, float font) {
    if (width != last_width || font != last_font) {
      prepared.clear();
      insertion_order.clear();
      cache.clear();
      last_width = width;
      last_font = font;
    }
    if (auto i = prepared.find(key); i != prepared.end())
      return i->second;
    auto doc = std::make_shared<kit::Document>(kit::markdown(message(key)));
    auto presentation = std::make_shared<Element>(doc->present(0, {}, font));
    auto layout = cache.styled(doc->display, width, true, font, false, presentation->runs);
    // Scrolling toward the start makes the smallest ID the newest entry.
    if (prepared.size() >= gallery_ui::cache_limit) {
      prepared.erase(insertion_order.front());
      insertion_order.pop_front();
    }
    insertion_order.push_back(key);
    return prepared.emplace(key, Mounted{{}, doc, layout, presentation}).first->second;
  }
  kit::TextCache cache;
  std::optional<kit::Endpoint> start, finish;
  bool dragging = false;
  Rect viewport{};
  bool completion_dismissed = false;
  bool suggest() const { return !completion_dismissed && draft.model().text().ends_with("@"); }
  kit::TextSelection selection;
  void register_row(Id id) {
    selection.attach_lazy(id, id, [this, id] {
      return std::make_shared<kit::Document>(kit::markdown(message(id)));
    });
  }
  std::string copy(bool raw) const { return start && finish ? selection.copy(*start, *finish, raw) : std::string{}; }
  void pointer(const Event& e) {
    if (e.kind == Kind::cancel) {
      dragging = false;
      return;
    }
    if (e.kind == Kind::down) {
      dragging = true;
      start.reset();
    }
    if (!dragging)
      return;
    if (e.y < viewport.y)
      list.wheel(-gallery_ui::wheel_step);
    if (e.y > viewport.y + viewport.h)
      list.wheel(gallery_ui::wheel_step);
    for (auto& [id, row] : mounted) {
      auto y = std::clamp(e.y, viewport.y, viewport.y + std::max(0.f, viewport.h - 1));
      if (y < row.box.y || y >= row.box.y + row.box.h)
        continue;
      finish = kit::Endpoint{id, row.layout->hit(e.x - row.box.x, y - row.box.y)};
      if (!start)
        start = finish;
      break;
    }
    if (e.kind == Kind::up)
      dragging = false;
  }
  kit::MessageScroller list;
  kit::Input draft;
  std::vector<std::string> posts;
  Id selected = 0;
  explicit Pane(TextSystem& system)
      : cache(system, gallery_ui::cache_limit), draft(system, gallery_ui::draft_width, true) {
    std::vector<kit::Row> rows;
    for (Id i = 1; i <= gallery_ui::seed_count; ++i)
      rows.push_back({i, row_minimum(i)});
    for (auto row : rows)
      register_row(row.key);
    list.reset(rows);
    list.scrollbar = list.jump_button = false;
  }
  std::string message(Id id) const {
    if (id > gallery_ui::seed_count)
      return posts.at(id - gallery_ui::first_post);
    return "**" + std::string(id % 2 ? "Mira" : "Kai") + "**   #" + std::to_string(id) +
           (id % 3 ? "   Build ready" : "   See [notes](app:notes)  \nLayout review at 14:00");
  }
  void send() {
    if (draft.model().text().empty())
      return;
    posts.push_back(draft.model().text());
    auto row = kit::Row{list.size() + 1, gallery_ui::post_height};
    list.append({&row, 1});
    register_row(row.key);
    list.end();
    draft.select({0, posts.back().size()});
    draft.commit("");
  }
};
struct Gallery final : View {
  std::unique_ptr<TextSystem> system = kit::adaptive_windows_text();
  Pane channel{*system}, thread{*system};
  kit::LayoutTree layout;
  kit::Theme& theme;
  kit::Root overlays;
  kit::Input login{*system, gallery_ui::credential_width}, password{*system, gallery_ui::credential_width, false, true};
  kit::TitleBar title_bar{{}, {}};
  Bitmap preview;
  WindowControl hit_control(float x, float y) const override { return title_bar.hit(x, y); }
  WindowOptions options() const override {
    WindowOptions options;
    options.minimumWidth = gallery_ui::minimum_width;
    options.minimumHeight = gallery_ui::minimum_height;
    return options;
  }
  DesktopWindow desktop;
  std::optional<DesktopAcceptance> acceptance;
  void accessibility_active(bool active) override {
    if (acceptance)
      acceptance->accessibility(active);
  }
  bool hidden_check = false, painted = false;
  int native_frame = 0;
  Id current_focus = 0;
  std::optional<Id> restore_focus;
  Id draft_focus = 0;
  Id credential_focus = 0;
  Id editor_capture = 0;
  Rect login_box{}, password_box{};
  void changed(WindowChange change) override {
    if (change == WindowChange::appearance) {
      auto tokens = *theme.snapshot();
      tokens.reduced_motion = kit::system_reduced_motion();
      motion.state = tokens.reduced_motion ? kit::Check::on : kit::Check::off;
      theme.set(tokens);
    }
    if (change == WindowChange::deactivated) {
      editor_capture = 0;
      draft_focus = 0;
      channel.dragging = thread.dragging = false;
      channel.draft.focus(false);
      thread.draft.focus(false);
      overlays.deactivate();
    }
  }
  std::unique_ptr<kit::TextDropTarget> drops;
  Pane* destination(float x, float y) {
    if (overlays.top())
      return nullptr;
    for (auto p : {&channel, &thread})
      if (p->composer.contains(x, y) && !p->draft.model().composition())
        return p;
    return nullptr;
  }
  void opened(DesktopWindow& window) override {
    desktop = window;
    drops = std::make_unique<kit::TextDropTarget>(
        desktop.native_handle(),
        [this](float x, float y) {
          return destination(x, y) != nullptr;
        },
        [this](float x, float y, std::string text, kit::Input::Drop) {
          auto p = destination(x, y);
          if (!p)
            return false;
          const auto inner = kit::Input::editor_content(p->composer);
          auto byte = p->draft.hit_test(x - inner.x, y - inner.y);
          p->draft.select({byte, byte});
          p->draft.commit(std::move(text));
          redraw();
          return true;
        });
  }
  void drawn(DrawOutcome outcome) override {
    if (outcome.attempts && !overlays.top())
      restore_focus.reset();
    if (acceptance && outcome.attempts && desktop.valid())
      acceptance->frame(static_cast<HWND>(desktop.native_handle()));
    if (hidden_check && !painted && outcome.attempts) {
      // Invalidating a hidden HWND does not enqueue the next visible paint.
      if (native_frame < gallery_ui::last_frame &&
          !PostMessageW(static_cast<HWND>(desktop.native_handle()), WM_PAINT, 0, 0)) {
        desktop.close();
        return;
      }
      if (native_frame++ == 0) {
        menu_selected(gallery_ui::settings);
        return;
      }
      if (native_frame == 2) {
        event({Kind::activate}, gallery_ui::theme_button);
        event({Kind::activate}, gallery_ui::close_button);
        event({Kind::input, 0, 0, "@"}, gallery_ui::channel_input);
        event({Kind::wheel, 0, 1}, gallery_ui::thread_message);
        redraw();
        return;
      }
      if (native_frame == 3) {
        event({Kind::activate}, gallery_ui::suggestion);
        event({Kind::activate}, gallery_ui::send);
        menu_selected(gallery_ui::verification);
        return;
      }
      if (native_frame == 4) {
        for (unsigned code = '0'; code <= '3'; ++code) {
          Event key{Kind::key_down};
          key.code = code;
          intercept_key(key);
        }
        redraw();
        return;
      }
      if (native_frame == gallery_ui::control_layer) {
        menu_selected(gallery_ui::preview);
        return;
      }
      if (native_frame == gallery_ui::last_frame && overlays.top() == gallery_ui::preview) {
        event({Kind::activate}, gallery_ui::close_button);
        redraw();
        return;
      }
      if (!thread.list.scrolled_up() || channel.posts != std::vector<std::string>{"@Mira "} || overlays.top() ||
          otp.value() != "0123") {
        desktop.close();
        return;
      }
      painted = true;
      desktop.close();
    }
  }
  bool animating() const override { return !notifications.mounted().empty(); }
  void redraw() {
    if (desktop.valid())
      desktop.schedule_frame({FrameSource::application, true});
  }
  kit::Checkbox dark{kit::Check::on};
  kit::Checkbox motion;
  kit::OtpInput otp{4};
  kit::ToastManager notifications;
  std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
  explicit Gallery(App& app) : theme(kit::init(app).theme) {
    theme.set(kit::ThemeMode::dark);
    if (kit::system_reduced_motion()) {
      motion.state = kit::Check::on;
      auto tokens = *theme.snapshot();
      tokens.reduced_motion = true;
      theme.set(tokens);
    }
  }
  std::vector<MenuItem> menu() const override {
    return {{gallery_ui::settings, "Settings"},
            {gallery_ui::verification, "Verification code"},
            {gallery_ui::sign_in, "Offline sign-in example"},
            {gallery_ui::preview, "Image preview"}};
  }
  void menu_selected(unsigned id) override {
    if (overlays.top())
      return;
    overlays.focus(current_focus, true);
    if (id == gallery_ui::settings)
      overlays.open({gallery_ui::settings,
                     kit::Layer::dialog,
                     {gallery_ui::theme_button, gallery_ui::motion_button, gallery_ui::close_button}});
    if (id == gallery_ui::sign_in)
      overlays.open({gallery_ui::sign_in,
                     kit::Layer::dialog,
                     {gallery_ui::login, gallery_ui::password, gallery_ui::close_button}});
    if (id == gallery_ui::preview) {
      if (!preview)
        preview = kit::icon(
            R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 320 180">
              <rect width="320" height="180" fill="#143350"/>
              <circle cx="225" cy="56" r="32" fill="#ffc478"/>
              <path d="M0 150L94 41L220 180H0Z" fill="#28748c"/>
              <path d="M80 180L186 87L238 132L290 91L320 118V180Z" fill="#48b5ad"/>
            </svg>)svg",
            gallery_ui::image_width,
            gallery_ui::image_height);
      if (preview)
        overlays.open({gallery_ui::preview, kit::Layer::dialog, {gallery_ui::close_button}});
    }
    if (id == gallery_ui::verification) {
      otp.set("");
      overlays.open({gallery_ui::verification, kit::Layer::dialog, {gallery_ui::otp, gallery_ui::close_button}});
    }
    if (overlays.top())
      restore_focus = current_focus;
    redraw();
  }
  void closed() override {
    drops.reset();
    overlays.deactivate();
  }
  bool intercept_key(const Event& e) override {
    if (!kit::is_binding_key(e))
      return false;
    if (!overlays.top()) {
      auto& p = current_focus >= gallery_ui::thread_base ? thread : channel;
      const bool editing = current_focus == 1000001 || current_focus == 2000001;
      if (editing && p.suggest() && !p.draft.model().composition()) {
        if (e.keyboard_click() && e.code == gallery_ui::enter) {
          if (!e.repeat)
            p.draft.commit("Mira ");
          redraw();
          return true;
        }
        if (e.code == gallery_ui::escape) {
          p.completion_dismissed = true;
          redraw();
          return true;
        }
      }
      if (e.control && e.code == 'C' && current_focus % gallery_ui::channel_base > gallery_ui::message_base &&
          desktop.valid()) {
        auto text = p.copy(e.shift);
        if (!text.empty())
          desktop.clipboard(ClipboardData{std::move(text)});
        return true;
      }
      if (editing && e.control && desktop.valid() && !p.draft.model().composition()) {
        if (e.code == 'C' || e.code == 'X') {
          auto value = p.draft.model().selected_text();
          if (!value.empty()) {
            const bool sample = value == "kit-check";
            desktop.clipboard(ClipboardData{std::move(value)});
            if (acceptance)
              acceptance->copied(sample);
            if (e.code == 'X') {
              p.draft.commit("");
              redraw();
            }
          }
          return true;
        }
        if (e.code == 'V') {
          auto value = desktop.clipboard(false).text;
          if (!value.empty()) {
            const bool sample = value == "kit-check";
            p.draft.commit(std::move(value));
            if (acceptance)
              acceptance->pasted(sample && p.draft.model().text() == "kit-check");
            redraw();
          }
          return true;
        }
      }
      if (editing && p.draft.handle(e)) {
        redraw();
        return true;
      }
      return false;
    }
    if (overlays.top() == gallery_ui::sign_in &&
        (overlays.focus() == gallery_ui::login || overlays.focus() == gallery_ui::password)) {
      auto& input = overlays.focus() == gallery_ui::login ? login : password;
      if (input.handle(e)) {
        redraw();
        return true;
      }
      if (e.code != gallery_ui::tab && e.code != gallery_ui::escape && e.code != gallery_ui::enter)
        return false;
    }
    if (overlays.top() == gallery_ui::verification && e.control && e.code == 'V' && desktop.valid()) {
      auto value = desktop.clipboard(false).text;
      if (otp.edit(value) == kit::OtpInput::Event::complete) {
        overlays.escape();
        notifications.push({1, "Code entered", kit::Time{gallery_ui::toast_ms}});
        last = std::chrono::steady_clock::now();
      }
      redraw();
      return true;
    }
    if (e.code == gallery_ui::escape)
      overlays.escape();
    else if (e.code == gallery_ui::tab)
      overlays.tab(e.shift);
    else if (e.keyboard_click()) {
      if (!e.repeat)
        event({Kind::activate}, overlays.focus());
    } else if (overlays.top() == gallery_ui::verification && otp.navigate(e.code)) {
      redraw();
      return true;
    } else if (overlays.top() == gallery_ui::verification &&
               (e.code == gallery_ui::backspace || e.code == gallery_ui::del))
      otp.edit(e.code == gallery_ui::backspace ? "backspace" : "delete");
    else if (overlays.top() == gallery_ui::verification && e.code >= '0' && e.code <= '9') {
      if (otp.edit(std::string(1, static_cast<char>(e.code))) == kit::OtpInput::Event::complete) {
        overlays.escape();
        notifications.push({1, "Code entered", kit::Time{gallery_ui::toast_ms}});
        last = std::chrono::steady_clock::now();
      }
    }
    redraw();
    return true;
  }
  std::string title() const override { return "GPUI Kit   /   Conversation"; }
  Scene render(float w, float h, Id focus) override {
    if (!overlays.top() && restore_focus)
      focus = *restore_focus;
    current_focus = focus;
    const auto active = overlays.top() ? Id{} : focus;
    const auto credential = overlays.top() == gallery_ui::sign_in ? overlays.focus() : 0;
    if (editor_capture != credential && editor_capture != active)
      editor_capture = 0;
    if (credential_focus != credential) {
      login.focus(credential == gallery_ui::login);
      password.focus(credential == gallery_ui::password);
      credential_focus = credential;
    }
    if (draft_focus != active) {
      channel.draft.focus(active == gallery_ui::channel_input);
      thread.draft.focus(active == gallery_ui::thread_input);
      draft_focus = active;
    }
    auto t = theme.snapshot();
    Layout root;
    root.display = Display::row;
    root.gap = 2;
    for (int i = 0; i < 2; ++i) {
      Layout pane;
      pane.style = {0, h, 1};
      pane.element = Element{Id(i + 1), {}, "", Role::group, t->background};
      pane.element->radius = 0;
      root.children.push_back(pane);
    }
    auto scene = layout.compose(root, std::max(gallery_ui::minimum_pane_width, w), h);
    if (overlays.top())
      scene.focus_on_commit(overlays.focus());
    else if (restore_focus)
      scene.focus_on_commit(*restore_focus);
    title_bar.bounds = {0, 0, w, gallery_ui::title_height};
    title_bar.children.clear();
    for (int i = 0; i < 2; ++i) {
      auto& p = i ? thread : channel;
      auto box = root.children[i].bounds;
      Id base = i ? gallery_ui::thread_base : gallery_ui::channel_base;
      auto x = box.x + gallery_ui::pane_padding, width = std::max(1.f, box.w - gallery_ui::pane_inset);
      const auto draft_width = std::max(1.f, width - 72);
      auto edit =
          p.draft.present(base + 1, std::max(1.f, draft_width - gallery_ui::field_inset), gallery_ui::draft_limit);
      edit.bounds.w = draft_width;
      edit.bounds.h = std::max(gallery_ui::draft_minimum, edit.bounds.h);
      edit.bounds.x = x;
      edit.bounds.y = h - edit.bounds.h - gallery_ui::pane_padding;
      edit.color = t->surface;
      edit.foreground = t->foreground;
      edit.accessibleName = i ? "Thread draft" : "Channel draft";
      p.composer = edit.bounds;
      auto bottom = edit.bounds.y - gallery_ui::pane_padding;
      Element header{base + 4,
                     {x, gallery_ui::header_top, width, gallery_ui::button_height},
                     i ? "Thread" : "# Engineering",
                     Role::heading,
                     t->surface};
      header.foreground = t->accent;
      header.radius = 0;
      header.bold = true;
      scene.add(header);
      p.viewport = {x, gallery_ui::messages_top, width, std::max(0.f, bottom - gallery_ui::messages_top)};
      p.list.resize(p.viewport.h);
      auto revision =
          uint64_t(std::bit_cast<uint32_t>(width)) << gallery_ui::width_bits | std::bit_cast<uint32_t>(t->font_size);
      // Always measure visible rows. Only prefetch on a changed viewport.
      const bool prefetch =
          p.measured_offset != p.list.offset() || p.last_width != width || p.last_font != t->font_size;
      p.measured = p.list.measure(
          revision,
          p.list.size(),
          [&](Id key) {
            return double(std::max(Pane::row_minimum(key),
                                   p.prepare(key, width, t->font_size).layout->bounds().h + gallery_ui::row_inset));
          },
          prefetch ? 1 : 0);
      p.measured_offset = p.list.offset();
      p.mounted.clear();
      p.list.present(scene,
                     p.viewport,
                     {[&](kit::Row row, Rect bounds) {
                        auto prepared = p.prepare(row.key, width, t->font_size);
                        bounds.h -= 4;
                        auto e = *prepared.presentation;
                        e.id = base + gallery_ui::message_base + row.key;
                        e.bounds = bounds;
                        prepared.box = bounds;
                        p.mounted.emplace(row.key, std::move(prepared));
                        e.role = Role::row;
                        e.radius = 0;
                        e.selected = p.selected == row.key;
                        e.color = *e.selected ? t->selection : t->surface;
                        e.foreground = t->foreground;
                        return e;
                      },
                      base + gallery_ui::scrollbar,
                      base + gallery_ui::jump_button},
                     0);
      p.retire_rows(prefetch);
      if (p.start && p.finish) {
        auto a = *p.start, b = *p.finish;
        if (a.key > b.key || (a.key == b.key && a.byte > b.byte))
          std::swap(a, b);
        Id marker = base + gallery_ui::marker_base;
        for (auto& [key, row] : p.mounted)
          if (key >= a.key && key <= b.key) {
            auto first = key == a.key ? a.byte : 0, lastByte = key == b.key ? b.byte : row.doc->display.size();
            if (first == lastByte)
              continue;
            for (auto rect : row.layout->selection(first, lastByte)) {
              rect.x += row.box.x;
              rect.y += row.box.y;
              Element overlay{marker++, rect, "", Role::label, t->accent, 0, gallery_ui::highlight_alpha};
              overlay.clip = p.viewport;
              overlay.hitTest = overlay.tabStop = false;
              scene.add(std::move(overlay));
            }
          }
      }
      p.draft.paint_editor(scene, std::move(edit), base + gallery_ui::editor_base);
      scene.add(kit::Button{base + 2, "Send", p.draft.model().text().empty()}.present(
          {x + width - gallery_ui::send_width, p.composer.y, gallery_ui::send_width, gallery_ui::send_height},
          *t,
          focus == base + 2));
      if (p.suggest())
        scene.defer(kit::Button{base + 3, "@Mira"}.present(
                        {x, bottom - gallery_ui::suggestion_offset, width, gallery_ui::button_height}, *t),
                    1);
    }
    auto now = std::chrono::steady_clock::now();
    notifications.advance(std::chrono::duration_cast<kit::Time>(now - last), t->reduced_motion);
    last = now;
    notifications.paint(scene, gallery_ui::toast_base, {0, 0, w, h}, *t);
    if (auto modal = overlays.top()) {
      for (auto& node : scene.nodes)
        node.tabStop = node.hitTest = false;
      auto width = std::min(gallery_ui::dialog_width, w), x = (w - width) / 2,
           y = std::max(0.f, (h - gallery_ui::dialog_height) / 2);
      Element backdrop{gallery_ui::backdrop, {0, 0, w, h}, "", Role::group, 0x000000, 0, gallery_ui::shade_alpha};
      backdrop.radius = 0;
      scene.defer(std::move(backdrop), 3);
      if (modal == gallery_ui::preview) {
        const auto scale = std::max(0.f, std::min((w - 32) / 640, (h - 80) / 360));
        const auto pw = 640 * scale, ph = 360 * scale;
        Element image{gallery_ui::preview,
                      {(w - pw) / 2, gallery_ui::preview_top + (h - gallery_ui::preview_top - ph) / 2, pw, ph},
                      "",
                      Role::image};
        image.accessibleName = "Mountain landscape";
        image.image = preview;
        image.tabStop = false;
        scene.defer(std::move(image), 4);
        Rect close{std::max(0.f, w - gallery_ui::close_inset),
                   4,
                   std::min(gallery_ui::close_width, w),
                   gallery_ui::button_height};
        // Keep the toolbar inside the client area so Win32 does not treat
        // a press on Close as a caption drag or a window close request.
        title_bar.children.emplace_back(close, WindowControl::client);
        scene.defer(kit::Button{gallery_ui::close_button, "Close"}.present(close, *t, true), gallery_ui::control_layer);
        return scene;
      }
      scene.defer({modal, {x, y, width, gallery_ui::dialog_height}, "", Role::group, t->surface}, 4);
      auto add = [&](Id id, float offset, std::string label, Role role, std::optional<bool> checked = {}) {
        auto item = kit::Button{id, std::move(label)}.present({x + gallery_ui::padding,
                                                               y + offset,
                                                               std::max(1.f, width - gallery_ui::field_inset),
                                                               gallery_ui::field_height},
                                                              *t,
                                                              overlays.focus() == id);
        item.role = role;
        item.checked = checked;
        item.tabStop = role != Role::heading;
        scene.defer(std::move(item), gallery_ui::control_layer);
      };
      add(gallery_ui::heading,
          gallery_ui::heading_top,
          modal == gallery_ui::settings  ? "Settings"
          : modal == gallery_ui::sign_in ? "Offline sign-in example"
                                         : "Enter four digits",
          Role::heading);
      if (modal == gallery_ui::settings) {
        add(gallery_ui::theme_button,
            gallery_ui::first_row,
            dark.state == kit::Check::on ? "Dark theme   On" : "Dark theme   Off",
            Role::toggleSwitch,
            dark.state == kit::Check::on);
        add(gallery_ui::motion_button,
            gallery_ui::second_row,
            t->reduced_motion ? "Reduced motion   On" : "Reduced motion   Off",
            Role::checkBox,
            t->reduced_motion);
      } else if (modal == gallery_ui::sign_in) {
        for (auto key : {41u, 42u}) {
          auto& field = key == gallery_ui::login ? login : password;
          auto item = field.present(key, width - gallery_ui::field_inset, gallery_ui::field_height);
          item.bounds = {x + gallery_ui::padding,
                         y + (key == gallery_ui::login ? gallery_ui::login_top : gallery_ui::password_top),
                         width - gallery_ui::field_inset,
                         gallery_ui::field_height};
          (key == gallery_ui::login ? login_box : password_box) = item.bounds;
          item.accessibleName = key == gallery_ui::login ? "Login" : "Password";
          item.foreground = t->foreground;
          item.color = t->background;
          if (key == gallery_ui::password)
            item.role = Role::button;
          if (overlays.focus() == key) {
            item.borderColor = t->accent;
            item.borderWidth = 2;
          }
          Scene contents;
          field.paint_editor(contents, std::move(item), key * gallery_ui::editor_base);
          for (auto& node : contents.nodes)
            scene.defer(std::move(node), gallery_ui::control_layer);
        }
      } else {
        otp.paint(scene,
                  gallery_ui::otp,
                  {x + gallery_ui::padding,
                   y + gallery_ui::otp_top,
                   width - gallery_ui::field_inset,
                   gallery_ui::field_height},
                  *t,
                  overlays.focus() == gallery_ui::otp);
      }
      add(gallery_ui::close_button, gallery_ui::close_top, "Close", Role::button);
    }
    return scene;
  }
  bool editor_pointer(const Event& e, Id id, kit::Input& field, Rect box) {
    if (e.kind == Kind::down)
      editor_capture = id;
    else if (e.kind == Kind::up || e.kind == Kind::cancel)
      editor_capture = 0;
    else if (e.kind != Kind::move)
      return false;
    const auto inner = kit::Input::editor_content(box);
    field.pointer(e.kind, e.x - inner.x, e.y - inner.y, e.shift);
    return true;
  }
  void event(const Event& e, Id id) override {
    if (editor_capture && (e.kind == Kind::move || e.kind == Kind::up || e.kind == Kind::cancel))
      id = editor_capture;
    if (overlays.top()) {
      if (overlays.top() == gallery_ui::sign_in) {
        if (id == gallery_ui::login || id == gallery_ui::password) {
          auto& field = id == gallery_ui::login ? login : password;
          if (e.kind == Kind::down)
            overlays.focus(id, false);
          if (!editor_pointer(e, id, field, id == gallery_ui::login ? login_box : password_box)) {
            overlays.focus(id, e.kind == Kind::activate);
            if (e.kind == Kind::input || e.kind == Kind::backspace || e.kind == Kind::replace_text)
              field.handle(e);
          }
          return;
        }
      }
      if (!kit::is_direct_activation(e))
        return;
      if (id == gallery_ui::close_button || id == gallery_ui::backdrop) {
        overlays.escape();
        return;
      }
      if (!overlays.focus(id, e.kind == Kind::activate))
        return;
      if (id == gallery_ui::theme_button) {
        dark.handle(e);
        theme.set(dark.state == kit::Check::on ? kit::ThemeMode::dark : kit::ThemeMode::light);
      }
      if (id == gallery_ui::motion_button)
        motion.handle(e);
      auto tokens = *theme.snapshot();
      tokens.reduced_motion = motion.state == kit::Check::on;
      theme.set(tokens);
      return;
    }
    auto& p = id == 2 || id >= gallery_ui::thread_base ? thread : channel;
    const bool draft = id == gallery_ui::channel_input || id == gallery_ui::thread_input;
    if (e.kind == Kind::wheel) {
      const double delta = -e.y * 100.;
      p.list.wheel(draft ? p.draft.wheel(delta) : delta);
      return;
    }
    auto local = id % gallery_ui::channel_base;
    if (e.kind == Kind::down && e.control && local > gallery_ui::message_base && desktop.valid()) {
      auto text = p.copy(false);
      if (!text.empty()) {
        p.dragging = false;
        kit::drag_text(desktop.native_handle(), text, false);
        return;
      }
    }
    if (e.kind == Kind::mouse_release && e.code == VK_RBUTTON && local > gallery_ui::message_base && desktop.valid()) {
      kit::NativeMenu menu;
      auto owner = std::make_shared<int>(0);
      auto enabled = p.start && p.finish && (p.start->key != p.finish->key || p.start->byte != p.finish->byte);
      for (unsigned command : {1u, 2u}) {
        menu.add({command, command == 1 ? "Copy" : "Copy Markdown", enabled}, owner, [&, command] {
          auto value = p.copy(command == 2);
          if (!value.empty())
            desktop.clipboard(ClipboardData{std::move(value)});
        });
      }
      POINT at{};
      if (GetCursorPos(&at))
        menu.popup(desktop.native_handle(), at.x, at.y);
      return;
    }
    if (e.kind == Kind::cancel) {
      editor_capture = 0;
      channel.draft.pointer(Kind::cancel, 0, 0);
      thread.draft.pointer(Kind::cancel, 0, 0);
      channel.dragging = thread.dragging = false;
      return;
    }
    if ((e.kind == Kind::down && local > gallery_ui::message_base) ||
        ((e.kind == Kind::move || e.kind == Kind::up) && p.dragging))
      p.pointer(e);
    if (draft) {
      if (editor_pointer(e, id, p.draft, p.composer))
        return;
      p.completion_dismissed = false;
      p.draft.handle(e);
      return;
    }
    if (!kit::is_activation(e))
      return;
    if (local == 2 && id > 2)
      p.send();
    if (local == 3)
      p.draft.commit("Mira ");
    if (local > gallery_ui::message_base) {
      p.selected = local - gallery_ui::message_base;
      if (e.kind == Kind::up && p.start && p.finish && p.start->key == p.finish->key &&
          p.start->byte == p.finish->byte && p.mounted.contains(p.selected)) {
        auto& row = p.mounted.at(p.selected);
        for (auto& node : row.doc->nodes)
          if (node.kind == kit::NodeKind::link)
            for (auto box : row.layout->selection(node.display.first, node.display.last))
              if (box.contains(e.x - row.box.x, e.y - row.box.y)) {
                notifications.push({2,
                                    node.target == "app:notes" ? "Layout review at 14:00" : "Offline link",
                                    kit::Time{gallery_ui::toast_ms}});
                last = std::chrono::steady_clock::now();
                redraw();
                return;
              }
      }
    }
  }
};
}  // namespace
