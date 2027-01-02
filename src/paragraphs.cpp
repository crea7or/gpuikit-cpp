#include <gpui_kit/text.h>

#include <cmath>
#include <mutex>
#include <list>
#include <ranges>

namespace gpui_kit {
namespace {
constexpr auto caret_color = 0x399ed0;
constexpr auto selection_opacity = .45f;
constexpr auto selection_color = 0x447bba;
constexpr auto horizontal_padding = 12;
constexpr auto vertical_padding = 6;
constexpr auto ascii_tilde = 126;
constexpr auto ascii_space = 32;
constexpr auto paragraph_threshold = 4096;
}  // namespace

namespace {
using namespace gpui;
struct Entry;
struct RowPool {
  static constexpr size_t max_rows = 8192, byte_limit = 8 * 1024 * 1024, window = 64;
  std::list<const Entry*> recent;
  std::mutex mutex;
  size_t bytes = 0, tick = 0, distinct = 0;
  void evict(const Entry& entry);
};
// The page owns the text and metrics for every row. Only recent rows need
// native layouts. Hold a strong reference for the duration of each query.
struct Entry {
  std::string text;
  Rect box{};
  std::reference_wrapper<RowPool> pool;
  std::reference_wrapper<TextSystem> native;
  float width;
  bool wrap, rtl;
  float size;
  bool deferred = false;
  mutable std::shared_ptr<const TextLayout> layout;
  mutable std::list<const Entry*>::iterator position;
  mutable size_t cost = 0, stamp = 0;
  Entry(RowPool& cache, TextSystem& system, float w, bool soft, float font = uiDefaults::fontSize, bool right = false)
      : pool(cache), native(system), width(w), wrap(soft), rtl(right), size(font) {}
  Entry(const Entry&) = delete;
  Entry& operator=(const Entry&) = delete;
  Entry(Entry&&) = delete;
  Entry& operator=(Entry&&) = delete;
  ~Entry() {
    if (layout)
      pool.get().evict(*this);
  }
  std::shared_ptr<const TextLayout> shaped() const {
    auto& cache = pool.get();
    std::lock_guard lock(cache.mutex);
    if (layout) {
      if (stamp / RowPool::window != cache.tick / RowPool::window)
        ++cache.distinct;
      cache.recent.splice(cache.recent.begin(), cache.recent, position);
    } else {
      std::shared_ptr<const TextLayout> value = native.get().shape(text, width, wrap, size, rtl);
      const auto& stops = value->stops();
      if (stops.empty() || stops.front() != 0 || stops.back() != text.size())
        throw std::logic_error("invalid paragraph stops");
      cost = sizeof(TextLayout) + text.size() + stops.size() * (sizeof(size_t) + sizeof(uint32_t));
      if (cost > RowPool::byte_limit)
        return value;
      cache.recent.push_front(this);
      position = cache.recent.begin();
      layout = std::move(value);
      cache.bytes += cost;
      ++cache.distinct;
      while (cache.recent.size() > RowPool::max_rows || cache.bytes > RowPool::byte_limit)
        cache.evict(*cache.recent.back());
    }
    stamp = cache.tick++;
    if (cache.tick % RowPool::window == 0) {
      constexpr size_t quiet = 8;
      if (cache.distinct <= quiet)
        while (cache.recent.size() > RowPool::window)
          cache.evict(*cache.recent.back());
      cache.distinct = 0;
    }
    return layout;
  }
};
void RowPool::evict(const Entry& entry) {
  bytes -= entry.cost;
  recent.erase(entry.position);
  entry.layout.reset();
}
struct Block {
  size_t start;
  float top;
  const Entry* entry;  // Owned by the corresponding page in Rows.
};
constexpr size_t page_size = 64;
struct Page {
  std::string source;
  std::vector<std::shared_ptr<const Entry>> entries;
  float width = 0;
  bool final = false;
};
struct Rows {
  std::vector<std::shared_ptr<Page>> pages;
  std::vector<Block> blocks;
};
// Keep the native shaping objects alive across edits, even when an edit moves
// the byte offsets of all subsequent paragraphs.
struct ParagraphLayout final : TextLayout {
  std::shared_ptr<Rows> storage = std::make_shared<Rows>();
  std::vector<Block>& blocks = storage->blocks;
  // Insertions move entire later pages by a common byte delta. Keep the
  // delta outside the shared page so retained layouts stay immutable.
  std::vector<size_t> shifts;
  size_t start(size_t i) const { return blocks[i].start + shifts[i / page_size]; }
  mutable std::vector<size_t> boundaries;
  mutable std::mutex flatten;
  size_t length = 0;
  Rect extent{};
  float height() const override { return extent.h; }
  Rect bounds() const override {
    auto result = extent;
    if (deferred_width)
      for (const auto& b : blocks)
        if (b.entry->deferred)
          result.w = std::max(result.w, b.entry->shaped()->bounds().w);
    return result;
  }
  bool deferred_width = false;
  float baseline() const override { return blocks.front().entry->shaped()->baseline(); }
  const std::vector<size_t>& stops() const override {
    std::lock_guard lock(flatten);
    if (boundaries.empty()) {
      std::vector<size_t> result;
      result.reserve(length + 1);
      for (size_t i = 0; i < blocks.size(); ++i) {
        const auto local = blocks[i].entry->shaped();
        for (auto stop : local->stops())
          result.push_back(start(i) + stop);
      }
      boundaries.swap(result);
    }
    return boundaries;
  }
  size_t ceiling_stop(size_t offset, size_t expected) const override {
    if (expected != length)
      throw std::logic_error("invalid document length");
    auto i = index(offset);
    auto& b = blocks[i];
    const auto pin = b.entry->shaped();
    const auto& local = pin->stops();
    auto it = std::lower_bound(local.begin(), local.end(), offset - start(i));
    // A caret between CR and LF moves past the whole line ending.
    return it == local.end() ? start(i + 1) : start(i) + *it;
  }
  size_t adjacent_stop(size_t offset, bool forward) const override {
    const auto i = index(offset);
    const auto pin = blocks[i].entry->shaped();
    const auto& local = pin->stops();
    const auto within = offset - start(i);
    if (forward) {
      auto it = std::ranges::upper_bound(local, within);
      if (it != local.end())
        return start(i) + *it;
      return i + 1 < blocks.size() ? start(i + 1) : offset;
    }
    auto it = std::ranges::lower_bound(local, within);
    if (it != local.begin())
      return start(i) + *std::ranges::prev(it);
    return i ? start(i - 1) + blocks[i - 1].entry->text.size() : offset;
  }
  size_t index(size_t offset) const {
    if (offset > length)
      throw std::out_of_range("caret");
    auto indices = std::views::iota(size_t{}, blocks.size());
    return *std::ranges::prev(std::ranges::upper_bound(indices, offset, {}, [this](size_t i) {
      return start(i);
    }));
  }
  size_t row(float y) const {
    auto it = std::ranges::upper_bound(blocks, std::max(y, 0.f), {}, &Block::top);
    return it == blocks.begin() ? 0 : size_t(it - blocks.begin() - 1);
  }
  // Bytes of the paragraphs that a vertical span can touch.
  TextRange between(float top, float bottom) const {
    const auto after = std::ranges::lower_bound(blocks, bottom, {}, &Block::top) - blocks.begin();
    const auto next = static_cast<size_t>(after);
    return {start(row(top)), next < blocks.size() ? start(next) : length};
  }
  Rect caret(size_t offset) const override {
    const auto i = index(offset);
    auto& b = blocks[i];
    auto r = b.entry->shaped()->caret(offset - start(i));
    r.y += b.top;
    return r;
  }
  size_t hit(float x, float y) const override {
    const auto i = row(y);
    auto& b = blocks[i];
    return start(i) + b.entry->shaped()->hit(x, y - b.top);
  }
  std::vector<Rect> selection(size_t first, size_t last) const override {
    if (last < first || last > length)
      throw std::out_of_range("selection");
    std::vector<Rect> out;
    for (size_t i = index(first); i < blocks.size() && start(i) < last; ++i) {
      auto& b = blocks[i];
      auto begin = std::max(first, start(i)) - start(i);
      const auto local = b.entry->shaped();
      auto end = std::min(last - start(i), local->stops().back());
      if (begin >= end)
        continue;
      for (auto r : local->selection(begin, end)) {
        r.y += b.top;
        out.push_back(r);
      }
    }
    return out;
  }
  std::vector<VisualRow> lines() const override {
    std::vector<VisualRow> out;
    for (size_t i = 0; i < blocks.size(); ++i) {
      auto b = blocks[i];
      b.start = start(i);
      if (!out.empty())
        out.back().next = b.start;
      for (auto r : b.entry->shaped()->lines()) {
        r.top += b.top;
        r.first += b.start;
        r.last += b.start;
        r.next += b.start;
        out.push_back(r);
      }
    }
    return out;
  }
  std::vector<ShapedRun> runs() const override {
    std::vector<ShapedRun> out;
    for (size_t i = 0; i < blocks.size(); ++i)
      for (auto& run : blocks[i].entry->shaped()->runs()) {
        for (auto& glyph : run.glyphs) {
          glyph.cluster += start(i);
          glyph.y += blocks[i].top;
        }
        out.push_back(std::move(run));
      }
    return out;
  }
};
// Locate former paragraphs in the unchanged end of an edited document. This
// keeps their native layouts when an edit adds or removes many lines.
class UnchangedTail {
  std::reference_wrapper<const Rows> rows;
  size_t total = 0, former = 0, common = 0;
  std::vector<size_t> starts;

 public:
  UnchangedTail(const Rows& prior, std::string_view text) : rows(prior), total(text.size()) {
    starts.reserve(prior.pages.size());
    for (const auto& page : prior.pages) {
      starts.push_back(former);
      former += page->source.size();
    }
    for (const auto& page : prior.pages | std::views::reverse) {
      const std::string_view source = page->source;
      const auto rest = text.substr(0, text.size() - common);
      if (rest.ends_with(source)) {
        common += source.size();
        continue;
      }
      const auto differs = std::ranges::mismatch(source | std::views::reverse, rest | std::views::reverse);
      common += static_cast<size_t>(differs.in1 - std::ranges::begin(source | std::views::reverse));
      break;
    }
  }
  // Return the former paragraph that began at this place, if any.
  std::optional<size_t> find(size_t start) const {
    const auto remaining = total - start;
    if (remaining > common)
      return {};
    const auto offset = former - remaining;
    const auto after = std::ranges::upper_bound(starts, offset);
    const auto page = static_cast<size_t>(after - starts.begin()) - 1;
    const auto first = page * page_size;
    const auto blocks = std::span(rows.get().blocks).subspan(first, rows.get().pages[page]->entries.size());
    const auto local = offset - starts[page] + blocks.front().start;
    const auto it = std::ranges::lower_bound(blocks, local, {}, &Block::start);
    if (it == blocks.end() || it->start != local)
      return {};
    return first + static_cast<size_t>(it - blocks.begin());
  }
};
// A masked field shows one asterisk for each caret stop. Take its geometry from
// the asterisks. The glyph widths of the text would give it away.
class MaskLayout final : public TextLayout {
  std::unique_ptr<TextLayout> shown;
  std::vector<size_t> bytes;
  size_t position(size_t byte) const {
    if (byte > bytes.back())
      throw std::out_of_range("masked text");
    return static_cast<size_t>(std::ranges::upper_bound(bytes, byte) - bytes.begin()) - 1;
  }

 public:
  MaskLayout(std::unique_ptr<TextLayout> mask, std::vector<size_t> stops)
      : shown(std::move(mask)), bytes(std::move(stops)) {}
  Rect bounds() const override { return shown->bounds(); }
  float baseline() const override { return shown->baseline(); }
  const std::vector<size_t>& stops() const override { return bytes; }
  Rect caret(size_t byte) const override { return shown->caret(position(byte)); }
  size_t hit(float x, float y) const override { return bytes.at(shown->hit(x, y)); }
  std::vector<Rect> selection(size_t first, size_t last) const override {
    return shown->selection(position(first), position(last));
  }
  std::vector<VisualRow> lines() const override {
    auto rows = shown->lines();
    for (auto& row : rows) {
      row.first = bytes.at(row.first);
      row.last = bytes.at(row.last);
      row.next = bytes.at(row.next);
    }
    return rows;
  }
  std::vector<ShapedRun> runs() const override {
    auto result = shown->runs();
    for (auto& run : result)
      for (auto& glyph : run.glyphs)
        glyph.cluster = bytes.at(glyph.cluster);
    return result;
  }
};
class ParagraphSystem final : public TextSystem {
  std::reference_wrapper<TextSystem> native;
  bool wrap, masked;
  float width = 0;
  RowPool pool;
  std::shared_ptr<const Rows> previous;

 public:
  ParagraphSystem(TextSystem& system, bool soft, bool mask) : native(system), wrap(soft), masked(mask) {}
  std::unique_ptr<PreparedInsertion> prepare_insert(TextLayout& shape,
                                                    size_t offset,
                                                    const std::string& value) override {
    auto* doc = dynamic_cast<ParagraphLayout*>(&shape);
    if (!doc || previous != doc->storage)
      return {};
    const auto index = doc->index(offset);
    auto& block = doc->blocks[index];
    auto entry = std::make_shared<Entry>(pool, native.get(), width, wrap);
    const auto begin = doc->start(index);
    const auto within = offset - begin;
    const auto& old = block.entry->text;
    entry->text.reserve(old.size() + value.size());
    entry->text.append(old, 0, within).append(value).append(old, within);
    const auto shaped = entry->shaped();
    entry->box = shaped->bounds();
    const auto caret = begin + shaped->ceiling_stop(within + value.size(), entry->text.size());
    const auto dy = entry->box.h - block.entry->box.h;
    auto& pages = doc->storage->pages;
    const auto page_index = index / page_size;
    // Only the edited page is copied. Published pages stay unchanged until commit.
    auto page = std::make_shared<Page>(*pages[page_index]);
    page->source.insert(offset - doc->start(page_index * page_size), value);
    page->entries[index % page_size] = entry;
    page->width = 0;
    for (const auto& line : page->entries)
      page->width = std::max(page->width, line->box.w);
    struct Pending final : PreparedInsertion {
      std::shared_ptr<Page> page;
      ParagraphLayout* doc{};
      size_t index{}, added{};
      float dy{};
      void publish() noexcept override {
        auto page_index = index / page_size;
        auto& entry = page->entries[index % page_size];
        doc->blocks[index].entry = entry.get();
        doc->storage->pages[page_index] = std::move(page);
        doc->extent.w = 0;
        for (const auto& p : doc->storage->pages)
          doc->extent.w = std::max(doc->extent.w, p->width);
        const auto stop = std::min(doc->blocks.size(), (page_index + 1) * page_size);
        for (size_t i = index + 1; i < stop; ++i)
          doc->blocks[i].start += added;
        for (size_t i = page_index + 1; i < doc->storage->pages.size(); ++i)
          doc->shifts[i] += added;
        if (dy != 0)
          for (size_t i = index + 1; i < doc->blocks.size(); ++i)
            doc->blocks[i].top += dy;
        doc->extent.h += dy;
        doc->length += added;
        doc->boundaries.clear();
      }
    };
    auto pending = std::make_unique<Pending>();
    pending->caret = caret;
    pending->page = std::move(page);
    pending->doc = doc;
    pending->index = index;
    pending->added = value.size();
    pending->dy = dy;
    return pending;
  }
  std::unique_ptr<TextLayout> shape(const std::string& text, float w, bool, float size, bool rtl) override {
    if (masked) {
      // Only the mask reaches the shared text system. Use a transient system
      // and an explicit run so DirectWrite computes uncached cluster stops.
      std::vector<size_t> stops{0};
      if (!text.empty()) {
#ifdef GPUI_HAS_WINDOWS
        const TextRun plain{0, text.size(), size};
        stops = windows_text()->shape_styled({text, w, wrap, size, rtl, std::span(&plain, 1)})->stops();
#else
        stops = native.get().shape(text, w, wrap, size, rtl)->stops();
#endif
      }
      if (stops.empty())
        throw std::logic_error("invalid masked text stops");
      auto mask = native.get().shape(std::string(stops.size() - 1, '*'), w, wrap, size, rtl);
      return std::make_unique<MaskLayout>(std::move(mask), std::move(stops));
    }
    if (text.size() < paragraph_threshold || text.find_first_of("\r\n") == text.npos) {
      previous.reset();
      return native.get().shape(text, w, wrap, size, rtl);
    }
    auto result = std::make_unique<ParagraphLayout>();
    result->deferred_width = !wrap && !rtl && size == uiDefaults::fontSize && native.get().uniform_ascii_rows();
    std::optional<float> row_height;
    result->length = text.size();
    const Rows empty;
    const auto& prior = previous ? *previous : empty;
    const auto& last = prior.blocks;
    result->blocks.reserve(last.size());
    auto& pages = result->storage->pages;
    pages.reserve(prior.pages.size());
    std::shared_ptr<Page> page;
    size_t page_start = 0;
    size_t old = 0;
    // Splitting or joining a line misses at most twice before it realigns.
    constexpr size_t local_misses = 2;
    size_t misses = 0;
    std::optional<UnchangedTail> tail_rows;
    for (size_t start = 0;;) {
      auto tail = std::string_view(text).substr(start);
      if (!page) {
        // Match complete groups of lines in one contiguous comparison. Do
        // not reuse a page ending in CR if the next edit turned it into CRLF.
        if (w == width && old % page_size == 0 && old < last.size()) {
          auto& cached = prior.pages[old / page_size];
          auto bytes = cached->source.size();
          if (tail.starts_with(cached->source) &&
              (cached->final ? bytes == tail.size()
                             : !(cached->source.back() == '\r' && bytes < tail.size() && tail[bytes] == '\n'))) {
            pages.push_back(cached);
            auto base = last[old].start;
            auto top = last[old].top;
            auto y = result->extent.h;
            for (size_t j = 0; j < cached->entries.size(); ++j) {
              auto& b = last[old++];
              result->blocks.push_back({start + (b.start - base), y + (b.top - top), b.entry});
            }
            result->extent.w = std::max(result->extent.w, cached->width);
            auto& back = result->blocks.back();
            result->extent.h = back.top + back.entry->box.h;
            if (cached->final)
              break;
            start += bytes;
            continue;
          }
        }
        page_start = start;
        page = std::make_shared<Page>();
        page->entries.reserve(page_size);
      }
      if (misses > local_misses && w == width && !last.empty()) {
        if (!tail_rows)
          tail_rows.emplace(prior, text);
        if (auto found = tail_rows->find(start))
          old = *found;
      }
      size_t end = start;
      if (old < last.size() && tail.starts_with(last[old].entry->text))
        end += last[old].entry->text.size();
      while (end < text.size() && text[end] != '\r' && text[end] != '\n')
        ++end;
      auto part = std::string_view(text).substr(start, end - start);
      std::shared_ptr<const Entry> entry;
      // Check the same position and the two adjacent paragraphs after
      // splitting or joining a line. TextClient uses fixed size and direction.
      if (w == width)
        for (auto k : {old, old + 1, old ? old - 1 : old}) {
          if (k < last.size() && last[k].entry->text == part) {
            entry = prior.pages[k / page_size]->entries[k % page_size];
            old = k + 1;
            misses = 0;
            break;
          }
        }
      if (!entry) {
        ++misses;
        auto fresh = std::make_shared<Entry>(pool, native.get(), w, wrap, size, rtl);
        fresh->text = part;
        const bool simple = result->deferred_width && !part.empty() && std::ranges::all_of(part, [](unsigned char c) {
                              return c >= ascii_space && c <= ascii_tilde;
                            });
        if (simple && row_height) {
          fresh->deferred = true;
          fresh->box.h = *row_height;
        } else {
          fresh->box = fresh->shaped()->bounds();
          if (simple)
            row_height = fresh->box.h;
        }
        entry = std::move(fresh);
        if (old < last.size())
          ++old;
      }
      auto box = entry->box;
      result->blocks.push_back({start, result->extent.h, entry.get()});
      page->entries.push_back(std::move(entry));
      page->width = std::max(page->width, box.w);
      result->extent.w = std::max(result->extent.w, box.w);
      result->extent.h += box.h;
      bool final = end == text.size();
      start = end;
      if (!final) {
        ++start;
        if (text[end] == '\r' && start < text.size() && text[start] == '\n')
          ++start;
      }
      if (final || page->entries.size() == page_size) {
        page->source.assign(text, page_start, start - page_start);
        page->final = final;
        pages.push_back(std::move(page));
      }
      if (final)
        break;
    }
    result->shifts.resize(pages.size());
    width = w;
    previous = result->storage;
    return result;
  }
};
}  // namespace
Input::Input(gpui::TextSystem& system, float width, bool multi, bool mask, bool soft)
    : paragraphs(std::make_unique<ParagraphSystem>(system, multi && soft, mask)),
      client(*paragraphs, width, !mask),
      multiline(multi),
      masked(mask),
      wrap(multi && soft),
      shaped_width(width) {}

// Paragraphs stack vertically, so visual order never interleaves them. Only the
// paragraph around the caret and possibly a neighbor need native geometry.
size_t Input::visual_step(size_t byte, bool right, std::optional<size_t> collapse) {
  const auto& shape = client.shaped();
  const auto* document = dynamic_cast<const ParagraphLayout*>(&shape);
  if (!document)
    return visual.step(shape, byte, right, collapse);
  const auto i = document->index(byte);
  const auto first = document->start(i);
  if (collapse) {
    const auto j = document->index(*collapse);
    if (i != j)
      return (i < j) == right ? *collapse : byte;
    *collapse -= first;
  }
  const auto within = byte - first;
  visual_pin = document->blocks[i].entry->shaped();
  const auto next = visual.step(*visual_pin, within, right, collapse);
  if (collapse || next != within)
    return first + next;
  if (right ? i + 1 == document->blocks.size() : i == 0)
    return byte;
  const auto neighbor = right ? i + 1 : i - 1;
  visual_pin = document->blocks[neighbor].entry->shaped();
  return document->start(neighbor) + visual.edge(*visual_pin, !right);
}
float Input::row_width(size_t byte) const {
  const auto& shape = client.shaped();
  if (const auto* document = dynamic_cast<const ParagraphLayout*>(&shape))
    return document->blocks[document->index(byte)].entry->shaped()->bounds().w;
  return shape.bounds().w;
}
gpui::TextRange Input::visible_bytes(float height) const {
  const auto* document = dynamic_cast<const ParagraphLayout*>(&client.shaped());
  if (!document || height <= 0)
    return {0, client.text().size()};
  return document->between(scroll, scroll + height);
}
void Input::paint(gpui::Scene& scene, gpui::Id id, gpui::Rect box, bool accessibility) {
  prepare_view(box.w, box.h, true);
  gpui::Element root{id, box, masked ? display_text() : "", masked ? gpui::Role::edit : gpui::Role::group};
  root.paintText = false;
  root.automationId = "input-" + std::to_string(id);
  if (accessibility && !masked)
    root.accessibleName = client.text();
  root.fillOpacity = 0;
  root.radius = 0;
  scene.add(std::move(root));
  paint_contents(scene, id, box, {}, id + 1);
}
gpui::Rect Input::editor_content(gpui::Rect box) {
  return {box.x + horizontal_padding,
          box.y + vertical_padding,
          std::max(1.f, box.w - 2 * horizontal_padding),
          std::max(0.f, box.h - 2 * vertical_padding)};
}
void Input::paint_editor(gpui::Scene& scene, gpui::Element editor, gpui::Id first_child) {
  const auto box = editor.bounds;
  const auto id = editor.id;
  const auto color = editor.foreground;
  // Keep the placeholder separate from the value exposed to accessibility.
  auto hint = client.text().empty() ? editor.placeholder.str() : std::string{};
  editor.paintText = false;
  if (masked)
    editor.text = display_text();
  scene.add(std::move(editor));
  const auto inner = editor_content(box);
  prepare_view(inner.w, inner.h, true);
  if (!hint.empty()) {
    gpui::Element placeholder{0, inner, std::move(hint), gpui::Role::label};
    placeholder.parent = id;
    placeholder.hitTest = placeholder.tabStop = false;
    placeholder.clip = inner;
    placeholder.foreground = color;
    placeholder.fillOpacity = 0;
    constexpr float hint_opacity = 0.5f;
    placeholder.opacity = hint_opacity;
    scene.add(std::move(placeholder));
  }
  paint_contents(scene, id, inner, color, first_child);
  painted_id = id;
  painted_width = box.w;
}
void Input::paint_contents(
    gpui::Scene& scene, gpui::Id id, gpui::Rect box, std::optional<unsigned> foreground, gpui::Id next) {
  auto& shape = client.shaped();
  auto add = [&](gpui::Rect r, std::string value, unsigned color, float alpha) {
    r.x += box.x - across;
    r.y += box.y - scroll;
    if (!box.intersects(r))
      return;
    gpui::Element e{next++, r, std::move(value), gpui::Role::label, color, 0, alpha};
    e.parent = id;
    e.radius = 0;
    e.clip = box;
    e.textAtOrigin = true;
    e.hitTest = e.tabStop = false;
    if (!e.text.empty()) {
      e.foreground = foreground;
      e.fillOpacity = 0;
      e.wrap = wrap;
    }
    scene.add(std::move(e));
  };
  auto selected = client.selection();
  if (selected.first != selected.last) {
    // Selecting everything must not measure the paragraphs out of view.
    const auto visible = visible_bytes(box.h);
    const auto first = std::max(selected.first, visible.first), last = std::min(selected.last, visible.last);
    if (first < last)
      for (auto r : shape.selection(first, last))
        add(r, "", selection_color, selection_opacity);
  }
  if (auto blocks = dynamic_cast<const ParagraphLayout*>(&shape)) {
    for (size_t i = blocks->row(scroll); i < blocks->blocks.size(); ++i) {
      auto& b = blocks->blocks[i];
      if (b.top >= scroll + box.h)
        break;
      if (!b.entry->text.empty())
        add({0, b.top, box.w + across, b.entry->box.h}, b.entry->text, 0, 1);
    }
  } else if (!client.text().empty())
    add({0, 0, box.w + across, shape.height()}, display_text(), 0, 1);
  if (blink({}) && selected.first == selected.last) {
    auto r = caret(selected.first);
    r.w = 1;
    add(r, "", caret_color, 1);
  }
}
}  // namespace gpui_kit
