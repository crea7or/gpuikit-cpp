#include <span>
#include "display_gallery.h"
#include "settings_gallery.h"
#include "composition_gallery.h"
#include "overlay_gallery.h"
#include "data_gallery.h"
#include "date_gallery.h"
#include "editing_gallery.h"
#include "dock_gallery.h"
#include "chart_gallery.h"
#include "gallery_view.h"

namespace gallery_check {
inline constexpr auto close_x = 940;
inline constexpr auto caption_x = 200;
inline constexpr auto title_y = 20;
inline constexpr auto width = 980;
inline constexpr auto height = 560;
inline constexpr auto layout_width = 469;
inline constexpr auto last_key = 149;
inline constexpr auto narrow_width = 600;
inline constexpr auto narrow_height = 400;
inline constexpr auto min_nodes = 10;
inline constexpr auto extra_lines = 24;
inline constexpr auto wheel_fraction = .25f;
inline constexpr auto compact_width = 640;
inline constexpr auto compact_height = 480;
inline constexpr auto wheel_pixels = 25;
inline constexpr auto large_wheel = 10;
}  // namespace gallery_check
static int fail(int line) {
  std::cerr << "Gallery check failed at line " << line << '\n';
  return 1;
}
static bool check_editor_events(Gallery& view) {
  gpui::Window window;
  const auto draw = [&] {
    window.commit(view.render(gallery_check::width, gallery_check::height, window.focus));
  };
  window.focus = gallery_ui::thread_input;
  view.channel.draft.commit("drag to select");
  draw();
  const auto box = view.channel.composer;
  const auto x = box.x + gallery_ui::padding, y = box.y + gallery_ui::vertical_padding + 1;
  view.event({Kind::down, x, y}, gallery_ui::channel_input);
  window.focus = gallery_ui::channel_input;
  draw();
  // A captured drag can leave the field before release.
  view.event({Kind::move, x + gallery_check::wheel_pixels, y}, 0);
  view.event({Kind::up, x + gallery_check::wheel_pixels, y}, 0);
  if (view.channel.draft.model().selected_text().empty())
    return false;
  view.menu_selected(gallery_ui::sign_in);
  for (const auto id : {gallery_ui::login, gallery_ui::password}) {
    auto& field = id == gallery_ui::login ? view.login : view.password;
    field.commit("test value");
    draw();
    const auto item = std::ranges::find(window.scene.nodes, id, &Element::id);
    if (item == window.scene.nodes.end())
      return false;
    const auto left = item->bounds.x + gallery_ui::padding;
    const auto top = item->bounds.y + gallery_ui::vertical_padding + 1;
    view.event({Kind::down, left, top}, id);
    draw();
    view.event({Kind::up, left, top}, id);
    if (field.model().selection().first != 0)
      return false;
    view.event({Kind::down, left, top}, id);
    view.event({Kind::move, left + gallery_check::wheel_pixels, top}, 0);
    view.event({Kind::up, left + gallery_check::wheel_pixels, top}, 0);
    if (field.model().selected_text().empty())
      return false;
  }
  view.overlays.escape();
  draw();
  view.menu_selected(gallery_ui::settings);
  draw();
  for (const auto code : {gallery_ui::enter, gallery_ui::space}) {
    Event press{Kind::key_down};
    press.code = code;
    const auto before = view.theme.snapshot()->background;
    view.intercept_key(press);
    const auto after = view.theme.snapshot()->background;
    press.repeat = true;
    view.intercept_key(press);
    Event release{Kind::activate};
    release.code = code;
    release.click = KeyboardClick{code == gallery_ui::enter ? KeyboardButton::enter : KeyboardButton::space, {}};
    view.event(release, gallery_ui::theme_button);
    if (before == after || view.theme.snapshot()->background != after)
      return false;
  }
  return true;
}
int main(int argc, char** argv) try {
  const std::span arguments(argv, static_cast<size_t>(argc));
  App app;
  if (argc == 2 &&
      (std::string_view(arguments[1]) == "--charts" || std::string_view(arguments[1]) == "--charts-check")) {
    auto demo = std::make_shared<chart_gallery::Story>();
    demo->check = std::string_view(arguments[1]) == "--charts-check";
    auto result = windows(false, demo->check)->run(app, {demo}, demo->check ? Mode::warp : Mode::automatic);
    if (demo->check) {
      if (!demo->painted || !demo->route({Kind::activate}, chart_gallery::page))
        return 1;
      gpui::Window host;
      host.commit(demo->render(chart_gallery::width, chart_gallery::height, host.focus));
      for (auto& chart : demo->charts)
        if (!chart.mark_count())
          return 1;
    }
    return result;
  }
  if (argc == 2 && (std::string_view(arguments[1]) == "--dock" || std::string_view(arguments[1]) == "--dock-check")) {
    auto demo = std::make_shared<dock_gallery::Story>();
    demo->check = std::string_view(arguments[1]) == "--dock-check";
    auto other = std::make_shared<dock_gallery::Story>();
    other->check = demo->check;
    if (demo->check) {
      if (!other->dock.move(dock_gallery::source, {dock_gallery::documents, gpui_kit::DockEdge::right}))
        return 1;
      auto result = windows(false, true)->run(app, {demo, other}, Mode::warp);
      return demo->painted && other->painted && other->route({Kind::activate}, dock_gallery::load_id) &&
                     demo->dock.dump() == other->dock.dump()
                 ? result
                 : 1;
    }
    return windows(false, false)->run(app, {demo}, Mode::automatic);
  }
  if (argc == 2 &&
      (std::string_view(arguments[1]) == "--editing" || std::string_view(arguments[1]) == "--editing-check")) {
    auto demo = std::make_shared<editing_gallery::Story>();
    demo->check = std::string_view(arguments[1]) == "--editing-check";
    auto result = windows(false, demo->check)->run(app, {demo}, demo->check ? Mode::warp : Mode::automatic);
    if (demo->check) {
      gpui::Window host;
      auto draw = [&] {
        host.commit(demo->render(editing_gallery::width, editing_gallery::height, host.focus));
      };
      draw();
      if (!demo->painted || !demo->route({Kind::activate}, editing_gallery::mode_id) || !demo->diff.next_change())
        return 1;
      draw();
      if (!demo->editor.find("count") || !demo->route({Kind::input, 0, 0, "size"}, editing_gallery::editor_id))
        return 1;
      draw();
    }
    return result;
  }
  if (argc == 2 && (std::string_view(arguments[1]) == "--dates" || std::string_view(arguments[1]) == "--dates-check")) {
    auto demo = std::make_shared<date_gallery::Story>();
    demo->check = std::string_view(arguments[1]) == "--dates-check";
    auto result = windows(false, demo->check)->run(app, {demo}, demo->check ? Mode::warp : Mode::automatic);
    if (demo->check) {
      gpui::Window host;
      auto draw = [&] {
        host.commit(demo->render(date_gallery::width, date_gallery::height, host.focus));
      };
      draw();
      if (!demo->painted || !demo->range.open())
        return 1;
      auto expanded = demo->render(date_gallery::width, date_gallery::height, host.focus);
      if (std::ranges::find(expanded.nodes, date_gallery::inline_calendar, &gpui::Element::id) != expanded.nodes.end())
        return 1;
      host.commit(std::move(expanded));
      if (!demo->range.dismiss() ||
          !demo->route({Kind::activate}, date_gallery::schedule + gpui_kit::date_defaults::field_ids))
        return 1;
      draw();
    }
    return result;
  }
  if (argc == 2 && (std::string_view(arguments[1]) == "--data" || std::string_view(arguments[1]) == "--data-check")) {
    auto demo = std::make_shared<data_gallery::Story>();
    demo->check = std::string_view(arguments[1]) == "--data-check";
    auto result = windows(false, demo->check)->run(app, {demo}, demo->check ? Mode::warp : Mode::automatic);
    if (demo->check) {
      gpui::Window host;
      auto draw = [&] {
        host.commit(demo->render(data_gallery::width, data_gallery::height, host.focus));
      };
      if (!demo->painted || !demo->combo.open())
        return 1;
      draw();
      demo->combo.set_query("10000");
      draw();
      if (!demo->route({Kind::activate}, data_gallery::first_choice + data_gallery::records - 1) ||
          demo->table.cursor() != data_gallery::first_record + data_gallery::records - 1)
        return 1;
      draw();
    }
    return result;
  }
  if (argc == 2 &&
      (std::string_view(arguments[1]) == "--overlays" || std::string_view(arguments[1]) == "--overlays-check")) {
    auto demo = std::make_shared<overlay_gallery::Story>();
    demo->check = std::string_view(arguments[1]) == "--overlays-check";
    auto result = windows(false, demo->check)->run(app, {demo}, demo->check ? Mode::warp : Mode::automatic);
    if (demo->check) {
      if (!demo->painted)
        return 1;
      gpui::Window host;
      auto draw = [&] {
        host.commit(demo->render(overlay_gallery::width, overlay_gallery::height, host.focus));
      };
      draw();
      demo->run(overlay_gallery::show_sheet);
      draw();
      demo->run(overlay_gallery::ask);
      draw();
      if (!demo->route({Kind::activate}, overlay_gallery::cancel) ||
          demo->root.focus().top() != overlay_gallery::drawer)
        return 1;
      draw();
      if (!demo->route({Kind::activate}, overlay_gallery::close) || demo->root.focus().top())
        return 1;
      demo->run(overlay_gallery::notify);
      draw();
    }
    return result;
  }
  if (argc == 2 &&
      (std::string_view(arguments[1]) == "--workspace" || std::string_view(arguments[1]) == "--workspace-check")) {
    auto story = std::make_shared<composition_gallery::Story>();
    story->check = std::string_view(arguments[1]) == "--workspace-check";
    const auto result = windows(false, story->check)->run(app, {story}, story->check ? Mode::warp : Mode::automatic);
    if (story->check) {
      if (!story->painted)
        return 1;
      gpui::Window preview;
      for (auto target : {composition_gallery::details,
                          composition_gallery::summary,
                          composition_gallery::preferences,
                          composition_gallery::alerts,
                          composition_gallery::library,
                          composition_gallery::docs}) {
        if (!story->route({Kind::activate}, target))
          return 1;
        preview.commit(story->render(composition_gallery::width, composition_gallery::height, preview.focus));
      }
      if (story->nav.current() != composition_gallery::home || story->check_box.state != gpui_kit::Check::on)
        return 1;
    }
    return result;
  }
  if (argc == 2 &&
      (std::string_view(arguments[1]) == "--settings" || std::string_view(arguments[1]) == "--settings-check")) {
    auto settings = std::make_shared<settings_gallery::Story>();
    settings->check = std::string_view(arguments[1]) == "--settings-check";
    const auto result =
        windows(false, settings->check)->run(app, {settings}, settings->check ? Mode::warp : Mode::automatic);
    if (settings->check) {
      if (!settings->painted)
        return 1;
      const auto volume = settings->slider_area;
      settings->route({Kind::down, volume.x, volume.y}, settings_gallery::slider_id);
      if (!settings->slider.captured)
        return 1;
      settings->route({Kind::up, volume.right(), volume.y}, settings_gallery::color_id);
      if (settings->slider.captured || settings->color.expanded() ||
          settings->slider.first != settings_gallery::maximum)
        return 1;
    }
    return result;
  }
  if (argc == 2 &&
      (std::string_view(arguments[1]) == "--display" || std::string_view(arguments[1]) == "--display-check")) {
    auto display = std::make_shared<display_gallery::Story>();
    display->check = std::string_view(arguments[1]) == "--display-check";
    auto tokens = *display->theme.snapshot();
    tokens.reduced_motion = kit::system_reduced_motion();
    display->theme.set(tokens);
    const auto status =
        windows(false, display->check)->run(app, {display}, display->check ? Mode::warp : Mode::automatic);
    return display->check && !display->painted ? 1 : status;
  }
  auto view = std::make_shared<Gallery>(app);
  if (argc == 2 && std::string_view(arguments[1]) == "--acceptance") {
    view->acceptance.emplace();
    std::cout << "Follow the live Windows checks in docs/preview.md. Close the gallery to report.\n";
    const auto status = windows()->run(app, {view}, Mode::automatic);
    return status ? status : view->acceptance->report();
  }
  if (argc == 2 && std::string_view(arguments[1]) == "--check") {
    view->menu_selected(gallery_ui::preview);
    auto preview = view->render(gallery_check::width, gallery_check::height, 0);
    preview.prepare();
    if (preview.hit(gallery_check::close_x, gallery_check::title_y) != gallery_ui::close_button ||
        view->hit_control(gallery_check::close_x, gallery_check::title_y) != WindowControl::client ||
        view->hit_control(gallery_check::caption_x, gallery_check::title_y) != WindowControl::caption)
      return fail(__LINE__);
    view->event({Kind::up}, gallery_ui::close_button);
    if (view->overlays.top())
      return fail(__LINE__);
    auto scene = view->render(gallery_check::width, gallery_check::height, 0);
    auto again = view->render(gallery_check::width, gallery_check::height, 0);
    gpui::Window window;
    window.commit(again);
    view->drawn({{}, 1, true});
    window.focus = gallery_ui::thread_input;
    window.commit(view->render(gallery_check::width, gallery_check::height, window.focus));
    for (const auto& [id, name] :
         {std::pair{gallery_ui::channel_input, "Channel draft"}, std::pair{gallery_ui::thread_input, "Thread draft"}}) {
      const auto& nodes = window.scene.nodes;
      auto node = std::ranges::find(nodes, id, &Element::id);
      if (node == nodes.end() || node->role != Role::edit || node->accessibleName != name)
        return fail(__LINE__);
    }
    view->menu_selected(gallery_ui::settings);
    window.commit(view->render(gallery_check::width, gallery_check::height, window.focus));
    if (window.focus != gallery_ui::theme_button)
      return fail(__LINE__);
    Event tab{Kind::key_down};
    tab.code = VK_TAB;
    view->intercept_key(tab);
    window.commit(view->render(gallery_check::width, gallery_check::height, window.focus));
    if (window.focus != gallery_ui::motion_button)
      return fail(__LINE__);
    tab.code = VK_ESCAPE;
    view->intercept_key(tab);
    window.commit(view->render(gallery_check::width, gallery_check::height, window.focus));
    if (window.focus != gallery_ui::thread_input)
      return fail(__LINE__);
    if (view->channel.measured || view->thread.measured || again.nodes.size() != scene.nodes.size())
      return fail(__LINE__);
    for (const auto& row : scene.nodes) {
      if (row.role != Role::row)
        continue;
      auto match = std::ranges::find(again.nodes, row.id, &Element::id);
      if (match == again.nodes.end() || match->text != row.text || match->runs.size() != row.runs.size() ||
          match->bounds.y != row.bounds.y)
        return fail(__LINE__);
    }
    for (Id key = gallery_check::last_key; key > 0; --key)
      view->thread.prepare(key, gallery_check::layout_width, view->theme.snapshot()->font_size);
    if (view->thread.prepared.size() != gallery_ui::cache_limit || !view->thread.prepared.contains(1) ||
        view->thread.prepared.contains(gallery_check::last_key))
      return fail(__LINE__);
    view->event({Kind::wheel, 0, 1}, gallery_ui::thread_message);
    view->event({Kind::input, 0, 0, "@"}, gallery_ui::channel_input);
    auto next = view->render(gallery_check::narrow_width, gallery_check::narrow_height, gallery_ui::channel_input);
    if (scene.nodes.size() < gallery_check::min_nodes ||
        std::ranges::none_of(next.nodes,
                             [](const Element& node) {
                               return node.id == gallery_ui::suggestion && node.text == "@Mira" && node.deferredPaint;
                             }) ||
        !view->thread.list.scrolled_up() || view->channel.list.scrolled_up())
      return fail(__LINE__);
    view->event({Kind::activate}, gallery_ui::suggestion);
    view->event({Kind::activate}, gallery_ui::send);
    view->menu_selected(gallery_ui::settings);
    view->event({Kind::activate}, gallery_ui::theme_button);
    view->event({Kind::activate}, gallery_ui::motion_button);
    if (view->theme.snapshot()->reduced_motion == kit::system_reduced_motion() ||
        view->render(gallery_check::compact_width, gallery_check::compact_height, 0).nodes.back().id !=
            gallery_ui::close_button)
      return fail(__LINE__);
    view->event({Kind::activate}, gallery_ui::close_button);
    view->menu_selected(gallery_ui::verification);
    for (unsigned key = '0'; key < '4'; ++key) {
      Event e{Kind::key_down};
      e.code = key;
      view->intercept_key(e);
    }
    if (view->overlays.top() || view->notifications.visible().size() != 1)
      return fail(__LINE__);
    // Finish the modal close before routing keys to the other pane.
    window.commit(view->render(gallery_check::compact_width, gallery_check::compact_height, window.focus));
    view->drawn({{}, 1, true});
    view->thread.draft.commit(std::string(gallery_check::extra_lines, '\n') + "end");
    view->render(gallery_check::compact_width, gallery_check::compact_height, gallery_ui::thread_input);
    const auto offset = view->thread.list.offset();
    const auto inside = view->thread.draft.scroll_offset();
    view->event({Kind::wheel, 0, gallery_check::wheel_fraction}, gallery_ui::thread_input);
    view->render(gallery_check::compact_width, gallery_check::compact_height, gallery_ui::thread_input);
    if (inside < gallery_check::wheel_pixels ||
        view->thread.draft.scroll_offset() != inside - gallery_check::wheel_pixels ||
        view->thread.list.offset() != offset)
      return fail(__LINE__);
    view->event({Kind::wheel, 0, gallery_check::large_wheel}, gallery_ui::thread_input);
    if (view->thread.draft.scroll_offset() != 0 || view->thread.list.offset() >= offset)
      return fail(__LINE__);
    if (!view->intercept_key({Kind::key_down, 0, 0, {}, Pointer::mouse, 0, 0, 'A', true}) ||
        view->thread.draft.model().selected_text() != view->thread.draft.model().text())
      return fail(__LINE__);
    if (!check_editor_events(*view))
      return fail(__LINE__);
    return view->channel.posts == std::vector<std::string>{"@Mira "} && view->thread.posts.empty() ? 0 : 1;
  }
  if (argc == 2 &&
      (std::string_view(arguments[1]) == "--native-check" || std::string_view(arguments[1]) == "--hardware-check")) {
    view->hidden_check = true;
    auto result =
        windows(false, true)
            ->run(app, {view}, std::string_view(arguments[1]) == "--hardware-check" ? Mode::hardware : Mode::warp);
    return view->painted ? result : 1;
  }
  return windows()->run(app, {view}, Mode::automatic);
} catch (const std::exception& e) {
  std::cerr << e.what();
  return fail(__LINE__);
}
