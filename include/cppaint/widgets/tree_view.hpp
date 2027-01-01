#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "cppaint/layout/scrollbar_controller.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

using TreeNodeId = uint64_t;

// Read-only hierarchical data model for TreeView (same DIP pattern as
// IDataGridModel; zero per-node widgets).
class ITreeModel {
 public:
  virtual ~ITreeModel() = default;

  virtual size_t RootCount() const = 0;
  virtual TreeNodeId RootId(size_t index) const = 0;
  virtual size_t ChildCount(TreeNodeId node) const = 0;
  virtual TreeNodeId ChildId(TreeNodeId node, size_t index) const = 0;
  virtual std::string NodeText(TreeNodeId node) const = 0;
};

class TreeView : public Widget {
 public:
  TreeView();

  void SetModel(ITreeModel* model);
  ITreeModel* Model() const { return model_; }
  void NotifyDataChanged();

  void SetExpanded(TreeNodeId node, bool expanded);
  bool IsExpanded(TreeNodeId node) const;
  void ExpandAll();
  void CollapseAll();

  void SelectNode(std::optional<TreeNodeId> node);
  std::optional<TreeNodeId> SelectedNode() const { return selected_node_; }

  void Arrange(Rect bounds) override;
  EventResult OnMouseMove(const MouseEvent& event) override;
  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnMouseUp(const MouseEvent& event) override;
  EventResult OnMouseWheel(const MouseEvent& event) override;
  void OnMouseLeave() override;
  EventResult OnKeyDown(const KeyEvent& event) override;

  std::function<void(std::optional<TreeNodeId>)> on_selection_changed;
  std::function<void(TreeNodeId)> on_node_activated;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  struct VisibleRow {
    TreeNodeId id = 0;
    int depth = 0;
    bool has_children = false;
    bool expanded = false;
    std::optional<TreeNodeId> parent_id;
  };

  void RebuildVisibleRows();
  void AppendVisibleRecursive(TreeNodeId node, int depth,
                              std::optional<TreeNodeId> parent_id);
  void ExpandRecursive(TreeNodeId node);
  void SyncScrollbarMetrics();
  std::optional<size_t> HitTestRow(Point local_point) const;
  std::optional<size_t> FindVisibleIndex(TreeNodeId node) const;
  void EnsureRowVisible(size_t row_index);
  EventResult HandleVerticalNavKey(uint32_t key_code,
                                   std::optional<size_t> current_opt);
  EventResult HandleExpandCollapseKey(uint32_t key_code,
                                      std::optional<size_t> current_opt);

  static constexpr float kRowHeight = 26.0f;
  static constexpr float kIndentPerLevel = 18.0f;
  static constexpr float kChevronWidth = 18.0f;
  static constexpr float kLeftMargin = 6.0f;
  static constexpr float kScrollbarMargin = 3.0f;
  static constexpr float kWheelStep = 36.0f;

  ITreeModel* model_ = nullptr;
  std::unordered_set<TreeNodeId> expanded_nodes_;
  std::vector<VisibleRow> visible_rows_;
  std::optional<TreeNodeId> selected_node_;
  std::optional<size_t> hovered_row_;
  ScrollbarController scrollbar_;
};

}  // namespace cppaint
