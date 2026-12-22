#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

// Multi-page tab container with a top tab strip. Only the selected tab's
// content widget is visible and receives layout and input events.
class TabControl : public Widget {
 public:
  TabControl();

  size_t AddTab(std::string title, Widget& content);
  void RemoveTab(size_t index);
  size_t TabCount() const { return tabs_.size(); }

  void SetSelectedIndex(size_t index);
  std::optional<size_t> SelectedIndex() const { return selected_index_; }

  void Arrange(Rect bounds) override;
  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseDown(const MouseEvent& event) override;
  void OnMouseLeave() override;
  EventResult OnKeyDown(const KeyEvent& event) override;

  std::function<void(size_t)> on_tab_changed;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;
  void OnChildRemoved(Widget* child) override;

 private:
  struct TabEntry {
    std::string title;
    Widget* content = nullptr;
    Rect header_rect{};
  };

  void SyncVisibility();
  void UpdateHeaderRects(const MeasureContext* ctx);
  std::optional<size_t> HitTestTab(Point local_point) const;

  static constexpr float kTabBarHeight = 32.0f;
  static constexpr float kTabPaddingX = 16.0f;

  std::vector<TabEntry> tabs_;
  std::optional<size_t> selected_index_;
  std::optional<size_t> hovered_tab_;
};

}  // namespace cppaint
