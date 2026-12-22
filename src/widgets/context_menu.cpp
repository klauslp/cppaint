#include "cppaint/widgets/context_menu.hpp"

#include <algorithm>
#include <utility>

#include "cppaint/widgets/widget.hpp"
#include "cppaint/widgets/window.hpp"

namespace cppaint {

class ContextMenu::MenuListWidget : public Widget {
 public:
  MenuListWidget(std::vector<MenuItem>& items,
                 std::function<void(size_t)> on_pick)
      : items_(items), on_pick_(std::move(on_pick)) {}

  EventResult OnMouseMove(const MouseEvent& event) override {
    const int idx = HitIndex(event.position.y);
    if (idx != hovered_index_) {
      hovered_index_ = idx;
      MarkPaintDirty();
    }
    return EventResult::kHandled;
  }

  void OnMouseLeave() override {
    Widget::OnMouseLeave();
    if (hovered_index_ != -1) {
      hovered_index_ = -1;
      MarkPaintDirty();
    }
  }

  EventResult OnMouseDown(const MouseEvent& event) override {
    if (event.button != MouseButton::kLeft) {
      return EventResult::kIgnored;
    }
    const int idx = HitIndex(event.position.y);
    if (idx >= 0 && static_cast<size_t>(idx) < items_.size()) {
      const MenuItem& item = items_[static_cast<size_t>(idx)];
      if (!item.separator && item.enabled && on_pick_) {
        on_pick_(static_cast<size_t>(idx));
      }
    }
    return EventResult::kHandled;
  }

 protected:
  SizeMetrics MeasureCore(const MeasureContext& /*ctx*/,
                          Size available) override {
    float total_h = 2.0f;
    for (const auto& item : items_) {
      total_h += item.separator ? kSeparatorHeight : kItemHeight;
    }
    return {
        .min = {available.width, available.height},
        .preferred = {kMenuWidth, total_h},
        .max = {kUnbounded, kUnbounded},
    };
  }

  void PaintSelf(IRenderContext& ctx) override {
    const Theme& theme = ctx.CurrentTheme();
    const Rect local = bounds_.LocalRect();

    ctx.FillRect(local, theme.bg_control);
    ctx.StrokeRect(local, theme.border, 1.0f);

    const FontDesc font = theme.DefaultFont();
    FontDesc shortcut_font = font;
    shortcut_font.size = std::max(11.0f, font.size - 1.5f);

    float y = 1.0f;
    for (size_t i = 0; i < items_.size(); ++i) {
      const MenuItem& item = items_[i];
      if (item.separator) {
        const float line_y = y + kSeparatorHeight * 0.5f;
        ctx.DrawLine({8.0f, line_y}, {local.width - 8.0f, line_y}, theme.border,
                     1.0f);
        y += kSeparatorHeight;
        continue;
      }

      const Rect row{1.0f, y, std::max(0.0f, local.width - 2.0f), kItemHeight};
      if (static_cast<int>(i) == hovered_index_ && item.enabled) {
        ctx.FillRect(row, theme.bg_hover);
      }

      const Color text_color =
          item.enabled ? theme.text_primary : theme.text_disabled;

      if (item.checkable && item.checked) {
        const Point p1{row.x + 8.0f, row.y + 14.5f};
        const Point p2{row.x + 11.5f, row.y + 18.0f};
        const Point p3{row.x + 18.0f, row.y + 10.0f};
        ctx.DrawLine(p1, p2, theme.accent, 2.0f);
        ctx.DrawLine(p2, p3, theme.accent, 2.0f);
      }

      const float left_inset = 26.0f;
      const float right_inset = item.shortcut.empty() ? 10.0f : 72.0f;
      const Rect label_rect{
          row.x + left_inset, row.y,
          std::max(0.0f, row.width - left_inset - right_inset), row.height};
      ctx.DrawString(item.label, label_rect, font, text_color,
                     TextAlignment::kLeading, TextAlignment::kCenter,
                     TextOverflow::kEllipsis);

      if (!item.shortcut.empty()) {
        const Rect sc_rect{row.Right() - 70.0f, row.y, 60.0f, row.height};
        ctx.DrawString(item.shortcut, sc_rect, shortcut_font,
                       theme.text_disabled, TextAlignment::kTrailing,
                       TextAlignment::kCenter, TextOverflow::kClip);
      }

      y += kItemHeight;
    }
  }

 private:
  int HitIndex(float y_pos) const {
    float y = 1.0f;
    for (size_t i = 0; i < items_.size(); ++i) {
      const float h = items_[i].separator ? kSeparatorHeight : kItemHeight;
      if (y_pos >= y && y_pos < y + h) {
        if (items_[i].separator || !items_[i].enabled) {
          return -1;
        }
        return static_cast<int>(i);
      }
      y += h;
    }
    return -1;
  }

  std::vector<MenuItem>& items_;
  std::function<void(size_t)> on_pick_;
  int hovered_index_ = -1;
};

ContextMenu::ContextMenu() = default;

ContextMenu::~ContextMenu() { Close(); }

void ContextMenu::AddItem(std::string label, std::function<void()> on_click) {
  items_.push_back(MenuItem{.label = std::move(label),
                            .on_click = std::move(on_click)});
}

void ContextMenu::AddItem(MenuItem item) { items_.push_back(std::move(item)); }

void ContextMenu::AddSeparator() { items_.push_back(MenuItem::Separator()); }

void ContextMenu::SetItems(std::vector<MenuItem> items) {
  Close();
  items_ = std::move(items);
}

void ContextMenu::Clear() {
  Close();
  items_.clear();
}

float ContextMenu::ComputePopupHeight() const {
  float total_h = 2.0f;
  for (const auto& item : items_) {
    total_h += item.separator ? kSeparatorHeight : kItemHeight;
  }
  return total_h;
}

void ContextMenu::ShowAt(Window& owner, Point window_dip) {
  Close();
  if (items_.empty()) {
    return;
  }

  owner_ = &owner;
  const Point screen_pt = owner.ClientToScreen(window_dip);
  const Rect anchor_screen{screen_pt.x, screen_pt.y, 0.0f, 0.0f};
  const Size popup_size{kMenuWidth, ComputePopupHeight()};

  popup_window_ = std::make_unique<Window>(owner.PlatformFactory(), &owner,
                                           anchor_screen, popup_size);
  list_widget_ = std::make_unique<MenuListWidget>(
      items_, [this](size_t index) {
        std::function<void()> action;
        if (index < items_.size()) {
          if (items_[index].checkable) {
            items_[index].checked = !items_[index].checked;
          }
          action = items_[index].on_click;
        }
        // Defer BOTH Close() and action() via the UI dispatcher so
        // MenuListWidget::OnMouseDown and popup_window_->OnMouseDown finish
        // unwinding before action() can mutate MenuBar/ContextMenu (Issue #6).
        if (owner_ != nullptr) {
          owner_->Post([this, action = std::move(action)]() mutable {
            Close();
            if (action) {
              action();
            }
          });
        } else {
          Close();
          if (action) {
            action();
          }
        }
      });

  popup_window_->SetRoot(list_widget_.get());
  popup_window_->Show();
  owner.on_before_mouse_down = [this]() { Close(); };
}

void ContextMenu::Close() {
  const bool was_open = (popup_window_ != nullptr);
  if (owner_ != nullptr) {
    owner_->on_before_mouse_down = nullptr;
    owner_ = nullptr;
  }
  if (popup_window_) {
    popup_window_->SetRoot(nullptr);
    popup_window_.reset();
  }
  list_widget_.reset();
  if (was_open && on_closed) {
    on_closed();
  }
}

}  // namespace cppaint
