#include "cppaint/widgets/combo_box.hpp"

#include <algorithm>
#include <utility>

#include "cppaint/widgets/window.hpp"

namespace cppaint {

class ComboBox::PopupListWidget : public Widget {
 public:
  PopupListWidget(const std::vector<std::string>& items,
                  std::optional<size_t> selected,
                  std::function<void(size_t)> on_pick)
      : items_(items), selected_(selected), on_pick_(std::move(on_pick)) {}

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
    if (idx >= 0 && static_cast<size_t>(idx) < items_.size() && on_pick_) {
      on_pick_(static_cast<size_t>(idx));
    }
    return EventResult::kHandled;
  }

 protected:
  SizeMetrics MeasureCore(const MeasureContext& /*ctx*/, Size available) override {
    return {
        .min = {available.width, available.height},
        .preferred = {available.width,
                      static_cast<float>(items_.size()) * kItemHeight},
        .max = {kUnbounded, kUnbounded},
    };
  }

  void PaintSelf(IRenderContext& ctx) override {
    const Theme& theme = ctx.CurrentTheme();
    const Rect local = bounds_.LocalRect();

    ctx.FillRect(local, theme.bg_control);
    ctx.StrokeRect(local, theme.border, 1.0f);

    const FontDesc font = theme.DefaultFont();
    for (size_t i = 0; i < items_.size(); ++i) {
      const Rect row{1.0f, 1.0f + static_cast<float>(i) * kItemHeight,
                     std::max(0.0f, local.width - 2.0f), kItemHeight};
      if (static_cast<int>(i) == hovered_index_) {
        ctx.FillRect(row, theme.bg_hover);
      } else if (selected_.has_value() && *selected_ == i) {
        Color sel = theme.accent;
        sel.a = 0.25f;
        ctx.FillRect(row, sel);
      }
      const Rect text_rect = row.Deflate({8.0f, 0.0f, 8.0f, 0.0f});
      ctx.DrawString(items_[i], text_rect, font, theme.text_primary,
                     TextAlignment::kLeading, TextAlignment::kCenter,
                     TextOverflow::kEllipsis);
    }
  }

 private:
  int HitIndex(float y) const {
    if (y < 1.0f) {
      return -1;
    }
    const int idx = static_cast<int>((y - 1.0f) / kItemHeight);
    if (idx < 0 || static_cast<size_t>(idx) >= items_.size()) {
      return -1;
    }
    return idx;
  }

  const std::vector<std::string>& items_;
  std::optional<size_t> selected_;
  std::function<void(size_t)> on_pick_;
  int hovered_index_ = -1;
};

ComboBox::ComboBox() { SetFocusable(true); }

ComboBox::~ComboBox() { ClosePopup(); }

void ComboBox::SetItems(std::vector<std::string> items) {
  ClosePopup();
  items_ = std::move(items);
  if (selected_index_.has_value() && *selected_index_ >= items_.size()) {
    selected_index_.reset();
  }
  MarkLayoutDirty();
  MarkPaintDirty();
}

void ComboBox::SetSelectedIndex(std::optional<size_t> index) {
  if (index.has_value() && *index >= items_.size()) {
    return;
  }
  if (selected_index_ == index) {
    return;
  }
  selected_index_ = index;
  MarkPaintDirty();
}

std::string_view ComboBox::SelectedText() const {
  if (selected_index_.has_value() && *selected_index_ < items_.size()) {
    return items_[*selected_index_];
  }
  return {};
}

void ComboBox::SetPlaceholder(std::string placeholder) {
  placeholder_ = std::move(placeholder);
  MarkPaintDirty();
}

void ComboBox::OpenPopup() {
  if (IsPopupOpen() || items_.empty() || state_.disabled) {
    return;
  }
  Window* owner = OwnerWindow();
  if (owner == nullptr) {
    return;
  }

  const Point win_origin = LocalToWindow({0.0f, 0.0f});
  const Point screen_origin = owner->ClientToScreen(win_origin);
  const Rect anchor_screen{screen_origin.x, screen_origin.y, bounds_.width,
                           bounds_.height};

  const float popup_h =
      std::min(kMaxPopupHeight, static_cast<float>(items_.size()) * kItemHeight + 2.0f);
  const Size popup_size{std::max(bounds_.width, 120.0f), popup_h};

  popup_window_ = std::make_unique<Window>(owner->PlatformFactory(), owner,
                                           anchor_screen, popup_size);
  popup_list_ = std::make_unique<PopupListWidget>(
      items_, selected_index_, [this](size_t idx) { SelectFromPopup(idx); });
  popup_window_->SetRoot(popup_list_.get());
  popup_window_->Show();

  // Dismiss popup if user clicks elsewhere in the owner window.
  owner->on_before_mouse_down = [this]() { ClosePopup(); };
  MarkPaintDirty();
}

void ComboBox::ClosePopup() {
  if (Window* owner = OwnerWindow()) {
    owner->on_before_mouse_down = nullptr;
  }
  if (popup_window_) {
    popup_window_->SetRoot(nullptr);
    popup_window_.reset();
  }
  popup_list_.reset();
  MarkPaintDirty();
}

void ComboBox::SelectFromPopup(size_t index) {
  const bool changed = (!selected_index_.has_value() || *selected_index_ != index);
  selected_index_ = index;
  // Defer popup teardown via UI dispatcher so we don't destroy the popup Window
  // while inside its own OnMouseDown stack frame.
  if (Window* owner = OwnerWindow()) {
    owner->Post([this]() { ClosePopup(); });
  } else {
    ClosePopup();
  }
  MarkPaintDirty();
  if (changed && on_selection_changed) {
    on_selection_changed(index);
  }
}

EventResult ComboBox::OnMouseDown(const MouseEvent& event) {
  if (state_.disabled || event.button != MouseButton::kLeft) {
    return EventResult::kIgnored;
  }
  if (IsPopupOpen()) {
    ClosePopup();
  } else {
    OpenPopup();
  }
  return EventResult::kHandled;
}

EventResult ComboBox::OnKeyDown(const KeyEvent& event) {
  if (state_.disabled) {
    return EventResult::kIgnored;
  }
  switch (event.key_code) {
    case key_code::kEscape:
      if (IsPopupOpen()) {
        ClosePopup();
        return EventResult::kHandled;
      }
      return EventResult::kIgnored;
    case key_code::kSpace:
    case key_code::kEnter:
      if (IsPopupOpen()) {
        ClosePopup();
      } else {
        OpenPopup();
      }
      return EventResult::kHandled;
    case key_code::kDown:
      if (!items_.empty()) {
        const size_t next =
            selected_index_.has_value()
                ? std::min(*selected_index_ + 1, items_.size() - 1)
                : 0;
        if (!selected_index_.has_value() || *selected_index_ != next) {
          selected_index_ = next;
          MarkPaintDirty();
          if (on_selection_changed) {
            on_selection_changed(next);
          }
        }
        return EventResult::kHandled;
      }
      return EventResult::kIgnored;
    case key_code::kUp:
      if (!items_.empty() && selected_index_.has_value() &&
          *selected_index_ > 0) {
        selected_index_ = *selected_index_ - 1;
        MarkPaintDirty();
        if (on_selection_changed) {
          on_selection_changed(*selected_index_);
        }
        return EventResult::kHandled;
      }
      return EventResult::kIgnored;
    default:
      return EventResult::kIgnored;
  }
}

void ComboBox::OnFocusLost() {
  Widget::OnFocusLost();
  ClosePopup();
}

SizeMetrics ComboBox::MeasureCore(const MeasureContext& ctx,
                                  Size /*available*/) {
  const Theme& theme = ctx.CurrentTheme();
  const Size line =
      ctx.TextMeasurer().MeasureText("Mg", theme.DefaultFont(), kUnbounded);
  const float height = line.height + theme.padding_y * 2.0f;
  return {
      .min = {100.0f, height},
      .preferred = {180.0f, height},
      .max = {kUnbounded, height},
  };
}

void ComboBox::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  Color fill = theme.bg_control;
  if (!state_.disabled && (state_.hovered || IsPopupOpen())) {
    fill = theme.bg_hover;
  }

  ctx.FillRoundedRect(local, theme.corner_radius, fill);
  ctx.StrokeRoundedRect(local, theme.corner_radius,
                        state_.focused || IsPopupOpen() ? theme.accent
                                                        : theme.border,
                        state_.focused || IsPopupOpen() ? 1.5f : 1.0f);

  const Rect text_rect = local.Deflate({8.0f, 0.0f, 24.0f, 0.0f});
  const bool has_selection =
      selected_index_.has_value() && *selected_index_ < items_.size();
  const std::string_view display =
      has_selection ? std::string_view(items_[*selected_index_])
                    : std::string_view(placeholder_);
  const Color text_color =
      (state_.disabled || !has_selection) ? theme.text_disabled
                                          : theme.text_primary;
  ctx.DrawString(display, text_rect, theme.DefaultFont(), text_color,
                 TextAlignment::kLeading, TextAlignment::kCenter,
                 TextOverflow::kEllipsis);

  // Dropdown chevron on the right.
  const float cx = local.width - 14.0f;
  const float cy = local.height * 0.5f;
  const Color arrow_color =
      state_.disabled ? theme.text_disabled : theme.text_primary;
  ctx.DrawLine({cx - 4.0f, cy - 2.0f}, {cx, cy + 2.5f}, arrow_color, 1.5f);
  ctx.DrawLine({cx, cy + 2.5f}, {cx + 4.0f, cy - 2.0f}, arrow_color, 1.5f);
}

}  // namespace cppaint
