#pragma once

#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cppaint/layout/scrollbar_controller.hpp"
#include "cppaint/render/render_context.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

enum class SortDirection {
  kAscending,
  kDescending,
};

struct SortSpec {
  size_t column = 0;
  SortDirection direction = SortDirection::kAscending;

  constexpr bool operator==(const SortSpec&) const = default;
};

struct ColumnDef {
  std::string header;
  float width = 120.0f;
  float min_width = 48.0f;
  TextAlignment align = TextAlignment::kLeading;
  bool editable = false;
  bool sortable = false;
};

class IDataGridModel {
 public:
  virtual ~IDataGridModel() = default;

  virtual size_t RowCount() const = 0;
  virtual size_t ColumnCount() const = 0;
  virtual ColumnDef Column(size_t col) const = 0;
  virtual std::string CellText(size_t row, size_t col) const = 0;
};

class DataGrid : public Widget {
 public:
  DataGrid();

  void SetModel(IDataGridModel* model);
  IDataGridModel* Model() const { return model_; }

  void SetStretchLastColumn(bool stretch);
  bool StretchLastColumn() const { return stretch_last_column_; }

  void SelectRow(std::optional<size_t> row);
  std::optional<size_t> SelectedRow() const { return selected_row_; }

  // Header sort indicators (actual data sorting stays in the app/model).
  void SetSortIndicator(std::optional<size_t> col,
                        SortDirection dir = SortDirection::kAscending);
  void SetSortIndicators(std::vector<SortSpec> specs);
  const std::vector<SortSpec>& SortIndicators() const { return sort_specs_; }

  void BeginEdit(size_t row, size_t col);
  bool CommitEdit();
  void CancelEdit();
  bool IsEditing() const { return editing_cell_.has_value(); }

  bool TriggerCreate();
  bool TriggerDelete(size_t row);

  void NotifyDataChanged();
  void NotifyRowInserted(size_t row);
  void NotifyRowUpdated(size_t row);
  void NotifyRowRemoved(size_t row);

  void SetScrollY(float scroll_y);
  float ScrollY() const { return scrollbar_.ScrollY(); }
  float MaxScrollY() const { return scrollbar_.MaxScrollY(); }

  void SetScrollX(float scroll_x);
  float ScrollX() const { return h_scrollbar_.Scroll(); }
  float MaxScrollX() const { return h_scrollbar_.MaxScroll(); }

  // Read-only column geometry & header hit-testing.
  size_t ColumnCount() const { return column_widths_.size(); }
  float ColumnX(size_t col) const;
  float ColumnWidth(size_t col) const;
  std::optional<size_t> HitTestHeader(Point local_point) const;

  void Arrange(Rect bounds) override;
  void Paint(IRenderContext& ctx) override;
  CursorType CursorAt(Point local_point) const override;

  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnMouseWheel(const MouseEvent& event) override;
  void OnMouseLeave() override;
  EventResult OnKeyDown(const KeyEvent& event) override;

  // CRUD, Sorting & Navigation callbacks
  std::function<void(std::optional<size_t>)> on_selection_changed;
  std::function<void(size_t)> on_row_activated;
  // Fired on left-click on a sortable header outside the resize divider.
  // `additive` is true when Ctrl is held (multi-column sorting).
  std::function<void(size_t col, bool additive)> on_header_click;
  std::function<bool()> on_row_create;
  std::function<bool(size_t row, size_t col, std::string_view new_value)>
      on_cell_commit;
  std::function<bool(size_t row)> on_row_delete;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  struct CellCoord {
    size_t row = 0;
    size_t col = 0;
    bool operator==(const CellCoord&) const = default;
  };

  void SyncColumnWidths();
  float UnscrolledColumnOffset(size_t col) const;
  float TotalColumnWidth() const;
  Rect CellRect(size_t row, size_t col) const;
  std::optional<CellCoord> HitTestCell(Point local_point) const;
  std::optional<size_t> HitTestHeaderDivider(Point local_point) const;
  void EnsureRowVisible(size_t row);
  void PositionEditor();
  void SyncScrollbarMetrics();

  bool HandleScrollbarMouseMove(Point local_point);
  void UpdateHoverState(Point local_point);
  EventResult HandleNavigationKey(uint32_t key_code);
  EventResult HandleActionKey(uint32_t key_code);
  void PaintHeaders(IRenderContext& ctx, Rect local) const;
  void PaintSortBadge(IRenderContext& ctx, float col_x, float col_w,
                      size_t rank, SortDirection dir, bool multi_sort) const;
  void PaintRows(IRenderContext& ctx, Rect body_clip, Rect local) const;

  static constexpr float kHeaderHeight = 30.0f;
  static constexpr float kRowHeight = 28.0f;
  static constexpr float kScrollbarMargin = 3.0f;
  static constexpr float kDividerHitRadius = 4.0f;
  static constexpr float kWheelStep = 36.0f;

  IDataGridModel* model_ = nullptr;
  std::vector<float> column_widths_;
  std::vector<SortSpec> sort_specs_;

  std::optional<size_t> selected_row_;
  std::optional<size_t> hovered_row_;
  std::optional<size_t> hovered_header_col_;
  std::optional<CellCoord> editing_cell_;

  // Double-click tracking.
  std::optional<CellCoord> last_clicked_cell_;
  std::chrono::steady_clock::time_point last_click_time_{};

  // Column resize drag state.
  std::optional<size_t> resizing_col_;
  float resize_start_x_ = 0.0f;
  float resize_start_width_ = 0.0f;

  ScrollbarController scrollbar_{ScrollOrientation::kVertical};
  ScrollbarController h_scrollbar_{ScrollOrientation::kHorizontal};
  bool stretch_last_column_ = true;

  // Single reusable inline cell editor (zero per-cell widget overhead).
  TextBox editor_;
};

}  // namespace cppaint
