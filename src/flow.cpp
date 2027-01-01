#include <gpui_kit/flow.h>

#include <bit>
#include <cmath>
#include <iterator>
#include <limits>
#include <span>
namespace gpui_kit {
namespace {
// Paragraphs that keep their layouts on each side of the view.
constexpr size_t overdraw_paragraphs = 40;
// First guess of a height, before a paragraph has ever been laid out.
constexpr auto average_advance = .5f;
constexpr auto line_ratio = 1.4f;
// Prefer a nearby line to a nearby column when a point is outside the text.
constexpr auto line_weight = 1000;
}  // namespace
void InlineFlow::View::combine(size_t node) {
  const auto& a = tree[node * 2];
  const auto& b = tree[node * 2 + 1];
  tree[node] = {a.height + b.height, std::max(a.width, b.width)};
}
void InlineFlow::View::rebuild() {
  const auto base = std::bit_ceil(paragraphs.size());
  tree.resize(2 * base);
  for (size_t i = 0; i < paragraphs.size(); ++i)
    tree[base + i] = {paragraphs[i].height, paragraphs[i].natural};
  for (auto i = base; i > 1; --i)
    combine(i - 1);
}
void InlineFlow::View::update(size_t index) {
  auto node = tree.size() / 2 + index;
  tree[node] = {paragraphs[index].height, paragraphs[index].natural};
  while (node > 1) {
    node /= 2;
    combine(node);
  }
}
double InlineFlow::View::prefix(size_t index) const {
  double sum = 0;
  for (auto node = tree.size() / 2 + index; node > 1; node /= 2)
    if (node % 2)
      sum += tree[node - 1].height;
  return sum;
}
size_t InlineFlow::View::locate(double& y) const {
  if (y >= tree[1].height) {
    y = paragraphs.back().height;
    return paragraphs.size() - 1;
  }
  size_t node = 1;
  while (node < tree.size() / 2) {
    node *= 2;
    if (y >= tree[node].height) {
      y -= tree[node].height;
      ++node;
    }
  }
  return node - tree.size() / 2;
}
InlineFlow::InlineFlow(std::shared_ptr<const Document> d) : doc(std::move(d)) {
  if (!doc)
    throw std::invalid_argument("empty document");
  std::vector<gpui::TextRange> blocks;
  for (const auto& node : doc->nodes)
    if (node.kind == NodeKind::code || node.kind == NodeKind::table)
      blocks.push_back(node.display);
  const auto& text = doc->display;
  size_t block = 0;
  for (size_t start = 0; start < text.size();) {
    const auto end = std::min(text.size(), text.find('\n', start));
    while (block < blocks.size() && blocks[block].last <= start)
      ++block;
    view.paragraphs.push_back({start, end, block < blocks.size() && blocks[block].first <= start});
    start = end + 1;
  }
  view.pending = view.paragraphs.size();
}
size_t InlineFlow::paragraph(size_t byte) const {
  const auto next = std::ranges::upper_bound(view.paragraphs, byte, {}, &Paragraph::first);
  return static_cast<size_t>(next - view.paragraphs.begin()) - 1;
}
bool InlineFlow::resize_object(size_t byte, float w, float h, float baseline) {
  if (!doc->objects.contains(byte) || !(w >= 0 && h >= baseline && baseline >= 0) || !std::isfinite(w + h))
    return false;
  auto& object = overrides.try_emplace(byte, doc->objects.at(byte)).first->second;
  if (object.width == w && object.height == h && object.baseline == baseline)
    return false;
  resized.push_back(paragraph(byte));
  object.width = w;
  object.height = h;
  object.baseline = baseline;
  return true;
}
// Undo a failed change. Paragraphs that got a layout meanwhile can keep it.
template <class Change>
auto InlineFlow::attempt(Change change) {
  const auto place = view.place;
  try {
    return change();
  } catch (...) {
    view.place = place;
    throw;
  }
}
// Remember the place inside the anchor while its height changes.
void InlineFlow::hold() {
  auto& place = view.place;
  if (place.share || view.paragraphs.empty())
    return;
  const auto height = view.paragraphs[place.anchor].height;
  place.share = height > 0 ? place.within / height : 0;
}
void InlineFlow::restyle(float width, TextViewStyle next) {
  const bool sized = !view.runs || view.style.size != next.size;
  if (sized) {
    auto runs = std::make_shared<const std::vector<gpui::TextRun>>(doc->runs(next.size));
    size_t index = 0;
    for (auto& p : view.paragraphs) {
      while (index < runs->size() && (*runs)[index].last <= p.first)
        ++index;
      p.run = index;
    }
    view.runs = std::move(runs);
  }
  hold();
  const auto scale = next.size / view.style.size;
  const auto line = next.size * line_ratio;
  for (auto& p : view.paragraphs) {
    if (p.known > 0) {
      // Larger text needs higher lines, and more of them.
      p.known *= scale;
      p.known_width *= scale;
      p.height = std::max(next.size, p.wide ? p.known : p.known * p.known_width / width);
    } else {
      const auto characters = static_cast<float>(p.last - p.first);
      const auto lines = p.wide ? 1 : std::max(1.f, std::ceil(characters * next.size * average_advance / width));
      p.height = lines * line + next.line_gap;
    }
    if (!std::isfinite(p.height))
      throw std::invalid_argument("paragraph height");
    if (sized)
      p.natural = 0;
    p.exact = false;
    p.pieces.reset();
  }
  view.rebuild();
  view.live.clear();
  view.style = next;
  view.width = width;
  view.pending = view.paragraphs.size();
  view.cursor = 0;
}
void InlineFlow::layout(LayoutSource cache, float width, float height, TextViewStyle next) {
  if (!(width > 0 && height > 0 && next.size > 0 && next.size + next.line_gap > 0) ||
      !std::isfinite(width + next.size) || !std::isfinite(next.size * line_ratio + next.line_gap))
    throw std::invalid_argument("flow size");
  const auto previous_live = view.live.size();
  const bool restyled = !view.runs || view.width != width || view.style.size != next.size ||
                        view.style.rtl != next.rtl || view.style.line_gap != next.line_gap;
  if (restyled) {
    auto saved = view;
    try {
      restyle(width, next);
      view.place.height = height;
      fill(cache);
    } catch (...) {
      view = std::move(saved);
      throw;
    }
  } else if (!resized.empty()) {
    // Journal only changed paragraphs. Other measurements can survive a failed fill.
    std::ranges::sort(resized);
    resized.erase(std::unique(resized.begin(), resized.end()), resized.end());
    std::vector<Paragraph> saved;
    saved.reserve(resized.size());
    const auto place = view.place;
    for (const auto i : resized) {
      auto& p = view.paragraphs[i];
      saved.push_back(p);
      if (i == view.place.anchor)
        hold();
      view.pending += p.exact ? 1 : 0;
      view.cursor = std::min(view.cursor, i);
      p.exact = false;
      p.natural = 0;
      p.pieces.reset();
      view.update(i);
    }
    const auto remove_dirty = [&] {
      std::erase_if(view.live, [&](size_t i) {
        return std::ranges::binary_search(resized, i);
      });
    };
    remove_dirty();
    const auto unchanged = view.live.size();
    try {
      view.place.height = height;
      fill(cache);
    } catch (...) {
      view.place = place;
      // Discard the new pieces first. Restoring the old live set cannot allocate.
      for (auto i : std::span(view.live).subspan(unchanged))
        view.paragraphs[i].pieces.reset();
      view.live.resize(unchanged);
      for (size_t n = 0; n < saved.size(); ++n) {
        const auto i = resized[n];
        auto& p = view.paragraphs[i];
        if (p.exact)
          ++view.pending;
        p = std::move(saved[n]);
        if (p.exact)
          --view.pending;
        if (p.pieces)
          view.live.push_back(i);
        view.update(i);
      }
      throw;
    }
  } else if (view.place.height != height) {
    attempt([&] {
      view.place.height = height;
      fill(cache);
    });
  }
  view.style = next;
  resized.clear();
  constexpr size_t shrink_factor = 4;
  if (previous_live > shrink_factor * view.live.size())
    cache.trim(view.live.size());
}
void InlineFlow::lay(LayoutSource cache, size_t i) {
  auto& p = view.paragraphs[i];
  if (p.pieces)
    return;
  const auto& style = view.style;
  const auto& text = doc->display;
  std::vector<Piece> pieces;
  float height = 0, natural = 0;
  for (auto start = p.first;;) {
    auto end = p.last;
    std::vector<gpui::TextRun> runs;
    for (auto r : std::span(*view.runs).subspan(p.run)) {
      if (r.first >= end)
        break;
      if (r.last <= start)
        continue;
      if (r.object)
        if (const auto child = overrides.find(r.first); child != overrides.end())
          r.object = gpui::InlineMetrics{child->second.width, child->second.height, child->second.baseline};
      r.first = std::max(start, r.first) - start;
      r.last = std::min(end, r.last) - start;
      runs.push_back(std::move(r));
    }
    auto part = text.substr(start, end - start);
    auto shape = cache.styled(part, view.width, !p.wide, style.size, style.rtl, runs);
    bool soft = false;
    // Only a line that breaks after a URL scheme needs the native line metrics.
    if (!p.wide && part.find("://") != part.npos) {
      for (const auto& line : shape->lines()) {
        if (line.next >= part.size() || line.next < line.first + 3 || part.compare(line.next - 3, 3, "://"))
          continue;
        const auto cut = line.next - 2;
        if (std::ranges::any_of(runs, [&](const auto& r) {
              return r.object && r.first < cut && cut < r.last;
            }))
          continue;
        end = start + cut;
        soft = true;
        part.resize(cut);
        std::erase_if(runs, [&](const auto& r) {
          return r.first >= cut;
        });
        for (auto& r : runs)
          r.last = std::min(r.last, cut);
        shape = cache.styled(part, view.width, true, style.size, style.rtl, runs);
        break;
      }
    }
    auto width = view.width;
    if (p.wide) {
      natural = shape->bounds().w;
      if (natural > width) {
        width = natural;
        shape = cache.styled(part, width, false, style.size, style.rtl, runs);
      }
    }
    std::vector<Child> children;
    std::optional<std::vector<gpui::VisualRow>> lines;
    for (const auto& run : runs) {
      if (!run.object)
        continue;
      const auto byte = start + run.first;
      const auto override = overrides.find(byte);
      const auto& object = override != overrides.end() ? override->second : doc->objects.at(byte);
      const auto boxes = shape->selection(run.first, run.last);
      if (boxes.empty())
        continue;
      if (!lines)
        lines = shape->lines();
      const auto line = std::ranges::find_if(*lines, [&](const auto& row) {
        return row.first <= run.first && run.first < row.next;
      });
      const auto baseline = line == lines->end() ? shape->baseline() : line->top + line->baseline;
      children.push_back({{byte, start + run.last},
                          {boxes.front().x, baseline - object.baseline, object.width, object.height},
                          object.baseline,
                          object});
    }
    const auto h = std::max(style.size, shape->bounds().h);
    const auto advance = h + (soft ? 0 : style.line_gap);
    height += advance;
    pieces.push_back({{start, end}, width, h, advance, std::move(shape), std::move(runs), std::move(children)});
    if (!soft)
      break;
    start = end;
  }
  if (!std::isfinite(height))
    throw std::invalid_argument("paragraph height");
  auto published = std::make_shared<const std::vector<Piece>>(std::move(pieces));
  view.live.push_back(i);
  // Nothing below can fail.
  p.pieces = std::move(published);
  p.height = p.known = height;
  p.known_width = view.width;
  p.natural = natural;
  view.update(i);
  if (!p.exact)
    --view.pending;
  p.exact = true;
}
bool InlineFlow::near_view(size_t i) const {
  return i + overdraw_paragraphs >= view.place.anchor && i < view.place.end + overdraw_paragraphs;
}
void InlineFlow::trim() {
  std::erase_if(view.live, [this](size_t i) {
    if (near_view(i))
      return false;
    view.paragraphs[i].pieces.reset();
    return true;
  });
  if (!view.tree.empty())
    horizontal.resize(std::max(view.tree[1].width, view.width), view.width);
}
// Give everything in view an exact layout, so that no estimate is painted.
// Returns the distance that the view moved up to stay inside the document.
double InlineFlow::fill(LayoutSource cache) {
  const auto& all = view.paragraphs;
  auto& place = view.place;
  double moved = 0;
  if (!std::isfinite(place.height)) {
    place = {0, all.size(), 0, {}, place.height};
    for (size_t i = 0; i < all.size(); ++i)
      lay(cache, i);
  } else if (!all.empty()) {
    lay(cache, place.anchor);
    if (place.share)
      place.within = *place.share * all[place.anchor].height;
    place.share.reset();
    const auto extend = [&] {
      auto y = -place.within;
      place.end = place.anchor;
      while (place.end < all.size() && y < place.height) {
        lay(cache, place.end);
        y += all[place.end++].height;
      }
      return y;
    };
    if (const auto gap = place.height - extend(); gap > 0) {
      moved = gap;
      place.within -= gap;
      while (place.within < 0 && place.anchor > 0) {
        lay(cache, --place.anchor);
        place.within += all[place.anchor].height;
      }
      if (place.within < 0) {
        moved += place.within;
        place.within = 0;
      }
      extend();
    }
  }
  trim();
  return moved;
}
size_t InlineFlow::measure(LayoutSource cache, size_t budget) {
  if (!view.runs)
    return view.pending;
  for (; budget && view.pending && view.cursor < view.paragraphs.size(); ++view.cursor) {
    auto& p = view.paragraphs[view.cursor];
    if (p.exact)
      continue;
    lay(cache, view.cursor);
    --budget;
    if (!near_view(view.cursor)) {
      p.pieces.reset();
      view.live.pop_back();
    }
  }
  trim();
  return view.pending;
}
float InlineFlow::height() const {
  return view.tree.empty() ? 0.f : static_cast<float>(view.tree[1].height);
}
double InlineFlow::offset() const {
  return view.prefix(view.place.anchor) + view.place.within;
}
double InlineFlow::scroll(LayoutSource cache, double delta) {
  if (!std::isfinite(delta))
    throw std::invalid_argument("scroll");
  auto& place = view.place;
  const auto& all = view.paragraphs;
  if (all.empty() || !view.runs || !std::isfinite(place.height))
    return delta;
  if (std::abs(delta) > place.height) {
    // Do not lay out everything on the way to a distant place.
    const auto start = place;
    scroll_to(cache, offset() + delta);
    // Measuring the destination may change the extent and the old anchor's prefix.
    const auto origin = view.prefix(start.anchor) + start.within;
    const auto limit = std::max(0., view.tree[1].height - place.height);
    return delta - std::clamp(delta, -origin, std::max(0., limit - origin));
  }
  return attempt([&] {
    double unused = 0;
    place.within += delta;
    while (place.within < 0 && place.anchor > 0) {
      lay(cache, --place.anchor);
      place.within += all[place.anchor].height;
    }
    if (place.within < 0) {
      unused = place.within;
      place.within = 0;
    }
    while (place.anchor + 1 < all.size()) {
      lay(cache, place.anchor);
      if (place.within < all[place.anchor].height)
        break;
      place.within -= all[place.anchor++].height;
    }
    const auto moved = fill(cache);
    return delta > 0 ? std::min(delta, moved) : unused;
  });
}
void InlineFlow::scroll_to(LayoutSource cache, double y) {
  if (!std::isfinite(y))
    throw std::invalid_argument("scroll");
  auto& place = view.place;
  const auto& all = view.paragraphs;
  if (all.empty() || !view.runs || !std::isfinite(place.height))
    return;
  attempt([&] {
    y = std::max(0., y);
    place.anchor = view.locate(y);
    place.within = y;
    hold();
    fill(cache);
  });
}
gpui::Rect InlineFlow::reveal(LayoutSource cache, size_t byte) {
  if (byte > doc->display.size())
    throw std::out_of_range("caret");
  auto& place = view.place;
  const auto& all = view.paragraphs;
  if (all.empty() || !view.runs)
    return {};
  const auto index = paragraph(byte);
  return attempt([&] {
    lay(cache, index);
    const auto pieces = all[index].pieces;
    double y = 0;
    auto piece = pieces->begin();
    for (; std::next(piece) != pieces->end() && byte >= piece->bytes.last; ++piece)
      y += piece->advance;
    auto caret = piece->shape->caret(std::min(byte, piece->bytes.last) - piece->bytes.first);
    y += caret.y;
    const auto top = [&] {
      return view.prefix(index) - offset();
    };
    const bool seen = index >= place.anchor && index < place.end;
    if (std::isfinite(place.height)) {
      if (index < place.anchor || (seen && top() + y < 0)) {
        place.anchor = index;
        place.within = y;
      } else if (!seen || top() + y + caret.h > place.height) {
        place.anchor = index;
        place.within = y + caret.h - place.height;
        while (place.within < 0 && place.anchor > 0) {
          lay(cache, --place.anchor);
          place.within += all[place.anchor].height;
        }
        place.within = std::max(0., place.within);
      }
      fill(cache);
    }
    if (all[index].wide) {
      const auto left = caret.x - horizontal.offset();
      // DirectWrite reports insertion points with zero width.
      const auto right = left + std::max(1.f, caret.w);
      if (left < 0)
        horizontal.wheel(left);
      else if (right > view.width)
        horizontal.wheel(right - view.width);
      caret.x -= static_cast<float>(horizontal.offset());
    }
    caret.y = static_cast<float>(top() + y);
    return caret;
  });
}
size_t InlineFlow::hit(float x, float y) const {
  // Find the nearest text by its box first. A native hit test is expensive, and
  // only the nearest piece needs one.
  const Piece* nearest = nullptr;
  auto distance = std::numeric_limits<double>::infinity();
  float left = 0, down = 0;
  auto top = -view.place.within;
  for (auto i = view.place.anchor; i < view.place.end && distance > 0; ++i) {
    const auto& p = view.paragraphs[i];
    for (const auto& piece : *p.pieces) {
      const auto dx = x + (p.wide ? static_cast<float>(horizontal.offset()) : 0);
      const auto dy = static_cast<float>(y - top);
      const double delta = std::abs(dx - std::clamp(dx, 0.f, piece.width)) +
                           line_weight * std::abs(dy - std::clamp(dy, 0.f, piece.height));
      if (delta < distance) {
        distance = delta;
        nearest = &piece;
        left = dx;
        down = dy;
      }
      top += piece.advance;
    }
  }
  return nearest ? nearest->bytes.first + nearest->shape->hit(left, down) : 0;
}
std::vector<gpui::Rect> InlineFlow::selection(gpui::TextRange r) const {
  std::vector<gpui::Rect> boxes;
  auto top = -view.place.within;
  for (auto i = view.place.anchor; i < view.place.end; ++i) {
    const auto& p = view.paragraphs[i];
    for (const auto& piece : *p.pieces) {
      const auto a = std::max(r.first, piece.bytes.first), b = std::min(r.last, piece.bytes.last);
      if (a < b)
        for (auto box : piece.shape->selection(a - piece.bytes.first, b - piece.bytes.first)) {
          box.x -= p.wide ? static_cast<float>(horizontal.offset()) : 0;
          box.y = static_cast<float>(box.y + top);
          if (box.y + box.h > 0 && box.y < view.place.height)
            boxes.push_back(box);
        }
      top += piece.advance;
    }
  }
  return boxes;
}
void InlineFlow::paint(gpui::Scene& scene,
                       gpui::Rect clip,
                       gpui::Id first,
                       const std::function<gpui::Element(InlineRenderContext, const InlineElement&)>& render) const {
  struct Shown {
    Pieces pieces;
    bool wide;
  };
  // A renderer can change the flow. Read everything that it can change now.
  std::vector<Shown> shown;
  for (auto i = view.place.anchor; i < view.place.end; ++i)
    shown.push_back({view.paragraphs[i].pieces, view.paragraphs[i].wide});
  const auto style = view.style;
  const auto scrolled = static_cast<float>(horizontal.offset());
  auto top = -view.place.within;
  const auto add = [&](gpui::Rect box, gpui::TextRange bytes, bool wide, const Piece* text, const Child* child) {
    if (!clip.intersects(box))
      return;
    const auto key = first + 2 * bytes.first + (child ? 1 : 0);
    gpui::Element e{key, box, doc->display.substr(bytes.first, bytes.last - bytes.first), gpui::Role::label};
    e.foreground = wide ? style.code : style.foreground;
    e.fontSize = style.size;
    e.rtl = style.rtl;
    e.fillOpacity = 0;
    e.textAtOrigin = true;
    e.wrap = !wide;
    if (text) {
      e.runs = text->runs;
      for (auto& run : e.runs)
        if (run.underline)
          run.color = style.link;
    }
    if (child) {
      const auto& object = child->object;
      if (render)
        e = render({box, box.y + child->baseline, key}, object);
      else
        e.text = object.fallback;
      e.accessibleName = object.fallback;
    }
    e.clip = clip;
    scene.add(std::move(e));
  };
  for (const auto& [pieces, wide] : shown)
    for (const auto& piece : *pieces) {
      const auto x = clip.x - (wide ? scrolled : 0);
      const auto y = static_cast<float>(clip.y + top);
      add({x, y, piece.width, piece.height}, piece.bytes, wide, &piece, nullptr);
      for (const auto& child : piece.children) {
        auto box = child.box;
        box.x += x;
        box.y += y;
        add(box, child.bytes, wide, nullptr, &child);
      }
      top += piece.advance;
    }
}
}  // namespace gpui_kit
