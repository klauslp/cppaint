#include "cppaint/widgets/tab_bar.hpp"

#include <algorithm>
#include <utility>

namespace cppaint {

TabBar::TabBar() { SetFocusable(true); }

size_t TabBar::AddTab(std::string title) {
  tabs_.push_back(TabItem{.title = std::move(title), .rect = {}});
  if (!selected_index_.has_value()) {
    selected_index_ = 0;
  }
  MarkLayoutDirty();
  MarkPaintDirty();
  return tabs_.size() - 1;
}

void TabBar::RemoveTab(size_t index) {
  if (index >= tabs_.size()) {
    return;
  }
  tabs_.erase(tabs_.begin() + static_cast<std::ptrdiff_t>(index));
  if (tabs_.empty()) {
    selected_index_.reset();
  } else if (selected_index_.has_value()) {
    if (*selected_index_ >= tabs_.size()) {
      selected_index_ = tabs_.size() - 1;
    } else if (*selected_index_ > index) {
      selected_index_ = *selected_index_ - 1;
    }
  }
  MarkLayoutDirty();
  MarkPaintDirty();
}

void TabBar::ClearTabs() {
  tabs_.clear();
  selected_index_.reset();
  hovered_tab_.reset();
  MarkLayoutDirty();
  MarkPaintDirty();
}

void TabBar::SetSelectedIndex(size_t index) {
  if (index >= tabs_.size()) {
    return;
  }
  if (selected_index_.has_value() && *selected_index_ == index) {
    return;
  }
  selected_index_ = index;
  MarkPaintDirty();
  if (on_tab_changed) {
    on_tab_changed(index);
  }
}

void TabBar::UpdateTabRects(const MeasureContext* ctx) {
  float x = 4.0f;
  for (TabItem& tab : tabs_) {
    float text_w = static_cast<float>(tab.title.size()) * 8.0f;
    if (ctx != nullptr) {
      text_w = ctx->TextMeasurer()
                   .MeasureText(tab.title, ctx->CurrentTheme().DefaultFont(),
                                kUnbounded)
                   .width;
    }
    const float w = std::max(60.0f, text_w + kTabPaddingX * 2.0f);
    tab.rect = {x, 0.0f, w, kTabBarHeight};
    x += w + 2.0f;
  }
}

std::optional<size_t> TabBar::HitTestTab(Point local_point) const {
  for (size_t i = 0; i < tabs_.size(); ++i) {
    if (tabs_[i].rect.Contains(local_point)) {
      return i;
    }
  }
  return std::nullopt;
}

EventResult TabBar::OnMouseMove(const MouseEvent& event) {
  const auto hit = HitTestTab(event.position);
  if (hit != hovered_tab_) {
    hovered_tab_ = hit;
    MarkPaintDirty();
  }
  return hit.has_value() ? EventResult::kHandled : EventResult::kIgnored;
}

EventResult TabBar::OnMouseDown(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  if (const auto hit = HitTestTab(event.position)) {
    SetSelectedIndex(*hit);
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

void TabBar::OnMouseLeave() {
  Widget::OnMouseLeave();
  if (hovered_tab_.has_value()) {
    hovered_tab_.reset();
    MarkPaintDirty();
  }
}

EventResult TabBar::OnKeyDown(const KeyEvent& event) {
  if (tabs_.empty() || !selected_index_.has_value()) {
    return EventResult::kIgnored;
  }
  if (event.key_code == key_code::kRight) {
    SetSelectedIndex((*selected_index_ + 1) % tabs_.size());
    return EventResult::kHandled;
  }
  if (event.key_code == key_code::kLeft) {
    SetSelectedIndex(*selected_index_ == 0 ? tabs_.size() - 1
                                           : *selected_index_ - 1);
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

SizeMetrics TabBar::MeasureCore(const MeasureContext& ctx, Size /*available*/) {
  UpdateTabRects(&ctx);
  float total_w = 8.0f;
  for (const auto& t : tabs_) {
    total_w += t.rect.width + 2.0f;
  }
  return {
      .min = {total_w, kTabBarHeight},
      .preferred = {total_w, kTabBarHeight},
      .max = {kUnbounded, kTabBarHeight},
  };
}

void TabBar::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  ctx.FillRect(local, theme.bg_window);
  ctx.DrawLine({0.0f, local.height - 1.0f},
               {local.width, local.height - 1.0f}, theme.border, 1.0f);

  const FontDesc font = theme.DefaultFont();
  FontDesc active_font = font;
  active_font.weight = FontWeight::kSemiBold;

  for (size_t i = 0; i < tabs_.size(); ++i) {
    const TabItem& tab = tabs_[i];
    const bool active = selected_index_.has_value() && *selected_index_ == i;
    const bool hovered = hovered_tab_.has_value() && *hovered_tab_ == i;
    const Rect pill = tab.rect.Deflate({0.0f, 3.0f, 0.0f, 1.0f});

    if (active || hovered) {
      WidgetState tab_state{};
      tab_state.hovered = hovered;
      StyleOverride tab_style = style_override_;
      tab_style.corner_radius = std::min(theme.corner_radius, 5.0f);
      if (!active && hovered) {
        tab_style.background = theme.bg_hover;
        tab_style.border = Color{0.0f, 0.0f, 0.0f, 0.0f};
      }
      SurfacePainter().PaintControl(ctx, pill, tab_state, tab_style,
                                    ControlVariant::kTab);
      if (active) {
        ctx.FillRect({pill.x + 6.0f, local.height - 3.0f,
                      std::max(0.0f, pill.width - 12.0f), 2.5f},
                     theme.accent);
      }
    }

    ctx.DrawString(tab.title, pill, active ? active_font : font,
                   active ? theme.text_primary : theme.text_disabled,
                   TextAlignment::kCenter, TextAlignment::kCenter,
                   TextOverflow::kEllipsis);
  }
}

}  // namespace cppaint
