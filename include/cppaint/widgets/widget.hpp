#pragma once

#include "cppaint/core/events.hpp"
#include "cppaint/core/geometry.hpp"
#include "cppaint/core/style.hpp"
#include "cppaint/render/render_context.hpp"
#include "cppaint/render/text_measurer.hpp"

namespace cppaint {

class Window;

struct WidgetState {
  bool hovered = false;
  bool pressed = false;
  bool focused = false;
  bool disabled = false;
};

class Widget {
 public:
  Widget() = default;
  virtual ~Widget();

  Widget(const Widget&) = delete;
  Widget& operator=(const Widget&) = delete;
  Widget(Widget&&) = delete;
  Widget& operator=(Widget&&) = delete;

  Widget* Parent() const { return parent_; }
  Widget* FirstChild() const { return first_child_; }
  Widget* LastChild() const { return last_child_; }
  Widget* PrevSibling() const { return prev_sibling_; }
  Widget* NextSibling() const { return next_sibling_; }
  Window* OwnerWindow() const { return window_; }

  Rect Bounds() const { return bounds_; }
  Point LocalToWindow(Point local) const;

  bool IsVisible() const { return visible_; }
  void SetVisible(bool visible);

  bool IsEnabled() const { return !state_.disabled; }
  void SetEnabled(bool enabled);

  bool IsFocusable() const { return focusable_; }
  void SetFocusable(bool focusable) { focusable_ = focusable; }

  bool ClipChildren() const { return clip_children_; }
  void SetClipChildren(bool clip);

  // Returns true when this widget actively consumes text keys (e.g. Space, B,
  // Delete, arrows) so Window skips kWhenNotEditingText shortcuts.
  virtual bool WantsTextInput() const { return false; }

  // Returns true when this widget consumes Tab / Shift+Tab for indentation
  // instead of moving keyboard focus (Ctrl+Tab still cycles focus).
  virtual bool WantsTabInput() const { return false; }

  const WidgetState& State() const { return state_; }

  void SetStyleOverride(StyleOverride style);
  const StyleOverride& Style() const { return style_override_; }

  void SetTooltip(std::string tooltip) { tooltip_ = std::move(tooltip); }
  std::string_view Tooltip() const { return tooltip_; }

  SizeMetrics Measure(const MeasureContext& ctx, Size available);
  virtual void Arrange(Rect bounds);
  virtual bool IsHeightForWidth() const { return false; }

  void MarkLayoutDirty();
  void MarkPaintDirty();
  void InvalidateSubtreeLayout();

  virtual void Paint(IRenderContext& ctx);
  virtual Widget* HitTest(Point local_point);
  virtual CursorType CursorAt(Point local_point) const;

  virtual void OnMouseEnter();
  virtual void OnMouseLeave();
  virtual EventResult OnMouseMove(const MouseEvent& event);
  virtual EventResult OnMouseDown(const MouseEvent& event);
  virtual EventResult OnMouseUp(const MouseEvent& event);
  virtual EventResult OnMouseWheel(const MouseEvent& event);
  virtual EventResult OnKeyDown(const KeyEvent& event);
  virtual EventResult OnKeyUp(const KeyEvent& event);
  virtual EventResult OnTextInput(const TextInputEvent& event);
  virtual void OnFocusGained();
  virtual void OnFocusLost();

 protected:
  void AddChild(Widget& child);
  void RemoveChild(Widget& child);
  virtual void OnChildRemoved(Widget* child);

  virtual SizeMetrics MeasureCore(const MeasureContext& ctx, Size available);
  virtual void PaintSelf(IRenderContext& ctx);
  const ISurfacePainter& SurfacePainter() const;

  WidgetState state_{};
  StyleOverride style_override_{};
  std::string tooltip_;
  Rect bounds_{};

 private:
  friend class Window;
  void SetOwnerWindowRecursive(Window* window);

  Widget* parent_ = nullptr;
  Widget* first_child_ = nullptr;
  Widget* last_child_ = nullptr;
  Widget* prev_sibling_ = nullptr;
  Widget* next_sibling_ = nullptr;
  Window* window_ = nullptr;

  bool visible_ = true;
  bool focusable_ = false;
  bool clip_children_ = false;
  bool layout_dirty_ = true;
  bool has_cached_measure_ = false;
  Size cached_available_{};
  SizeMetrics cached_metrics_{};
};

}  // namespace cppaint
