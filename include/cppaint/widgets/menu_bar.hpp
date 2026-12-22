#pragma once

#include <optional>
#include <string>
#include <vector>

#include "cppaint/widgets/context_menu.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

// Classic desktop top MenuBar (e.g., File / Edit / View / Help) with unclipped
// WS_POPUP dropdowns and hover-switching while a menu is open.
class MenuBar : public Widget {
 public:
  MenuBar();
  ~MenuBar() override;

  size_t AddMenu(std::string title, std::vector<MenuItem> items);
  void SetMenuItems(size_t menu_index, std::vector<MenuItem> items);
  size_t MenuCount() const { return menus_.size(); }

  void OpenMenu(size_t index);
  void CloseMenu();
  std::optional<size_t> OpenMenuIndex() const { return open_menu_; }

  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseDown(const MouseEvent& event) override;
  void OnMouseLeave() override;
  EventResult OnKeyDown(const KeyEvent& event) override;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  struct TopMenu {
    std::string title;
    std::vector<MenuItem> items;
    Rect rect{};
  };

  void UpdateMenuRects(const MeasureContext* ctx);
  std::optional<size_t> HitTestMenu(Point local_point) const;

  static constexpr float kBarHeight = 28.0f;
  static constexpr float kItemPaddingX = 12.0f;

  std::vector<TopMenu> menus_;
  std::optional<size_t> hovered_menu_;
  std::optional<size_t> open_menu_;
  ContextMenu active_popup_;
};

}  // namespace cppaint
