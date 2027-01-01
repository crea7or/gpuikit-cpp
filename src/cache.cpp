#include "cache_store.h"
#ifdef GPUI_HAS_WINDOWS
#include <gpui/d3d11_renderer.h>
#include <gpui/graphics.h>
#endif
#include <array>
#include <mutex>
#include <unordered_map>
namespace gpui_kit {
struct TextCache::Impl {
  struct Item {
    std::string text;
    float width, size;
    bool wrap, rtl;
    std::vector<gpui::TextRun> runs;
    Value value;
  };
  std::reference_wrapper<gpui::TextSystem> system;
  uint64_t revision = 0;
  detail::Store<Item> entries;
  // Retain neither the text nor the layout when another view still owns it.
  // The hash is only a hint. Check every shaping parameter and the original.
  struct Live {
    float width, size;
    bool wrap, rtl;
    std::weak_ptr<const gpui::TextLayout> layout;
  };
  std::unordered_map<size_t, Live> live;
  static constexpr size_t weak_limit = 2048;
  void release_index() { decltype(live){}.swap(live); }
  void remember(size_t cost) {
    const auto* item = entries.victim(cost);
    if (!item || !item->runs.empty() || item->value.use_count() == 1)
      return;
    if (live.size() >= weak_limit)
      release_index();
    live.insert_or_assign(std::hash<std::string>{}(item->text),
                          Live{item->width, item->size, item->wrap, item->rtl, item->value});
  }
  Impl(gpui::TextSystem& s, size_t n) : system(s), entries(std::min(n, entry_limit), byte_limit) {}
};
TextCache::TextCache(gpui::TextSystem& s, size_t n) : impl(std::make_unique<Impl>(s, n)) {}
TextCache::~TextCache() = default;
void TextCache::trim(size_t keep) {
  impl->entries.trim(keep);
  impl->release_index();
}
void TextCache::clear() {
  trim(0);
}
CacheStats TextCache::stats() const {
  return impl->entries.snapshot();
}
TextCache::Value TextCache::styled(
    const std::string& text, float width, bool wrap, float size, bool rtl, const std::vector<gpui::TextRun>& runs) {
  auto& system = impl->system.get();
  if (impl->revision != system.font_revision()) {
    clear();
    impl->revision = system.font_revision();
  }
  const auto before = this->size();
  const auto* hit = impl->entries.find([&](const auto& item) {
    return item.width == width && item.size == size && item.rtl == rtl && item.wrap == wrap && item.text == text &&
           item.runs == runs;
  });
  if (this->size() < before)
    impl->release_index();
  if (hit)
    return hit->value;
  if (runs.empty() && !impl->live.empty()) {
    const auto found = impl->live.find(std::hash<std::string>{}(text));
    if (found != impl->live.end()) {
      const auto& key = found->second;
      if (auto layout = key.layout.lock()) {
        if (key.width == width && key.wrap == wrap && key.size == size && key.rtl == rtl &&
            layout->original_text() == text) {
          impl->entries.reused();
          return layout;
        }
      } else
        impl->live.erase(found);
    }
  }
  Value result = system.shape_styled({text, width, wrap, size, rtl, runs});
  // Charge key and layout text, UTF-8 stops and estimated UTF-16 geometry.
  constexpr size_t per_stop = sizeof(size_t) + sizeof(uint32_t);
  size_t charge =
      sizeof(Impl::Item) + 2 * text.size() + per_stop * result->stops().size() + sizeof(gpui::TextRun) * runs.size();
  for (const auto& run : runs) {
    charge += run.family.size() + sizeof(gpui::FontFeature) * run.features.size();
    for (const auto& f : run.features)
      charge += f.tag.size();
  }
  if (charge <= byte_limit) {
    impl->remember(charge);
    impl->entries.insert({text, width, size, wrap, rtl, runs, result}, charge);
  }
  return result;
}
#ifdef GPUI_HAS_WINDOWS
namespace {
// DirectWrite owns two bounded generations. Start a fresh system after a
// sustained transition from many distinct requests to a small working set.
// Existing layouts keep their native resources independently.
class WindowsText final : public gpui::TextSystem {
  static constexpr size_t window = 64, busy = 128, quiet = 4;
  std::array<size_t, window> keys{};
  size_t used = 0, count = 0, pressure = 0;
  std::mutex mutex;
  std::shared_ptr<gpui::TextSystem> system = gpui::windows_text();

 public:
  bool uniform_ascii_rows() const noexcept override { return true; }
  std::unique_ptr<gpui::TextLayout> shape(
      const std::string& text, float width, bool wrap, float size, bool rtl) override {
    return shape_styled({text, width, wrap, size, rtl});
  }
  std::unique_ptr<gpui::TextLayout> shape_styled(const gpui::ShapingRequest& r) override {
    std::shared_ptr<gpui::TextSystem> current;
    {
      std::lock_guard lock(mutex);
      if (r.runs.empty()) {
        const auto key = std::hash<std::string>{}(r.text) ^ std::hash<float>{}(r.width) ^ std::hash<float>{}(r.size) ^
                         size_t(r.wrap) ^ (size_t(r.rtl) << 1);
        auto active = std::span(keys).first(used);
        if (std::ranges::find(active, key) == active.end())
          keys.at(used++) = key;
        if (++count == window) {
          const bool contract = used <= quiet && pressure >= busy;
          if (used > quiet)
            pressure = std::min(busy, pressure + used);
          count = used = 0;
          if (contract) {
            system = gpui::windows_text();
            pressure = 0;
          }
        }
      }
      current = system;
    }
    return current->shape_styled(r);
  }
};
}  // namespace
std::unique_ptr<gpui::TextSystem> adaptive_windows_text() {
  return std::make_unique<WindowsText>();
}

struct RendererCache::Impl {
  gpui::D3D11Renderer* renderer = nullptr;
  gpui::SpriteAtlas* managed = nullptr;
  detail::Demand demand;
  struct Key {
    std::string name;
    size_t touched;
  };
  std::list<Key> keys;
  CacheStats stats;
  size_t tick = 0, distinct = 0;
  explicit Impl(gpui::D3D11Renderer& r) : renderer(&r) {}
  explicit Impl(gpui::SpriteAtlas& atlas) : managed(&atlas) {
    if (atlas.texture_bytes() > sprite_bytes)
      throw std::length_error("atlas exceeds sprite budget");
  }
  void evict() {
    managed->remove(keys.back().name);
    keys.pop_back();
    ++stats.evictions;
  }
  void clear() {
    stats.evictions += keys.size();
    keys.clear();
    managed->clear();
  }
};
RendererCache::RendererCache(gpui::D3D11Renderer& r) : impl(std::make_unique<Impl>(r)) {}
RendererCache::RendererCache(gpui::SpriteAtlas& a) : impl(std::make_unique<Impl>(a)) {}
RendererCache::~RendererCache() {
  if (!impl->keys.empty())
    impl->clear();
}
CacheStats RendererCache::stats() const {
  auto result = impl->stats;
  result.entries = impl->keys.size();
  result.bytes = impl->managed ? impl->managed->texture_bytes() : 0;
  return result;
}
gpui::AtlasTile RendererCache::sprite(std::string key,
                                      gpui::TextureKind kind,
                                      const std::function<gpui::Bitmap()>& make) {
  auto& p = *impl;
  constexpr size_t key_limit = 4096;
  if (key.size() > key_limit)
    throw std::length_error("sprite key exceeds budget");
  if (p.renderer)
    p.managed = &p.renderer->sprite_atlas();
  auto& atlas = *p.managed;
  auto it = std::ranges::find(p.keys, key, &Impl::Key::name);
  if (it != p.keys.end() && atlas.contains(key)) {
    auto tile = atlas.insert(key, kind, make);
    ++p.stats.hits;
    constexpr size_t window = 32, quiet = 8;
    if (it->touched / window != p.tick / window)
      ++p.distinct;
    it->touched = p.tick++;
    p.keys.splice(p.keys.begin(), p.keys, it);
    if (p.tick % window == 0) {
      if (p.distinct <= quiet)
        while (p.keys.size() > std::max(size_t{1}, p.distinct))
          p.evict();
      p.distinct = 0;
    }
    return tile;
  }
  ++p.stats.misses;
  if (it != p.keys.end())
    p.keys.erase(it);
  auto image = make();
  if (!image)
    throw std::invalid_argument("empty sprite");
  const auto side = atlas.max_dimension();
  constexpr size_t channels = 4;
  const auto base = size_t(side) * side * channels;
  const auto extra = image->width > side || image->height > side ? image->bgra.size() : 0;
  if (extra > sprite_bytes - base)
    throw std::length_error("sprite exceeds atlas budget");
  if (atlas.contains(key))
    throw std::logic_error("unmanaged or recursive sprite");
  while (!p.keys.empty() && (p.keys.size() >= sprite_limit || atlas.texture_bytes() + extra > sprite_bytes))
    p.evict();
  if (atlas.texture_bytes() + extra > sprite_bytes)
    throw std::length_error("atlas already over budget");
  auto tile = atlas.insert(key, kind, [&] {
    return image;
  });
  // A packed atlas can roll over independently of the byte budget.
  if (!p.keys.empty() && !atlas.contains(p.keys.front().name)) {
    p.stats.evictions += p.keys.size();
    p.keys.clear();
  }
  p.keys.push_front({std::move(key), p.tick++});
  ++p.distinct;
  constexpr size_t window = 32;
  if (p.tick % window == 0)
    p.distinct = 0;
  return tile;
}
bool RendererCache::remove(std::string_view key) {
  auto it = std::ranges::find(impl->keys, key, &Impl::Key::name);
  if (it == impl->keys.end())
    return false;
  const auto removed = impl->managed->remove(key);
  impl->keys.erase(it);
  return removed;
}
void RendererCache::trim() {
  if (impl->renderer)
    impl->renderer->trim();
  if (!impl->keys.empty())
    impl->clear();
}
void RendererCache::begin_frame(size_t nodes) {
  if (impl->demand.smaller(nodes))
    trim();
}
void RendererCache::render_into(const gpui::Scene& scene, std::vector<unsigned char>& target, float scale) {
  if (!impl->renderer)
    throw std::logic_error("standalone atlas has no renderer");
  begin_frame(scene.nodes.size());
  impl->renderer->render_into(scene, target, scale);
}
#endif
}  // namespace gpui_kit
