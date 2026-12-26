#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

// Pure header-only tab strip (does NOT own content widgets). Ideal for
// switching modes (e.g. Slice / Rig / Animate / Export) over a shared Canvas.
class TabBar : public Widget {
 public:
  TabBar();

  size_t AddTab(std::string title);
  void RemoveTab(size_t index);
  void ClearTabs();
  size_t TabCount() const { return tabs_.size(); }

  void SetSelectedIndex(size_t index);
  std::optional<size_t> SelectedIndex() const { return selected_index_; }

  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseDown(const MouseEvent& event) override;
  void OnMouseLeave() override;
  EventResult OnKeyDown(const KeyEvent& event) override;

  std::function<void(size_t)> on_tab_changed;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  struct TabItem {
    std::string title;
    Rect rect{};
  };

  void UpdateTabRects(const MeasureContext* ctx);
  std::optional<size_t> HitTestTab(Point local_point) const;

  static constexpr float kTabBarHeight = 32.0f;
  static constexpr float kTabPaddingX = 16.0f;

  std::vector<TabItem> tabs_;
  std::optional<size_t> selected_index_;
  std::optional<size_t> hovered_tab_;
};

}  // namespace cppaint
