#include "cppaint/widgets/menu_bar.hpp"

#include <algorithm>
#include <utility>

#include "cppaint/widgets/window.hpp"

namespace cppaint {

MenuBar::MenuBar() {
  active_popup_.on_closed = [this]() {
    if (open_menu_.has_value()) {
      open_menu_.reset();
      MarkPaintDirty();
    }
  };
}

MenuBar::~MenuBar() { CloseMenu(); }

size_t MenuBar::AddMenu(std::string title, std::vector<MenuItem> items) {
  menus_.push_back(
      TopMenu{.title = std::move(title), .items = std::move(items), .rect = {}});
  MarkLayoutDirty();
  MarkPaintDirty();
  return menus_.size() - 1;
}

void MenuBar::SetMenuItems(size_t menu_index, std::vector<MenuItem> items) {
  if (menu_index >= menus_.size()) {
    return;
  }
  menus_[menu_index].items = std::move(items);
  if (open_menu_.has_value() && *open_menu_ == menu_index) {
    OpenMenu(menu_index);
  }
}

void MenuBar::UpdateMenuRects(const MeasureContext* ctx) {
  float x = 4.0f;
  for (TopMenu& menu : menus_) {
    float text_w = static_cast<float>(menu.title.size()) * 8.0f;
    if (ctx != nullptr) {
      text_w = ctx->TextMeasurer()
                   .MeasureText(menu.title, ctx->CurrentTheme().DefaultFont(),
                                kUnbounded)
                   .width;
    }
    const float item_w = text_w + kItemPaddingX * 2.0f;
    menu.rect = {x, 0.0f, item_w, kBarHeight};
    x += item_w;
  }
}

std::optional<size_t> MenuBar::HitTestMenu(Point local_point) const {
  for (size_t i = 0; i < menus_.size(); ++i) {
    if (menus_[i].rect.Contains(local_point)) {
      return i;
    }
  }
  return std::nullopt;
}

void MenuBar::OpenMenu(size_t index) {
  if (index >= menus_.size()) {
    return;
  }
  Window* owner = OwnerWindow();
  if (owner == nullptr) {
    return;
  }

  active_popup_.SetItems(menus_[index].items);
  const Point anchor = LocalToWindow({menus_[index].rect.x, kBarHeight});
  active_popup_.ShowAt(*owner, anchor);
  open_menu_ = index;
  MarkPaintDirty();
}

void MenuBar::CloseMenu() {
  open_menu_.reset();
  active_popup_.Close();
  MarkPaintDirty();
}

EventResult MenuBar::OnMouseMove(const MouseEvent& event) {
  const auto hit = HitTestMenu(event.position);
  if (hit != hovered_menu_) {
    hovered_menu_ = hit;
    MarkPaintDirty();
    // Standard desktop menu behavior: hovering another top-level item while a
    // dropdown is open immediately switches to that dropdown.
    if (open_menu_.has_value() && hit.has_value() && *hit != *open_menu_) {
      OpenMenu(*hit);
    }
  }
  return EventResult::kHandled;
}

EventResult MenuBar::OnMouseDown(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  const auto hit = HitTestMenu(event.position);
  if (!hit.has_value()) {
    CloseMenu();
    return EventResult::kIgnored;
  }
  if (open_menu_.has_value() && *open_menu_ == *hit) {
    CloseMenu();
  } else {
    OpenMenu(*hit);
  }
  return EventResult::kHandled;
}

void MenuBar::OnMouseLeave() {
  Widget::OnMouseLeave();
  if (hovered_menu_.has_value()) {
    hovered_menu_.reset();
    MarkPaintDirty();
  }
}

EventResult MenuBar::OnKeyDown(const KeyEvent& event) {
  if (open_menu_.has_value() && event.key_code == key_code::kEscape) {
    CloseMenu();
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

SizeMetrics MenuBar::MeasureCore(const MeasureContext& ctx,
                                 Size /*available*/) {
  UpdateMenuRects(&ctx);
  float total_w = 8.0f;
  for (const auto& m : menus_) {
    total_w += m.rect.width;
  }
  return {
      .min = {total_w, kBarHeight},
      .preferred = {total_w, kBarHeight},
      .max = {kUnbounded, kBarHeight},
  };
}

void MenuBar::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  ctx.FillRect(local, theme.bg_control);
  ctx.DrawLine({0.0f, local.height - 1.0f},
               {local.width, local.height - 1.0f}, theme.border, 1.0f);

  const FontDesc font = theme.DefaultFont();
  for (size_t i = 0; i < menus_.size(); ++i) {
    const TopMenu& menu = menus_[i];
    const bool is_open = open_menu_.has_value() && *open_menu_ == i;
    const bool is_hovered = hovered_menu_.has_value() && *hovered_menu_ == i;

    if (is_open) {
      Color open_bg = theme.accent;
      open_bg.a = 0.28f;
      ctx.FillRoundedRect(menu.rect.Deflate({1.0f, 2.0f, 1.0f, 3.0f}), 4.0f,
                          open_bg);
    } else if (is_hovered) {
      ctx.FillRoundedRect(menu.rect.Deflate({1.0f, 2.0f, 1.0f, 3.0f}), 4.0f,
                          theme.bg_hover);
    }

    ctx.DrawString(menu.title, menu.rect, font, theme.text_primary,
                   TextAlignment::kCenter, TextAlignment::kCenter,
                   TextOverflow::kEllipsis);
  }
}

}  // namespace cppaint
