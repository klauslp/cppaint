#include "cppaint/widgets/tab_control.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cppaint {

TabControl::TabControl() { SetFocusable(true); }

size_t TabControl::AddTab(std::string title, Widget& content) {
  tabs_.push_back(TabEntry{.title = std::move(title),
                           .content = &content,
                           .header_rect = {}});
  AddChild(content);
  if (!selected_index_.has_value()) {
    selected_index_ = 0;
  }
  SyncVisibility();
  MarkLayoutDirty();
  MarkPaintDirty();
  return tabs_.size() - 1;
}

void TabControl::RemoveTab(size_t index) {
  if (index >= tabs_.size()) {
    return;
  }
  Widget* content = tabs_[index].content;
  if (content != nullptr) {
    RemoveChild(*content);
  }
}

void TabControl::OnChildRemoved(Widget* child) {
  auto it = std::find_if(tabs_.begin(), tabs_.end(),
                         [child](const TabEntry& e) { return e.content == child; });
  if (it == tabs_.end()) {
    return;
  }
  const size_t removed_idx = static_cast<size_t>(it - tabs_.begin());
  tabs_.erase(it);

  if (tabs_.empty()) {
    selected_index_.reset();
  } else if (selected_index_.has_value()) {
    if (*selected_index_ >= tabs_.size()) {
      selected_index_ = tabs_.size() - 1;
    } else if (*selected_index_ > removed_idx) {
      selected_index_ = *selected_index_ - 1;
    }
  }
  SyncVisibility();
  MarkLayoutDirty();
  MarkPaintDirty();
}

void TabControl::SetSelectedIndex(size_t index) {
  if (index >= tabs_.size()) {
    return;
  }
  if (selected_index_.has_value() && *selected_index_ == index) {
    return;
  }
  selected_index_ = index;
  SyncVisibility();
  MarkLayoutDirty();
  MarkPaintDirty();
  if (on_tab_changed) {
    on_tab_changed(index);
  }
}

void TabControl::SyncVisibility() {
  for (size_t i = 0; i < tabs_.size(); ++i) {
    const bool active = selected_index_.has_value() && *selected_index_ == i;
    if (tabs_[i].content != nullptr) {
      tabs_[i].content->SetVisible(active);
    }
  }
}

void TabControl::UpdateHeaderRects(const MeasureContext* ctx) {
  float x = 4.0f;
  for (TabEntry& tab : tabs_) {
    float text_w = static_cast<float>(tab.title.size()) * 8.0f;
    if (ctx != nullptr) {
      text_w = ctx->TextMeasurer()
                   .MeasureText(tab.title, ctx->CurrentTheme().DefaultFont(),
                                kUnbounded)
                   .width;
    }
    const float w = std::max(64.0f, text_w + kTabPaddingX * 2.0f);
    tab.header_rect = {x, 0.0f, w, kTabBarHeight};
    x += w + 2.0f;
  }
}

std::optional<size_t> TabControl::HitTestTab(Point local_point) const {
  if (local_point.y < 0.0f || local_point.y >= kTabBarHeight) {
    return std::nullopt;
  }
  for (size_t i = 0; i < tabs_.size(); ++i) {
    if (tabs_[i].header_rect.Contains(local_point)) {
      return i;
    }
  }
  return std::nullopt;
}

SizeMetrics TabControl::MeasureCore(const MeasureContext& ctx, Size available) {
  UpdateHeaderRects(&ctx);

  Size content_pref{200.0f, 120.0f};
  if (selected_index_.has_value() && *selected_index_ < tabs_.size()) {
    Widget* active = tabs_[*selected_index_].content;
    if (active != nullptr) {
      const float body_h =
          std::isfinite(available.height)
              ? std::max(0.0f, available.height - kTabBarHeight)
              : kUnbounded;
      const SizeMetrics cm = active->Measure(ctx, {available.width, body_h});
      content_pref = cm.preferred;
    }
  }

  return {
      .min = {120.0f, kTabBarHeight + 40.0f},
      .preferred = {content_pref.width, kTabBarHeight + content_pref.height},
      .max = {kUnbounded, kUnbounded},
  };
}

void TabControl::Arrange(Rect bounds) {
  bounds_ = bounds;
  if (selected_index_.has_value() && *selected_index_ < tabs_.size()) {
    Widget* active = tabs_[*selected_index_].content;
    if (active != nullptr && active->IsVisible()) {
      active->Arrange({0.0f, kTabBarHeight, bounds.width,
                       std::max(0.0f, bounds.height - kTabBarHeight)});
    }
  }
}

EventResult TabControl::OnMouseMove(const MouseEvent& event) {
  const auto hit = HitTestTab(event.position);
  if (hit != hovered_tab_) {
    hovered_tab_ = hit;
    MarkPaintDirty();
  }
  return hit.has_value() ? EventResult::kHandled : EventResult::kIgnored;
}

EventResult TabControl::OnMouseDown(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  if (const auto hit = HitTestTab(event.position)) {
    SetSelectedIndex(*hit);
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

void TabControl::OnMouseLeave() {
  Widget::OnMouseLeave();
  if (hovered_tab_.has_value()) {
    hovered_tab_.reset();
    MarkPaintDirty();
  }
}

EventResult TabControl::OnKeyDown(const KeyEvent& event) {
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

void TabControl::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  // Tab bar strip background & bottom divider.
  ctx.FillRect({0.0f, 0.0f, local.width, kTabBarHeight}, theme.bg_window);
  ctx.DrawLine({0.0f, kTabBarHeight - 1.0f},
               {local.width, kTabBarHeight - 1.0f}, theme.border, 1.0f);

  const FontDesc font = theme.DefaultFont();
  FontDesc active_font = font;
  active_font.weight = FontWeight::kSemiBold;

  for (size_t i = 0; i < tabs_.size(); ++i) {
    const TabEntry& tab = tabs_[i];
    const bool active = selected_index_.has_value() && *selected_index_ == i;
    const bool hovered = hovered_tab_.has_value() && *hovered_tab_ == i;

    const Rect pill = tab.header_rect.Deflate({0.0f, 3.0f, 0.0f, 1.0f});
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
        // Accent underline indicator for active tab.
        ctx.FillRect({pill.x + 6.0f, kTabBarHeight - 3.0f,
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
