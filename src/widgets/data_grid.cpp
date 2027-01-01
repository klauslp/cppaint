#include "cppaint/widgets/data_grid.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

#include "cppaint/widgets/window.hpp"

namespace cppaint {

DataGrid::DataGrid() {
  SetFocusable(true);
  editor_.SetVisible(false);
  editor_.on_submit = [this](std::string_view) { CommitEdit(); };
  AddChild(editor_);
}

void DataGrid::SetModel(IDataGridModel* model) {
  CancelEdit();
  model_ = model;
  sort_specs_.clear();
  selected_row_.reset();
  hovered_row_.reset();
  hovered_header_col_.reset();
  scrollbar_.SetScrollY(0.0f);
  h_scrollbar_.SetScroll(0.0f);
  SyncColumnWidths();
  SyncScrollbarMetrics();
  MarkLayoutDirty();
  MarkPaintDirty();
}

void DataGrid::SetStretchLastColumn(bool stretch) {
  if (stretch_last_column_ == stretch) {
    return;
  }
  stretch_last_column_ = stretch;
  SyncScrollbarMetrics();
  PositionEditor();
  MarkPaintDirty();
}

void DataGrid::SetSortIndicator(std::optional<size_t> col, SortDirection dir) {
  if (col.has_value()) {
    sort_specs_ = {SortSpec{*col, dir}};
  } else {
    sort_specs_.clear();
  }
  MarkPaintDirty();
}

void DataGrid::SetSortIndicators(std::vector<SortSpec> specs) {
  sort_specs_ = std::move(specs);
  MarkPaintDirty();
}

void DataGrid::SyncColumnWidths() {
  column_widths_.clear();
  if (model_ == nullptr) {
    return;
  }
  const size_t cols = model_->ColumnCount();
  column_widths_.reserve(cols);
  for (size_t c = 0; c < cols; ++c) {
    const ColumnDef def = model_->Column(c);
    column_widths_.push_back(std::max(def.min_width, def.width));
  }
}

float DataGrid::UnscrolledColumnOffset(size_t col) const {
  float x = 0.0f;
  const size_t limit = std::min(col, column_widths_.size());
  for (size_t i = 0; i < limit; ++i) {
    x += column_widths_[i];
  }
  return x;
}

float DataGrid::TotalColumnWidth() const {
  float total = 0.0f;
  for (float w : column_widths_) {
    total += w;
  }
  return total;
}

float DataGrid::ColumnX(size_t col) const {
  return 1.0f + UnscrolledColumnOffset(col) - h_scrollbar_.Scroll();
}

float DataGrid::ColumnWidth(size_t col) const {
  if (col >= column_widths_.size()) {
    return 120.0f;
  }
  if (stretch_last_column_ && col + 1 == column_widths_.size()) {
    const float reserved =
        MaxScrollY() > 0.0f
            ? (ScrollbarController::kVisualWidth + kScrollbarMargin * 2.0f)
            : 2.0f;
    const float remaining =
        bounds_.width - (1.0f + UnscrolledColumnOffset(col)) - reserved;
    return std::max(column_widths_[col], remaining);
  }
  return column_widths_[col];
}

Rect DataGrid::CellRect(size_t row, size_t col) const {
  const float x = ColumnX(col);
  const float y = kHeaderHeight + static_cast<float>(row) * kRowHeight -
                  scrollbar_.ScrollY();
  return {x, y, ColumnWidth(col), kRowHeight};
}

void DataGrid::SelectRow(std::optional<size_t> row) {
  if (model_ == nullptr || (row.has_value() && *row >= model_->RowCount())) {
    row.reset();
  }
  if (selected_row_ == row) {
    return;
  }
  selected_row_ = row;
  if (selected_row_.has_value()) {
    EnsureRowVisible(*selected_row_);
  }
  MarkPaintDirty();
  if (on_selection_changed) {
    on_selection_changed(selected_row_);
  }
}

void DataGrid::BeginEdit(size_t row, size_t col) {
  if (model_ == nullptr || row >= model_->RowCount() ||
      col >= model_->ColumnCount()) {
    return;
  }
  if (!model_->Column(col).editable) {
    return;
  }
  SelectRow(row);
  editing_cell_ = CellCoord{row, col};
  editor_.SetText(model_->CellText(row, col));
  editor_.SetVisible(true);
  PositionEditor();
  editor_.SelectAll();
  if (Window* win = OwnerWindow()) {
    win->SetFocus(&editor_);
  }
  MarkPaintDirty();
}

bool DataGrid::CommitEdit() {
  if (!editing_cell_.has_value()) {
    return false;
  }
  const CellCoord cell = *editing_cell_;
  const std::string new_value(editor_.Text());

  bool accepted = true;
  if (on_cell_commit) {
    accepted = on_cell_commit(cell.row, cell.col, new_value);
  }

  editing_cell_.reset();
  editor_.SetVisible(false);
  if (Window* win = OwnerWindow()) {
    win->SetFocus(this);
  }
  MarkPaintDirty();
  return accepted;
}

void DataGrid::CancelEdit() {
  if (!editing_cell_.has_value()) {
    return;
  }
  editing_cell_.reset();
  editor_.SetVisible(false);
  if (Window* win = OwnerWindow()) {
    win->SetFocus(this);
  }
  MarkPaintDirty();
}

bool DataGrid::TriggerCreate() {
  CancelEdit();
  if (on_row_create) {
    return on_row_create();
  }
  return false;
}

bool DataGrid::TriggerDelete(size_t row) {
  CancelEdit();
  if (model_ == nullptr || row >= model_->RowCount()) {
    return false;
  }
  if (on_row_delete) {
    return on_row_delete(row);
  }
  return false;
}

void DataGrid::NotifyDataChanged() {
  CancelEdit();
  SyncColumnWidths();
  SyncScrollbarMetrics();
  if (model_ == nullptr || model_->RowCount() == 0) {
    SelectRow(std::nullopt);
  } else if (selected_row_.has_value() && *selected_row_ >= model_->RowCount()) {
    SelectRow(model_->RowCount() - 1);
  }
  MarkPaintDirty();
}

void DataGrid::NotifyRowInserted(size_t /*row*/) {
  SyncScrollbarMetrics();
  MarkPaintDirty();
}

void DataGrid::NotifyRowUpdated(size_t /*row*/) { MarkPaintDirty(); }

void DataGrid::NotifyRowRemoved(size_t row) {
  CancelEdit();
  SyncScrollbarMetrics();
  if (model_ == nullptr || model_->RowCount() == 0) {
    SelectRow(std::nullopt);
  } else if (selected_row_.has_value()) {
    if (*selected_row_ >= model_->RowCount()) {
      SelectRow(model_->RowCount() - 1);
    } else if (*selected_row_ == row) {
      // Notify listeners that the same index now refers to a different row.
      if (on_selection_changed) {
        on_selection_changed(selected_row_);
      }
    }
  }
  MarkPaintDirty();
}

void DataGrid::SyncScrollbarMetrics() {
  const float sb_space =
      ScrollbarController::kVisualWidth + kScrollbarMargin * 2.0f;
  const float content_h =
      model_ != nullptr ? static_cast<float>(model_->RowCount()) * kRowHeight
                        : 0.0f;
  const float content_w = TotalColumnWidth();

  const float full_body_h = std::max(0.0f, bounds_.height - kHeaderHeight - 1.0f);
  const float full_body_w = std::max(0.0f, bounds_.width - 2.0f);

  // Two-pass visibility check so both scrollbars leave corner clearance when
  // simultaneously visible.
  bool need_v = content_h > full_body_h;
  bool need_h = content_w > (need_v ? std::max(0.0f, full_body_w - sb_space)
                                    : full_body_w);
  if (need_h && !need_v) {
    need_v = content_h > std::max(0.0f, full_body_h - sb_space);
  }

  const float body_h =
      need_h ? std::max(0.0f, full_body_h - sb_space) : full_body_h;
  const float body_w =
      need_v ? std::max(0.0f, full_body_w - sb_space) : full_body_w;

  const Rect v_track{bounds_.width - ScrollbarController::kVisualWidth -
                         kScrollbarMargin,
                     kHeaderHeight + 2.0f, ScrollbarController::kVisualWidth,
                     std::max(0.0f, body_h - 4.0f)};
  scrollbar_.SetMetrics(v_track, content_h, body_h);

  const Rect h_track{3.0f,
                     bounds_.height - ScrollbarController::kVisualWidth -
                         kScrollbarMargin,
                     std::max(0.0f, body_w - 4.0f),
                     ScrollbarController::kVisualWidth};
  h_scrollbar_.SetMetrics(h_track, content_w, body_w);
}

void DataGrid::SetScrollY(float scroll_y) {
  if (!scrollbar_.SetScrollY(scroll_y)) {
    return;
  }
  PositionEditor();
  MarkPaintDirty();
}

void DataGrid::SetScrollX(float scroll_x) {
  if (!h_scrollbar_.SetScroll(scroll_x)) {
    return;
  }
  PositionEditor();
  MarkPaintDirty();
}

void DataGrid::EnsureRowVisible(size_t row) {
  const float sb_space =
      h_scrollbar_.IsVisible()
          ? (ScrollbarController::kVisualWidth + kScrollbarMargin * 2.0f)
          : 0.0f;
  const float body_h =
      std::max(0.0f, bounds_.height - kHeaderHeight - 1.0f - sb_space);
  if (body_h <= 0.0f) {
    return;
  }
  const float row_top = static_cast<float>(row) * kRowHeight;
  const float row_bottom = row_top + kRowHeight;
  if (row_top < scrollbar_.ScrollY()) {
    SetScrollY(row_top);
  } else if (row_bottom > scrollbar_.ScrollY() + body_h) {
    SetScrollY(row_bottom - body_h);
  }
}

void DataGrid::PositionEditor() {
  if (!editing_cell_.has_value()) {
    return;
  }
  editor_.Arrange(CellRect(editing_cell_->row, editing_cell_->col));
}

std::optional<DataGrid::CellCoord> DataGrid::HitTestCell(
    Point local_point) const {
  const float bottom_limit =
      h_scrollbar_.IsVisible()
          ? bounds_.height -
                (ScrollbarController::kVisualWidth + kScrollbarMargin * 2.0f)
          : bounds_.height;
  if (model_ == nullptr || local_point.y < kHeaderHeight ||
      local_point.y >= bottom_limit) {
    return std::nullopt;
  }
  const float content_y = local_point.y - kHeaderHeight + scrollbar_.ScrollY();
  if (content_y < 0.0f) {
    return std::nullopt;
  }
  const size_t row = static_cast<size_t>(content_y / kRowHeight);
  if (row >= model_->RowCount()) {
    return std::nullopt;
  }

  for (size_t c = 0; c < column_widths_.size(); ++c) {
    const float x = ColumnX(c);
    const float w = ColumnWidth(c);
    if (local_point.x >= x && local_point.x < x + w) {
      return CellCoord{row, c};
    }
  }
  return std::nullopt;
}

std::optional<size_t> DataGrid::HitTestHeaderDivider(Point local_point) const {
  if (model_ == nullptr || local_point.y < 0.0f ||
      local_point.y > kHeaderHeight) {
    return std::nullopt;
  }
  float x = 1.0f - h_scrollbar_.Scroll();
  const size_t divider_count =
      (stretch_last_column_ && !column_widths_.empty())
          ? column_widths_.size() - 1
          : column_widths_.size();
  for (size_t c = 0; c < divider_count; ++c) {
    x += column_widths_[c];
    if (std::fabs(local_point.x - x) <= kDividerHitRadius) {
      return c;
    }
  }
  return std::nullopt;
}

std::optional<size_t> DataGrid::HitTestHeader(Point local_point) const {
  if (model_ == nullptr || local_point.y < 0.0f ||
      local_point.y >= kHeaderHeight ||
      HitTestHeaderDivider(local_point).has_value()) {
    return std::nullopt;
  }
  for (size_t c = 0; c < column_widths_.size(); ++c) {
    const float x = ColumnX(c);
    const float w = ColumnWidth(c);
    if (local_point.x >= x && local_point.x < x + w) {
      return c;
    }
  }
  return std::nullopt;
}

SizeMetrics DataGrid::MeasureCore(const MeasureContext& /*ctx*/,
                                  Size available) {
  float total_w = 0.0f;
  for (float w : column_widths_) {
    total_w += w;
  }
  return {
      .min = {160.0f, kHeaderHeight + kRowHeight * 2.0f},
      .preferred = {std::max(240.0f,
                             total_w + ScrollbarController::kVisualWidth),
                    std::isfinite(available.height) ? available.height : 240.0f},
      .max = {kUnbounded, kUnbounded},
  };
}

void DataGrid::Arrange(Rect bounds) {
  bounds_ = bounds;
  SyncScrollbarMetrics();
  PositionEditor();
}

CursorType DataGrid::CursorAt(Point local_point) const {
  if (resizing_col_.has_value() ||
      HitTestHeaderDivider(local_point).has_value()) {
    return CursorType::kSizeHorizontal;
  }
  if (model_ != nullptr) {
    if (auto hdr = HitTestHeader(local_point)) {
      if (*hdr < model_->ColumnCount() && model_->Column(*hdr).sortable) {
        return CursorType::kHand;
      }
    }
  }
  return CursorType::kArrow;
}

bool DataGrid::HandleScrollbarMouseMove(Point local_point) {
  bool scroll_changed = false;
  bool hover_changed = false;
  if (scrollbar_.OnMouseMove(local_point, scroll_changed, hover_changed)) {
    if (scroll_changed) {
      PositionEditor();
      MarkPaintDirty();
    }
    return true;
  }
  bool h_scroll_changed = false;
  bool h_hover_changed = false;
  if (h_scrollbar_.OnMouseMove(local_point, h_scroll_changed,
                               h_hover_changed)) {
    if (h_scroll_changed) {
      PositionEditor();
      MarkPaintDirty();
    }
    return true;
  }
  if (hover_changed || h_hover_changed) {
    MarkPaintDirty();
  }
  return false;
}

void DataGrid::UpdateHoverState(Point local_point) {
  const bool over_sb = scrollbar_.IsHovered() || h_scrollbar_.IsHovered();
  std::optional<size_t> new_hdr_hover;
  if (!over_sb && model_ != nullptr) {
    if (auto hdr = HitTestHeader(local_point)) {
      if (*hdr < model_->ColumnCount() && model_->Column(*hdr).sortable) {
        new_hdr_hover = *hdr;
      }
    }
  }
  const auto cell = over_sb ? std::nullopt : HitTestCell(local_point);
  const std::optional<size_t> new_hover =
      cell.has_value() ? std::optional<size_t>(cell->row) : std::nullopt;

  if (new_hdr_hover != hovered_header_col_ || new_hover != hovered_row_) {
    hovered_header_col_ = new_hdr_hover;
    hovered_row_ = new_hover;
    MarkPaintDirty();
  }
}

EventResult DataGrid::OnMouseMove(const MouseEvent& event) {
  if (HandleScrollbarMouseMove(event.position)) {
    return EventResult::kHandled;
  }
  if (resizing_col_.has_value() && model_ != nullptr) {
    const size_t col = *resizing_col_;
    const float delta = event.position.x - resize_start_x_;
    const float min_w = model_->Column(col).min_width;
    column_widths_[col] = std::max(min_w, resize_start_width_ + delta);
    SyncScrollbarMetrics();
    PositionEditor();
    MarkPaintDirty();
    return EventResult::kHandled;
  }
  UpdateHoverState(event.position);
  return EventResult::kHandled;
}

EventResult DataGrid::OnMouseDown(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || model_ == nullptr) {
    return EventResult::kIgnored;
  }

  // Interactive scrollbars (thumb drag or track page-scroll) — must not clear
  // the currently selected row.
  bool scroll_changed = false;
  if (scrollbar_.OnMouseDown(event.position, scroll_changed)) {
    if (scroll_changed) {
      PositionEditor();
    }
    MarkPaintDirty();
    return EventResult::kHandled;
  }
  if (h_scrollbar_.OnMouseDown(event.position, scroll_changed)) {
    if (scroll_changed) {
      PositionEditor();
    }
    MarkPaintDirty();
    return EventResult::kHandled;
  }

  // Column header resize drag.
  if (auto col = HitTestHeaderDivider(event.position)) {
    resizing_col_ = *col;
    resize_start_x_ = event.position.x;
    resize_start_width_ = column_widths_[*col];
    return EventResult::kHandled;
  }

  // Column header click (sorting) — must not clear the selected row.
  if (auto hdr = HitTestHeader(event.position)) {
    if (IsEditing()) {
      CommitEdit();
    }
    if (*hdr < model_->ColumnCount() && model_->Column(*hdr).sortable &&
        on_header_click) {
      on_header_click(*hdr, event.ctrl);
    }
    return EventResult::kHandled;
  }

  if (IsEditing()) {
    CommitEdit();
  }

  const auto cell = HitTestCell(event.position);
  if (!cell.has_value()) {
    SelectRow(std::nullopt);
    return EventResult::kHandled;
  }

  const auto now = std::chrono::steady_clock::now();
  const bool is_double_click =
      last_clicked_cell_.has_value() && *last_clicked_cell_ == *cell &&
      std::chrono::duration_cast<std::chrono::milliseconds>(now -
                                                            last_click_time_)
              .count() <= 450;
  last_clicked_cell_ = cell;
  last_click_time_ = now;

  SelectRow(cell->row);

  if (is_double_click) {
    if (model_->Column(cell->col).editable) {
      BeginEdit(cell->row, cell->col);
    } else if (on_row_activated) {
      on_row_activated(cell->row);
    }
  }
  return EventResult::kHandled;
}

EventResult DataGrid::OnMouseUp(const MouseEvent& event) {
  if (event.button == MouseButton::kLeft) {
    bool sb_changed = false;
    if (scrollbar_.OnMouseUp(sb_changed)) {
      MarkPaintDirty();
      return EventResult::kHandled;
    }
    if (h_scrollbar_.OnMouseUp(sb_changed)) {
      MarkPaintDirty();
      return EventResult::kHandled;
    }
    if (resizing_col_.has_value()) {
      resizing_col_.reset();
      return EventResult::kHandled;
    }
  }
  return EventResult::kIgnored;
}

EventResult DataGrid::OnMouseWheel(const MouseEvent& event) {
  if (event.shift && h_scrollbar_.IsVisible()) {
    if (h_scrollbar_.OnMouseWheel(event.wheel_delta, kWheelStep)) {
      PositionEditor();
      MarkPaintDirty();
    }
    return EventResult::kHandled;
  }
  if (scrollbar_.IsVisible()) {
    if (scrollbar_.OnMouseWheel(event.wheel_delta, kWheelStep)) {
      PositionEditor();
      MarkPaintDirty();
    }
    return EventResult::kHandled;
  }
  if (h_scrollbar_.IsVisible()) {
    if (h_scrollbar_.OnMouseWheel(event.wheel_delta, kWheelStep)) {
      PositionEditor();
      MarkPaintDirty();
    }
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

void DataGrid::OnMouseLeave() {
  Widget::OnMouseLeave();
  bool dirty = scrollbar_.OnMouseLeave();
  dirty = h_scrollbar_.OnMouseLeave() || dirty;
  if (hovered_row_.has_value()) {
    hovered_row_.reset();
    dirty = true;
  }
  if (hovered_header_col_.has_value()) {
    hovered_header_col_.reset();
    dirty = true;
  }
  if (dirty) {
    MarkPaintDirty();
  }
}

EventResult DataGrid::HandleNavigationKey(uint32_t key_code) {
  const size_t row_count = model_->RowCount();
  if (row_count == 0) {
    return EventResult::kIgnored;
  }
  const size_t page_rows = static_cast<size_t>(std::max(
      1.0f, std::floor((bounds_.height - kHeaderHeight) / kRowHeight)));

  switch (key_code) {
    case key_code::kDown:
      SelectRow(selected_row_.has_value()
                    ? std::min(*selected_row_ + 1, row_count - 1)
                    : 0);
      return EventResult::kHandled;
    case key_code::kUp:
      if (!selected_row_.has_value() || *selected_row_ == 0) {
        return EventResult::kIgnored;
      }
      SelectRow(*selected_row_ - 1);
      return EventResult::kHandled;
    case key_code::kPageDown:
      SelectRow(std::min(row_count - 1, selected_row_.value_or(0) + page_rows));
      return EventResult::kHandled;
    case key_code::kPageUp: {
      const size_t cur = selected_row_.value_or(0);
      SelectRow(cur > page_rows ? cur - page_rows : 0);
      return EventResult::kHandled;
    }
    case key_code::kHome:
      SelectRow(0);
      return EventResult::kHandled;
    case key_code::kEnd:
      SelectRow(row_count - 1);
      return EventResult::kHandled;
    default:
      return EventResult::kIgnored;
  }
}

EventResult DataGrid::HandleActionKey(uint32_t key_code) {
  if (key_code == key_code::kInsert) {
    TriggerCreate();
    return EventResult::kHandled;
  }
  if (!selected_row_.has_value()) {
    return EventResult::kIgnored;
  }
  switch (key_code) {
    case key_code::kDelete:
      TriggerDelete(*selected_row_);
      return EventResult::kHandled;
    case key_code::kF2:
      for (size_t c = 0; c < model_->ColumnCount(); ++c) {
        if (model_->Column(c).editable) {
          BeginEdit(*selected_row_, c);
          return EventResult::kHandled;
        }
      }
      return EventResult::kIgnored;
    case key_code::kEnter:
      if (on_row_activated) {
        on_row_activated(*selected_row_);
        return EventResult::kHandled;
      }
      return EventResult::kIgnored;
    default:
      return EventResult::kIgnored;
  }
}

EventResult DataGrid::OnKeyDown(const KeyEvent& event) {
  if (model_ == nullptr) {
    return EventResult::kIgnored;
  }
  if (IsEditing() && event.key_code == key_code::kEscape) {
    CancelEdit();
    return EventResult::kHandled;
  }
  if (HandleNavigationKey(event.key_code) == EventResult::kHandled) {
    return EventResult::kHandled;
  }
  return HandleActionKey(event.key_code);
}

void DataGrid::PaintSortBadge(IRenderContext& ctx, float col_x, float col_w,
                              size_t rank, SortDirection dir,
                              bool multi_sort) const {
  if (col_w < 26.0f) {
    return;
  }
  const Theme& theme = ctx.CurrentTheme();
  const float arrow_cx = col_x + col_w - (multi_sort ? 20.0f : 12.0f);
  const float arrow_cy = 1.0f + (kHeaderHeight - 1.0f) * 0.5f;
  const std::array<Point, 3> tri =
      (dir == SortDirection::kAscending)
          ? std::array<Point, 3>{{{arrow_cx, arrow_cy - 3.5f},
                                  {arrow_cx - 4.0f, arrow_cy + 3.0f},
                                  {arrow_cx + 4.0f, arrow_cy + 3.0f}}}
          : std::array<Point, 3>{{{arrow_cx - 4.0f, arrow_cy - 3.0f},
                                  {arrow_cx + 4.0f, arrow_cy - 3.0f},
                                  {arrow_cx, arrow_cy + 3.5f}}};
  ctx.FillPolygon(tri, theme.accent);

  if (multi_sort) {
    FontDesc badge_font = theme.DefaultFont();
    badge_font.size = std::max(10.0f, badge_font.size - 3.5f);
    badge_font.weight = FontWeight::kSemiBold;
    const Rect badge_rect{arrow_cx + 5.0f, 1.0f, 12.0f, kHeaderHeight - 1.0f};
    ctx.DrawString(std::to_string(rank), badge_rect, badge_font, theme.accent,
                   TextAlignment::kLeading, TextAlignment::kCenter,
                   TextOverflow::kClip);
  }
}

void DataGrid::PaintHeaders(IRenderContext& ctx, Rect local) const {
  const Theme& theme = ctx.CurrentTheme();
  const size_t cols = model_->ColumnCount();
  FontDesc header_font = theme.DefaultFont();
  header_font.weight = FontWeight::kSemiBold;
  const bool multi_sort = sort_specs_.size() > 1;

  ctx.FillRect({1.0f, 1.0f, std::max(0.0f, local.width - 2.0f), kHeaderHeight},
               theme.bg_control);
  ctx.DrawLine({1.0f, kHeaderHeight}, {local.width - 1.0f, kHeaderHeight},
               theme.border, 1.0f);

  for (size_t c = 0; c < cols; ++c) {
    const float col_x = ColumnX(c);
    const float col_w = ColumnWidth(c);
    if (col_x + col_w < 1.0f || col_x > local.width - 1.0f) {
      continue;
    }
    const ColumnDef def = model_->Column(c);
    if (hovered_header_col_.has_value() && *hovered_header_col_ == c &&
        def.sortable) {
      ctx.FillRect({col_x, 1.0f, col_w, kHeaderHeight - 1.0f}, theme.bg_hover);
    }

    auto sort_it = std::find_if(sort_specs_.begin(), sort_specs_.end(),
                                [c](const SortSpec& s) {
                                  return s.column == c;
                                });
    const bool is_sorted = (sort_it != sort_specs_.end());
    const float right_reserve =
        is_sorted ? (multi_sort ? 30.0f : 20.0f) : 8.0f;
    const Rect header_rect{col_x + 8.0f, 1.0f,
                           std::max(0.0f, col_w - 8.0f - right_reserve),
                           kHeaderHeight - 1.0f};
    ctx.DrawString(def.header, header_rect, header_font, theme.text_primary,
                   def.align, TextAlignment::kCenter, TextOverflow::kEllipsis);

    if (is_sorted) {
      const size_t rank = static_cast<size_t>(sort_it - sort_specs_.begin()) + 1;
      PaintSortBadge(ctx, col_x, col_w, rank, sort_it->direction, multi_sort);
    }
    if (!(stretch_last_column_ && c + 1 == cols)) {
      ctx.DrawLine({col_x + col_w, 1.0f}, {col_x + col_w, kHeaderHeight},
                   theme.border, 1.0f);
    }
  }
}

void DataGrid::PaintRows(IRenderContext& ctx, Rect body_clip,
                         Rect local) const {
  const size_t rows = model_->RowCount();
  if (rows == 0 || body_clip.height <= 0.0f) {
    return;
  }
  const Theme& theme = ctx.CurrentTheme();
  const FontDesc font = theme.DefaultFont();
  const size_t cols = model_->ColumnCount();
  const size_t first_row = static_cast<size_t>(
      std::max(0.0f, std::floor(scrollbar_.ScrollY() / kRowHeight)));
  const size_t visible_count =
      static_cast<size_t>(std::ceil(body_clip.height / kRowHeight)) + 2;
  const size_t end_row = std::min(rows, first_row + visible_count);

  Color grid_line = theme.border;
  grid_line.a = 0.35f;

  for (size_t r = first_row; r < end_row; ++r) {
    const float row_y = kHeaderHeight + static_cast<float>(r) * kRowHeight -
                        scrollbar_.ScrollY();
    const Rect row_rect{1.0f, row_y, body_clip.width, kRowHeight};

    if (selected_row_.has_value() && *selected_row_ == r) {
      Color sel = theme.accent;
      sel.a = 0.28f;
      ctx.FillRect(row_rect, sel);
    } else if (hovered_row_.has_value() && *hovered_row_ == r) {
      ctx.FillRect(row_rect, theme.bg_hover);
    } else if (r % 2 == 1) {
      Color alt = theme.bg_control;
      alt.a = 0.45f;
      ctx.FillRect(row_rect, alt);
    }

    for (size_t c = 0; c < cols; ++c) {
      const float col_x = ColumnX(c);
      const float col_w = ColumnWidth(c);
      if (col_x + col_w < 1.0f || col_x > local.width - 1.0f) {
        continue;
      }
      const ColumnDef def = model_->Column(c);
      const Rect cell_text{col_x + 8.0f, row_y, std::max(0.0f, col_w - 16.0f),
                           kRowHeight};
      ctx.DrawString(model_->CellText(r, c), cell_text, font,
                     theme.text_primary, def.align, TextAlignment::kCenter,
                     TextOverflow::kEllipsis);
    }
    ctx.DrawLine({1.0f, row_y + kRowHeight},
                 {local.width - 1.0f, row_y + kRowHeight}, grid_line, 1.0f);
  }
}

void DataGrid::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  ctx.FillRect(local, theme.bg_window);
  ctx.StrokeRect(local, state_.focused ? theme.accent : theme.border, 1.0f);
  if (model_ == nullptr) {
    return;
  }

  ctx.PushClip(local.Deflate({1.0f, 1.0f, 1.0f, 1.0f}));
  PaintHeaders(ctx, local);

  const float h_sb_reserve =
      h_scrollbar_.IsVisible()
          ? (ScrollbarController::kVisualWidth + kScrollbarMargin * 2.0f)
          : 0.0f;
  const Rect body_clip{
      1.0f, kHeaderHeight, std::max(0.0f, local.width - 2.0f),
      std::max(0.0f, local.height - kHeaderHeight - 1.0f - h_sb_reserve)};
  ctx.PushClip(body_clip);
  PaintRows(ctx, body_clip, local);
  ctx.PopClip();

  scrollbar_.Paint(ctx);
  h_scrollbar_.Paint(ctx);
  ctx.PopClip();
}

void DataGrid::Paint(IRenderContext& ctx) {
  if (!IsVisible()) {
    return;
  }
  PaintSelf(ctx);
  if (editor_.IsVisible()) {
    ctx.PushOffset(editor_.Bounds().Origin());
    editor_.Paint(ctx);
    ctx.PopOffset();
  }
}

}  // namespace cppaint
