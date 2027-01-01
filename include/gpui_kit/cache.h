#pragma once
#include <gpui/text.h>
#ifdef GPUI_HAS_WINDOWS
namespace gpui {
class D3D11Renderer;
class SpriteAtlas;
struct AtlasTile;
enum class TextureKind;
}  // namespace gpui
#endif
namespace gpui_kit {
struct CacheStats {
  size_t entries = 0, bytes = 0, hits = 0, misses = 0, evictions = 0;
};
// A bounded owner of reusable layouts. Active views own their own references.
class TextCache {
  struct Impl;
  std::unique_ptr<Impl> impl;

 public:
  static constexpr size_t entry_limit = 128, byte_limit = 4 * 1024 * 1024;
  explicit TextCache(gpui::TextSystem&, size_t capacity = entry_limit);
  ~TextCache();
  TextCache(const TextCache&) = delete;
  TextCache& operator=(const TextCache&) = delete;
  TextCache(TextCache&&) = delete;
  TextCache& operator=(TextCache&&) = delete;
  using Value = gpui::LayoutCache::Value;
  Value styled(const std::string&, float width, bool wrap, float size, bool rtl, const std::vector<gpui::TextRun>&);
  Value shape(const std::string& text,
              float width,
              bool wrap = true,
              float size = gpui::uiDefaults::fontSize,
              bool rtl = false) {
    return styled(text, width, wrap, size, rtl, {});
  }
  Value layout_line(const std::string& text, float size = gpui::uiDefaults::fontSize, bool rtl = false) {
    constexpr auto unbounded = 1000000.f;
    return shape(text, unbounded, false, size, rtl);
  }
  CacheStats stats() const;
  size_t size() const { return stats().entries; }
  void clear();
  void trim(size_t keep);
};
// A borrowed cache for one flow operation. The caller retains ownership.
class LayoutSource {
  gpui::LayoutCache* host = nullptr;
  TextCache* kit = nullptr;

 public:
  LayoutSource(gpui::LayoutCache& source) : host(&source) {}
  LayoutSource(TextCache& source) : kit(&source) {}
  gpui::LayoutCache::Value styled(const std::string& text,
                                  float width,
                                  bool wrap,
                                  float size,
                                  bool rtl,
                                  const std::vector<gpui::TextRun>& runs) const {
    return kit ? kit->styled(text, width, wrap, size, rtl, runs) : host->styled(text, width, wrap, size, rtl, runs);
  }
  void trim(size_t keep) const {
    if (kit)
      kit->trim(keep);
  }
};
#ifdef GPUI_HAS_WINDOWS
// Owns the Windows text system so reduced demand can release old generations.
std::unique_ptr<gpui::TextSystem> adaptive_windows_text();
// Use one per renderer, on its owner thread. Reacquire tiles after eviction.
class RendererCache {
  struct Impl;
  std::unique_ptr<Impl> impl;

 public:
  static constexpr size_t sprite_limit = 256, sprite_bytes = 16 * 1024 * 1024;
  explicit RendererCache(gpui::D3D11Renderer&);
  // For a standalone atlas only sprite management and trimming are available.
  explicit RendererCache(gpui::SpriteAtlas&);
  ~RendererCache();
  RendererCache(const RendererCache&) = delete;
  RendererCache& operator=(const RendererCache&) = delete;
  RendererCache(RendererCache&&) = delete;
  RendererCache& operator=(RendererCache&&) = delete;
  gpui::AtlasTile sprite(std::string key, gpui::TextureKind, const std::function<gpui::Bitmap()>&);
  bool remove(std::string_view key);
  CacheStats stats() const;
  // Call before acquiring tiles for a frame, or use render_into for direct scenes.
  void begin_frame(size_t nodes);
  void render_into(const gpui::Scene&, std::vector<unsigned char>&, float scale = 1);
  void trim();
};
#endif
}  // namespace gpui_kit
