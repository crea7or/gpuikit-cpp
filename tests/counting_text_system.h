#pragma once
#include <gpui_kit/kit.h>
namespace kit_test {
struct CountingTextSystem final : gpui::TextSystem {
  std::reference_wrapper<gpui::TextSystem> native;
  size_t calls = 0;
  bool deferred = false;
  std::unique_ptr<gpui::TextLayout> shape_styled(const gpui::ShapingRequest& request) override {
    ++calls;
    return native.get().shape_styled(request);
  }
  explicit CountingTextSystem(gpui::TextSystem& base) : native(base) {}
  bool uniform_ascii_rows() const noexcept override { return deferred && native.get().uniform_ascii_rows(); }
  std::unique_ptr<gpui::TextLayout> shape(
      const std::string& text, float width, bool wrap, float size, bool rtl) override {
    ++calls;
    return native.get().shape(text, width, wrap, size, rtl);
  }
};
}  // namespace kit_test
