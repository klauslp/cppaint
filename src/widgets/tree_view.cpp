#include "cppaint/widgets/tree_view.hpp"

#include <algorithm>
#include <cmath>

namespace cppaint {

TreeView::TreeView() { SetFocusable(true); }

void TreeView::SetModel(ITreeModel* model) {
  model_ = model;
  expanded_nodes_.clear();
  selected_node_.reset();
  hovered_row_.reset();
  scrollbar_.SetScrollY(0.0f);
  RebuildVisibleRows();
  MarkLayoutDirty();
  MarkPaintDirty();
}

void TreeView::NotifyDataChanged() {
  RebuildVisibleRows();
  if (selected_node_.has_value() && !FindVisibleIndex(*selected_node_)) {
    // Keep selection if still present anywhere? Re-check collapsed state:
    // keep simple by clearing only if model is null.
    if (model_ == nullptr) {
      SelectNode(std::nullopt);
    }
  }
  MarkPaintDirty();
}

void TreeView::RebuildVisibleRows() {
  visible_rows_.clear();
  if (model_ == nullptr) {
    SyncScrollbarMetrics();
    return;
  }
  const size_t root_count = model_->RootCount();
  for (size_t i = 0; i < root_count; ++i) {
    AppendVisibleRecursive(model_->RootId(i), 0, std::nullopt);
  }
  SyncScrollbarMetrics();
}

void TreeView::AppendVisibleRecursive(TreeNodeId node, int depth,
                                      std::optional<TreeNodeId> parent_id) {
  const size_t child_count = model_->ChildCount(node);
  const bool has_children = child_count > 0;
  const bool expanded = has_children && expanded_nodes_.contains(node);

  visible_rows_.push_back(VisibleRow{
      .id = node,
      .depth = depth,
      .has_children = has_children,
      .expanded = expanded,
      .parent_id = parent_id,
  });

  if (expanded) {
    for (size_t i = 0; i < child_count; ++i) {
      AppendVisibleRecursive(model_->ChildId(node, i), depth + 1, node);
    }
  }
}

void TreeView::ExpandRecursive(TreeNodeId node) {
  const size_t count = model_->ChildCount(node);
  if (count > 0) {
    expanded_nodes_.insert(node);
    for (size_t i = 0; i < count; ++i) {
      ExpandRecursive(model_->ChildId(node, i));
    }
  }
}

void TreeView::SetExpanded(TreeNodeId node, bool expanded) {
  const bool currently = expanded_nodes_.contains(node);
  if (currently == expanded) {
    return;
  }
  if (expanded) {
    expanded_nodes_.insert(node);
  } else {
    expanded_nodes_.erase(node);
  }
  RebuildVisibleRows();
  MarkPaintDirty();
}

bool TreeView::IsExpanded(TreeNodeId node) const {
  return expanded_nodes_.contains(node);
}

void TreeView::ExpandAll() {
  if (model_ == nullptr) {
    return;
  }
  const size_t root_count = model_->RootCount();
  for (size_t i = 0; i < root_count; ++i) {
    ExpandRecursive(model_->RootId(i));
  }
  RebuildVisibleRows();
  MarkPaintDirty();
}

void TreeView::CollapseAll() {
  expanded_nodes_.clear();
  RebuildVisibleRows();
  MarkPaintDirty();
}

void TreeView::SelectNode(std::optional<TreeNodeId> node) {
  if (selected_node_ == node) {
    return;
  }
  selected_node_ = node;
  if (node.has_value()) {
    if (auto idx = FindVisibleIndex(*node)) {
      EnsureRowVisible(*idx);
    }
  }
  MarkPaintDirty();
  if (on_selection_changed) {
    on_selection_changed(selected_node_);
  }
}

std::optional<size_t> TreeView::FindVisibleIndex(TreeNodeId node) const {
  for (size_t i = 0; i < visible_rows_.size(); ++i) {
    if (visible_rows_[i].id == node) {
      return i;
    }
  }
  return std::nullopt;
}

void TreeView::SyncScrollbarMetrics() {
  const float body_h = std::max(0.0f, bounds_.height - 2.0f);
  const float content_h = static_cast<float>(visible_rows_.size()) * kRowHeight;
  const Rect track{bounds_.width - ScrollbarController::kVisualWidth -
                       kScrollbarMargin,
                   2.0f, ScrollbarController::kVisualWidth,
                   std::max(0.0f, body_h - 4.0f)};
  scrollbar_.SetMetrics(track, content_h, body_h);
}

void TreeView::EnsureRowVisible(size_t row_index) {
  const float body_h = std::max(0.0f, bounds_.height - 2.0f);
  if (body_h <= 0.0f) {
    return;
  }
  const float top = static_cast<float>(row_index) * kRowHeight;
  const float bottom = top + kRowHeight;
  if (top < scrollbar_.ScrollY()) {
    scrollbar_.SetScrollY(top);
  } else if (bottom > scrollbar_.ScrollY() + body_h) {
    scrollbar_.SetScrollY(bottom - body_h);
  }
}

std::optional<size_t> TreeView::HitTestRow(Point local_point) const {
  if (local_point.y < 1.0f || local_point.y >= bounds_.height - 1.0f) {
    return std::nullopt;
  }
  const float content_y = local_point.y - 1.0f + scrollbar_.ScrollY();
  if (content_y < 0.0f) {
    return std::nullopt;
  }
  const size_t idx = static_cast<size_t>(content_y / kRowHeight);
  if (idx >= visible_rows_.size()) {
    return std::nullopt;
  }
  return idx;
}

SizeMetrics TreeView::MeasureCore(const MeasureContext& /*ctx*/,
                                  Size available) {
  return {
      .min = {140.0f, kRowHeight * 3.0f},
      .preferred = {220.0f,
                    std::isfinite(available.height) ? available.height : 220.0f},
      .max = {kUnbounded, kUnbounded},
  };
}

void TreeView::Arrange(Rect bounds) {
  bounds_ = bounds;
  SyncScrollbarMetrics();
}

EventResult TreeView::OnMouseMove(const MouseEvent& event) {
  bool scroll_changed = false;
  bool hover_changed = false;
  if (scrollbar_.OnMouseMove(event.position, scroll_changed, hover_changed)) {
    if (scroll_changed) {
      MarkPaintDirty();
    }
    return EventResult::kHandled;
  }
  if (hover_changed) {
    MarkPaintDirty();
  }

  const auto hit = scrollbar_.IsHovered() ? std::nullopt
                                          : HitTestRow(event.position);
  if (hit != hovered_row_) {
    hovered_row_ = hit;
    MarkPaintDirty();
  }
  return EventResult::kHandled;
}

EventResult TreeView::OnMouseDown(const MouseEvent& event) {
  if (event.button != MouseButton::kLeft || model_ == nullptr) {
    return EventResult::kIgnored;
  }

  bool scroll_changed = false;
  if (scrollbar_.OnMouseDown(event.position, scroll_changed)) {
    MarkPaintDirty();
    return EventResult::kHandled;
  }

  const auto hit = HitTestRow(event.position);
  if (!hit.has_value()) {
    SelectNode(std::nullopt);
    return EventResult::kHandled;
  }

  const VisibleRow row = visible_rows_[*hit];
  const float chevron_start =
      kLeftMargin + static_cast<float>(row.depth) * kIndentPerLevel;
  const float chevron_end = chevron_start + kChevronWidth;

  if (row.has_children && event.position.x >= chevron_start &&
      event.position.x <= chevron_end) {
    SetExpanded(row.id, !row.expanded);
    SelectNode(row.id);
    return EventResult::kHandled;
  }

  SelectNode(row.id);
  if (event.click_count >= 2) {
    if (row.has_children) {
      SetExpanded(row.id, !row.expanded);
    }
    if (on_node_activated) {
      on_node_activated(row.id);
    }
  }
  return EventResult::kHandled;
}

EventResult TreeView::OnMouseUp(const MouseEvent& event) {
  if (event.button == MouseButton::kLeft) {
    bool sb_changed = false;
    if (scrollbar_.OnMouseUp(sb_changed)) {
      MarkPaintDirty();
      return EventResult::kHandled;
    }
  }
  return EventResult::kIgnored;
}

EventResult TreeView::OnMouseWheel(const MouseEvent& event) {
  if (!scrollbar_.IsVisible()) {
    return EventResult::kIgnored;
  }
  if (scrollbar_.OnMouseWheel(event.wheel_delta, kWheelStep)) {
    MarkPaintDirty();
  }
  return EventResult::kHandled;
}

void TreeView::OnMouseLeave() {
  Widget::OnMouseLeave();
  bool dirty = scrollbar_.OnMouseLeave();
  if (hovered_row_.has_value()) {
    hovered_row_.reset();
    dirty = true;
  }
  if (dirty) {
    MarkPaintDirty();
  }
}

EventResult TreeView::HandleVerticalNavKey(
    uint32_t key_code, std::optional<size_t> current_opt) {
  const size_t page_rows =
      static_cast<size_t>(std::max(1.0f, std::floor(bounds_.height / kRowHeight)));
  const size_t last = visible_rows_.size() - 1;
  switch (key_code) {
    case key_code::kDown:
      SelectNode(
          visible_rows_[current_opt.has_value() ? std::min(*current_opt + 1, last)
                                                : 0]
              .id);
      return EventResult::kHandled;
    case key_code::kUp:
      SelectNode(
          visible_rows_[(current_opt.has_value() && *current_opt > 0)
                            ? *current_opt - 1
                            : 0]
              .id);
      return EventResult::kHandled;
    case key_code::kPageDown:
      SelectNode(
          visible_rows_[std::min(last, current_opt.value_or(0) + page_rows)].id);
      return EventResult::kHandled;
    case key_code::kPageUp: {
      const size_t idx = current_opt.value_or(0);
      SelectNode(visible_rows_[idx > page_rows ? idx - page_rows : 0].id);
      return EventResult::kHandled;
    }
    case key_code::kHome:
      SelectNode(visible_rows_.front().id);
      return EventResult::kHandled;
    case key_code::kEnd:
      SelectNode(visible_rows_.back().id);
      return EventResult::kHandled;
    default:
      return EventResult::kIgnored;
  }
}

EventResult TreeView::HandleExpandCollapseKey(
    uint32_t key_code, std::optional<size_t> current_opt) {
  if (!current_opt.has_value()) {
    return EventResult::kIgnored;
  }
  const VisibleRow& row = visible_rows_[*current_opt];
  if (key_code == key_code::kRight) {
    if (row.has_children && !row.expanded) {
      SetExpanded(row.id, true);
    } else if (row.has_children && *current_opt + 1 < visible_rows_.size()) {
      SelectNode(visible_rows_[*current_opt + 1].id);
    }
    return EventResult::kHandled;
  }
  if (key_code == key_code::kLeft) {
    if (row.has_children && row.expanded) {
      SetExpanded(row.id, false);
    } else if (row.parent_id.has_value()) {
      SelectNode(*row.parent_id);
    }
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

EventResult TreeView::OnKeyDown(const KeyEvent& event) {
  if (visible_rows_.empty()) {
    return EventResult::kIgnored;
  }
  const auto current_opt =
      selected_node_.has_value() ? FindVisibleIndex(*selected_node_)
                                 : std::nullopt;
  if (HandleVerticalNavKey(event.key_code, current_opt) ==
      EventResult::kHandled) {
    return EventResult::kHandled;
  }
  if (HandleExpandCollapseKey(event.key_code, current_opt) ==
      EventResult::kHandled) {
    return EventResult::kHandled;
  }
  if (event.key_code == key_code::kEnter && selected_node_.has_value() &&
      on_node_activated) {
    on_node_activated(*selected_node_);
    return EventResult::kHandled;
  }
  return EventResult::kIgnored;
}

void TreeView::PaintSelf(IRenderContext& ctx) {
  const Theme& theme = ctx.CurrentTheme();
  const Rect local = bounds_.LocalRect();

  ctx.FillRect(local, theme.bg_window);
  ctx.StrokeRect(local, state_.focused ? theme.accent : theme.border, 1.0f);

  if (model_ == nullptr || visible_rows_.empty()) {
    return;
  }

  const Rect inner = local.Deflate({1.0f, 1.0f, 1.0f, 1.0f});
  ctx.PushClip(inner);

  const float scroll_y = scrollbar_.ScrollY();
  const size_t first =
      static_cast<size_t>(std::max(0.0f, std::floor(scroll_y / kRowHeight)));
  const size_t visible_count =
      static_cast<size_t>(std::ceil(inner.height / kRowHeight)) + 2;
  const size_t end = std::min(visible_rows_.size(), first + visible_count);
  const float right_reserve =
      scrollbar_.IsVisible() ? (ScrollbarController::kVisualWidth + 8.0f) : 6.0f;

  const FontDesc font = theme.DefaultFont();

  for (size_t i = first; i < end; ++i) {
    const VisibleRow& row = visible_rows_[i];
    const float y = inner.y + static_cast<float>(i) * kRowHeight - scroll_y;
    const Rect row_rect{inner.x, y, inner.width, kRowHeight};

    if (selected_node_.has_value() && *selected_node_ == row.id) {
      Color sel = theme.accent;
      sel.a = 0.28f;
      ctx.FillRect(row_rect, sel);
    } else if (hovered_row_.has_value() && *hovered_row_ == i) {
      ctx.FillRect(row_rect, theme.bg_hover);
    }

    const float indent_x =
        kLeftMargin + static_cast<float>(row.depth) * kIndentPerLevel;

    // Disclosure triangle for parent nodes.
    if (row.has_children) {
      const float cx = indent_x + kChevronWidth * 0.5f;
      const float cy = y + kRowHeight * 0.5f;
      if (row.expanded) {
        const Point tri[3] = {
            {cx - 4.0f, cy - 2.0f},
            {cx + 4.0f, cy - 2.0f},
            {cx, cy + 3.0f},
        };
        ctx.FillPolygon(tri, theme.text_disabled);
      } else {
        const Point tri[3] = {
            {cx - 2.0f, cy - 4.0f},
            {cx + 3.0f, cy},
            {cx - 2.0f, cy + 4.0f},
        };
        ctx.FillPolygon(tri, theme.text_disabled);
      }
    }

    const float text_x = indent_x + kChevronWidth + 2.0f;
    const Rect text_rect{text_x, y,
                         std::max(0.0f, local.width - text_x - right_reserve),
                         kRowHeight};
    ctx.DrawString(model_->NodeText(row.id), text_rect, font,
                   theme.text_primary, TextAlignment::kLeading,
                   TextAlignment::kCenter, TextOverflow::kEllipsis);
  }

  scrollbar_.Paint(ctx);
  ctx.PopClip();
}

}  // namespace cppaint
