#pragma once
#include <gpui/desktop.h>
#include <gpui/frame.h>
#include <gpui_kit/kit.h>
#include <chrono>

namespace display_gallery {
using namespace gpui_kit;
constexpr auto width = 720, height = 480;
constexpr float inset = 32, row = 40, step = 56, wide = 240, short_side = 80;
constexpr size_t initial = 8, page_count = 240;
constexpr Id page_id = 100;
constexpr Id people_id = 5;
constexpr Id tag_id = 9;
constexpr Id badge_id = 10;
constexpr Id divider_id = 11;
constexpr Id circle_id = 14;
constexpr Id progress_id = 15;
constexpr Id fill_id = 16;
constexpr Id spinner_id = 17;
constexpr Id skeleton_id = 18;
constexpr Id shimmer_id = 19;
constexpr Id marker_id = 20;
struct Story final : gpui::View {
  Theme theme;
  PaginationBar bar;
  size_t page = initial;
  gpui::DesktopWindow desktop;
  bool check = false, painted = false;
  std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
  std::string title() const override { return "GPUI Kit  /  Results and loading"; }
  std::pair<int, int> initial_size() const override { return {width, height}; }
  void opened(gpui::DesktopWindow& window) override { desktop = window; }
  bool animating() const override { return !check && !theme.snapshot()->reduced_motion; }
  void drawn(gpui::DrawOutcome frame) override {
    if (check && frame.attempts) {
      painted = true;
      desktop.close();
    }
  }
  bool route(const gpui::Event& e, Id target) {
    Pagination model(page, page_count);
    model.on_change([this](size_t next) {
      page = next;
    });
    if (!bar.handle(e, target, model))
      return false;
    if (desktop.valid())
      desktop.schedule_frame({gpui::FrameSource::application, true});
    return true;
  }
  bool intercept_key(const gpui::Event& e) override { return bar.expanded() && route(e, 0); }
  void event(const gpui::Event& e, Id id) override { route(e, id); }
  gpui::Scene render(float w, float h, Id) override {
    const auto t = theme.snapshot();
    const auto elapsed = std::chrono::duration_cast<Time>(std::chrono::steady_clock::now() - start);
    const auto right = w - inset, span = std::max(0.f, right - inset);
    gpui::Scene scene;
    gpui::Element background{1, {0, 0, w, h}, "", gpui::Role::group, t->background, 0};
    background.tabStop = background.hitTest = false;
    scene.add(std::move(background));
    Label title;
    title.text = "Search results";
    title.secondary = "Page " + std::to_string(page);
    title.highlight = "Search";
    scene.add(title.present(2, {inset, inset, wide, row}, *t));
    scene.add(Kbd{Kbd::format("ctrl-k")}.present(3, {right - short_side, inset, short_side, row}, *t));
    Icon icon_view;
    icon_view.name = "search";
    scene.add(icon_view.present(4, {right - short_side - step, inset, inset, inset}, *t));
    float y = inset + step;
    AvatarGroup people;
    people.ellipsis = true;
    for (auto name : {"Alex Reed", "Élodie", "Jin Lee", "Liv"}) {
      Avatar person;
      person.name = name;
      people.avatars.push_back(person);
    }
    people.paint(scene, people_id, {inset, y, row, row}, *t);
    Tag status;
    status.text = "Reviewed";
    status.pill = true;
    status.variant = TagVariant::success;
    scene.add(status.present(tag_id, {inset + wide, y, short_side + inset, row}, *t));
    Badge badge;
    badge.count = page_count;
    scene.add(*badge.present(badge_id, {right - step, y, step, row}, *t));
    y += step;
    Separator divider;
    divider.label = "Import status";
    divider.dashed = true;
    divider.paint(scene, divider_id, {inset, y, span, row}, *t);
    y += step;
    const auto done = float(page) * 100.f / float(page_count);
    ProgressCircle circle;
    circle.percent = done;
    circle.label = "Page progress";
    scene.add(circle.present(circle_id, {inset, y, row, row}, *t));
    Progress{done, "Imported"}.paint(
        scene, progress_id, fill_id, {inset + step, y + inset / 2, std::max(0.f, span - 2 * step), inset / 4}, *t);
    scene.add(Spinner{}.present(spinner_id, {right - inset, y, inset, inset}, *t, elapsed));
    y += step;
    scene.add(Skeleton{}.present(skeleton_id, {inset, y, wide, inset}, *t, elapsed));
    scene.add(ShimmerText{"Loading previews", {}}.present(shimmer_id, {right - wide, y, wide, row}, *t, elapsed));
    y += step;
    Marker marker;
    marker.text = "Checking updates";
    marker.variant = Marker::Variant::separator;
    marker.loading = Marker::Loading::spinner;
    marker.paint(scene, marker_id, {inset, y, span, row}, *t, elapsed);
    y += step;
    bar.paint(scene, Pagination(page, page_count), page_id, {inset, y, span, row}, {0, 0, w, h}, *t);
    return scene;
  }
};
}  // namespace display_gallery
