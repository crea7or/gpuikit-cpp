#pragma once
#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>
#include <chrono>
namespace settings_gallery {
using namespace gpui_kit;
constexpr int width = 680, height = 610;
constexpr float inset = 32, row = 36, step = 56, start = 228, editor_width = 220;
constexpr Id steps = 10, mode = 20, stars = 30, check_id = 40, switch_id = 50, slider_id = 60, otp_id = 70,
             save_id = 80, amount_id = 100, color_id = 200;
constexpr size_t digits = 4;
constexpr double initial = 60, maximum = 100;
struct Story final : gpui::View {
  Theme theme;
  ThemeRegistry registry;
  std::unique_ptr<gpui::TextSystem> system = gpui::windows_text();
  NumberInput amount{*system, editor_width};
  ColorPicker color{*system};
  Stepper stages;
  RadioGroup modes;
  Rating rating;
  Checkbox alerts;
  Switch updates;
  SliderState slider{Slider(0, maximum, 1), initial, {}};
  OtpInput otp{digits};
  DropdownButton save;
  gpui::DesktopWindow desktop;
  Id focused = 0;
  bool check = false, painted = false;
  Rect number_area{}, slider_area{};
  std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
  Story() {
    auto tokens = *theme.snapshot();
    tokens.reduced_motion = system_reduced_motion();
    theme.set(tokens);
    stages.items = {{"Profile"}, {"Preferences"}, {"Review"}};
    stages.selected = 1;
    modes.options.reset({{mode + 1, "Light"}, {mode + 2, "Dark"}});
    modes.options.accept();
    modes.options.changed = [this](Id id, bool) {
      registry.apply(theme, id == mode + 1 ? "light" : "dark");
    };
    amount.style.accessible_name = "Daily limit";
    amount.step = {1, 0, maximum};
    amount.editor.commit("12");
    color.options.style.accessible_name = "Accent color";
    color.options.anchor = Corner::bottom_left;
    color.set_value(Hsla::parse("#146758"));
    color.options.changed = [this](Hsla next) {
      auto snapshot = *theme.snapshot();
      snapshot.accent = next.rgb();
      theme.set(snapshot);
    };
    save.action.button = {save_id, "Save preferences"};
    save.action.variant = ButtonVariant::primary;
    save.menu.reset({{save_id + 2, "Save draft"}, {save_id + 3, "Publish"}});
    save.action.clicked = [this] {
      save.action.button.label = "Saved";
    };
    save.selected = [this](Id id) {
      save.action.button.label = id == save_id + 2 ? "Draft saved" : "Published";
    };
    rating.value = digits;
  }
  std::string title() const override { return "GPUI Kit  /  Preferences"; }
  std::pair<int, int> initial_size() const override { return {width, height}; }
  void opened(gpui::DesktopWindow& window) override { desktop = window; }
  void drawn(gpui::DrawOutcome frame) override {
    if (check && frame.attempts) {
      painted = true;
      desktop.close();
    }
  }
  bool animating() const override {
    return !check && updates.position != (updates.value.state == Check::on ? 1.f : 0.f);
  }
  void redraw() {
    if (desktop.valid())
      desktop.schedule_frame({gpui::FrameSource::application, true});
  }
  bool route(const gpui::Event& e, Id id) {
    using gpui::Kind;
    if (slider.captured)
      return slider.handle(e, slider_area);
    if (color.expanded() || id == color_id)
      return color.handle(e, color_id, id);
    if (save.menu.expanded() || (id >= save_id && id < amount_id))
      return save.handle(e, id);
    if (id >= amount_id)
      return amount.handle(e, amount_id, id, number_area);
    if (id >= otp_id) {
      if (e.kind == Kind::input)
        return otp.edit(e.text) != OtpInput::Event::ignored;
      if (e.kind == Kind::backspace)
        return otp.edit("backspace") != OtpInput::Event::ignored;
      return is_binding_key(e) && otp.navigate(e.code);
    }
    if (id >= slider_id)
      return slider.handle(e, slider_area);
    if (id >= switch_id)
      return updates.handle(e);
    if (id >= check_id)
      return alerts.handle(e);
    if (id >= stars)
      return rating.handle(e, stars, id);
    if (id >= mode)
      return modes.handle(e, id);
    return stages.handle(e, steps, id);
  }
  bool intercept_key(const gpui::Event& e) override {
    if (!route(e, focused))
      return false;
    redraw();
    return true;
  }
  void event(const gpui::Event& e, Id id) override {
    if (route(e, id))
      redraw();
  }
  gpui::Scene render(float w, float h, Id focus) override {
    focused = focus;
    const auto now = std::chrono::steady_clock::now();
    const auto dt = std::chrono::duration_cast<Time>(now - last);
    last = now;
    auto tokens = theme.snapshot();
    const auto& t = *tokens;
    gpui::Scene scene;
    const Rect viewport{0, 0, w, h};
    gpui::Element bg{1, viewport, "", gpui::Role::group, t.background, 0};
    bg.tabStop = bg.hitTest = false;
    scene.add(std::move(bg));
    float y = inset;
    stages.paint(scene, steps, {inset, y, w - 2 * inset, row}, t, "Setup");
    Id caption = 2;
    const auto field = [&](std::string text) {
      y += step;
      Label label;
      label.text = std::move(text);
      scene.add(label.present(caption++, {inset, y, start - inset, row}, t));
      return Rect{start, y, std::max(0.f, w - start - inset), row};
    };
    modes.paint(scene, mode, field("Appearance"), t, "Appearance");
    rating.paint(scene, stars, field("Rating"), t);
    auto notification = field("Notifications");
    notification.w /= 2;
    auto item = alerts.present(check_id, "Email alerts", notification);
    item.color = t.surface;
    item.foreground = t.foreground;
    scene.add(std::move(item));
    notification.x += notification.w;
    updates.paint_labeled(scene, switch_id, notification, "Updates", t, dt);
    slider_area = field("Volume");
    slider.paint(scene, slider_id, slider_area, t, "Volume");
    number_area = field("Daily limit");
    amount.paint(scene, amount_id, number_area, t, focus == amount_id);
    const auto trigger = field("Accent color");
    otp.paint(scene, otp_id, field("Verification"), t, focus == otp_id);
    save.paint(scene, {start, y + step, editor_width, row}, viewport, t);
    color.paint(scene, color_id, trigger, viewport, t, focus);
    return scene;
  }
};
}  // namespace settings_gallery
