#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "cppaint/core/events.hpp"
#include "cppaint/core/geometry.hpp"
#include "cppaint/core/image.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/layout/splitter.hpp"
#include "cppaint/widgets/canvas.hpp"
#include "cppaint/widgets/color_picker.hpp"
#include "cppaint/widgets/combo_box.hpp"
#include "cppaint/widgets/dialog.hpp"
#include "cppaint/widgets/image_view.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/tab_bar.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/toggle_button.hpp"
#include "cppaint/widgets/tree_view.hpp"
#include "cppaint/widgets/window.hpp"
#include "mock_platform.hpp"
#include "test_harness.hpp"

namespace {

class RigTreeModel : public cppaint::ITreeModel {
 public:
  // 1: Torso -> [2: Arm -> [3: Slingshot], 4: Head]
  size_t RootCount() const override { return 1; }
  cppaint::TreeNodeId RootId(size_t) const override { return 1; }

  size_t ChildCount(cppaint::TreeNodeId node) const override {
    if (node == 1) return 2;
    if (node == 2) return 1;
    return 0;
  }

  cppaint::TreeNodeId ChildId(cppaint::TreeNodeId node,
                              size_t index) const override {
    if (node == 1) return index == 0 ? 2 : 4;
    if (node == 2) return 3;
    return 0;
  }

  std::string NodeText(cppaint::TreeNodeId node) const override {
    switch (node) {
      case 1:
        return "Torso";
      case 2:
        return "Arm";
      case 3:
        return "Slingshot";
      case 4:
        return "Head";
      default:
        return "";
    }
  }
};

}  // namespace

CPPAINT_TEST(BitmapLifecycleUpdateRegionAndNearestNeighborDraw) {
  cppaint::test::MockRenderContext ctx;
  std::vector<uint8_t> pixels(4 * 4 * 4, 0xFF);
  const auto handle =
      ctx.CreateBitmap(4, 4, pixels, cppaint::PixelFormat::kRgba8Straight);
  CPPAINT_EXPECT_TRUE(handle.IsValid());

  std::vector<uint8_t> patch = {10, 20, 30, 255};
  ctx.UpdateBitmapRegion(handle, 1, 2, 1, 1, patch);
  CPPAINT_EXPECT_EQ(ctx.bitmap_update_region_calls, 1);
  CPPAINT_EXPECT_EQ(ctx.bitmaps[handle.id].data[(2 * 4 + 1) * 4 + 0], 10);

  ctx.DrawBitmap(handle, {10.0f, 20.0f, 32.0f, 32.0f},
                 cppaint::Rect{0.0f, 0.0f, 4.0f, 4.0f}, 0.5f,
                 cppaint::BitmapInterpolation::kNearestNeighbor);
  CPPAINT_EXPECT_EQ(ctx.draw_bitmap_calls, 1);
  CPPAINT_EXPECT_EQ(ctx.last_bitmap_interpolation,
                    cppaint::BitmapInterpolation::kNearestNeighbor);
  CPPAINT_EXPECT_NEAR(ctx.last_bitmap_opacity, 0.5f, 0.01f);

  ctx.DestroyBitmap(handle);
  CPPAINT_EXPECT_TRUE(ctx.bitmaps.empty());
}

CPPAINT_TEST(PolygonDashedLinesAndTransform2D) {
  cppaint::test::MockRenderContext ctx;
  const std::array<cppaint::Point, 3> tri{
      {{0.0f, 0.0f}, {10.0f, 0.0f}, {5.0f, 10.0f}}};
  ctx.FillPolygon(tri, cppaint::Color::FromRgba8(255, 0, 0, 128));
  CPPAINT_EXPECT_EQ(ctx.fill_polygon_calls, 1);
  CPPAINT_EXPECT_EQ(ctx.last_polygon_vertex_count, 3u);

  ctx.DrawLine({0.0f, 0.0f}, {100.0f, 0.0f},
               cppaint::Color::FromRgba8(255, 255, 255), 1.0f,
               cppaint::LineStyle::kDashed);
  CPPAINT_EXPECT_EQ(ctx.last_line_style, cppaint::LineStyle::kDashed);

  const auto t = cppaint::Transform2D::Scale(2.0f, 3.0f).Multiply(
      cppaint::Transform2D::Translation(10.0f, 20.0f));
  const cppaint::Point p = t.TransformPoint({5.0f, 4.0f});
  CPPAINT_EXPECT_NEAR(p.x, 20.0f, 0.01f);
  CPPAINT_EXPECT_NEAR(p.y, 32.0f, 0.01f);

  ctx.PushTransform(t);
  CPPAINT_EXPECT_EQ(ctx.transform_stack.size(), 1u);
  ctx.PopTransform();
  CPPAINT_EXPECT_TRUE(ctx.transform_stack.empty());
}

CPPAINT_TEST(ShortcutScopeProtectsTextBoxInput) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({320.0f, 160.0f});

  cppaint::VBox root;
  cppaint::TextBox box;
  cppaint::Canvas canvas;
  root.Add(box);
  root.Add(canvas);
  window.SetRoot(&root);
  window.OnPaint();

  int global_hits = 0;
  int editor_hits = 0;

  window.AddShortcut({.key_code = 'S', .ctrl = true},
                     [&]() { ++global_hits; },
                     cppaint::Window::ShortcutScope::kGlobal);
  window.AddShortcut({.key_code = cppaint::key_code::kSpace},
                     [&]() { ++editor_hits; },
                     cppaint::Window::ShortcutScope::kWhenNotEditingText);

  // TextBox focused: Space must NOT fire kWhenNotEditingText shortcut.
  window.SetFocus(&box);
  window.OnKeyDown({.key_code = cppaint::key_code::kSpace});
  CPPAINT_EXPECT_EQ(editor_hits, 0);

  // Global Ctrl+S still fires even while editing text.
  window.OnKeyDown({.key_code = 'S', .ctrl = true});
  CPPAINT_EXPECT_EQ(global_hits, 1);

  // Canvas focused: Space fires kWhenNotEditingText shortcut.
  window.SetFocus(&canvas);
  window.OnKeyDown({.key_code = cppaint::key_code::kSpace});
  CPPAINT_EXPECT_EQ(editor_hits, 1);
}

CPPAINT_TEST(CanvasReceivesKeyDownKeyUpAndDynamicCursor) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({240.0f, 180.0f});

  cppaint::Canvas canvas;
  bool panning = false;
  int key_downs = 0;
  int key_ups = 0;

  canvas.on_key_down = [&](const cppaint::KeyEvent& e) {
    if (e.key_code == cppaint::key_code::kSpace) {
      panning = true;
      ++key_downs;
      return cppaint::EventResult::kHandled;
    }
    return cppaint::EventResult::kIgnored;
  };
  canvas.on_key_up = [&](const cppaint::KeyEvent& e) {
    if (e.key_code == cppaint::key_code::kSpace) {
      panning = false;
      ++key_ups;
      return cppaint::EventResult::kHandled;
    }
    return cppaint::EventResult::kIgnored;
  };
  canvas.on_cursor_at = [&](cppaint::Point) {
    return panning ? cppaint::CursorType::kMove
                   : cppaint::CursorType::kCrosshair;
  };

  window.SetRoot(&canvas);
  window.OnPaint();

  // Clicking Canvas focuses it automatically.
  window.OnMouseDown(
      {.position = {40.0f, 40.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_EQ(window.FocusedWidget(), &canvas);

  window.OnMouseMove({.position = {50.0f, 50.0f}});
  CPPAINT_EXPECT_EQ(factory.last_created->last_cursor,
                    cppaint::CursorType::kCrosshair);

  window.OnKeyDown({.key_code = cppaint::key_code::kSpace});
  CPPAINT_EXPECT_EQ(key_downs, 1);
  window.OnMouseMove({.position = {55.0f, 50.0f}});
  CPPAINT_EXPECT_EQ(factory.last_created->last_cursor,
                    cppaint::CursorType::kMove);

  factory.last_created->SimulateKeyUp({.key_code = cppaint::key_code::kSpace});
  CPPAINT_EXPECT_EQ(key_ups, 1);
  CPPAINT_EXPECT_TRUE(!panning);
}

CPPAINT_TEST(SplitterCollapsesHiddenPaneAndRestoresRatio) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({306.0f, 200.0f});

  cppaint::Splitter splitter(cppaint::SplitOrientation::kVertical);
  cppaint::Canvas top;
  cppaint::Label bottom("Timeline");
  splitter.SetRatio(0.70f);
  splitter.SetPanes(top, bottom);

  window.SetRoot(&splitter);
  window.OnPaint();
  const float original_top_h = top.Bounds().height;

  // Hide bottom pane -> top takes 100% height, handle disappears.
  bottom.SetVisible(false);
  window.OnPaint();
  CPPAINT_EXPECT_NEAR(top.Bounds().height, 200.0f, 0.1f);
  CPPAINT_EXPECT_EQ(splitter.CursorAt({100.0f, original_top_h + 2.0f}),
                    cppaint::CursorType::kArrow);

  // Show bottom pane again -> previous ratio is restored.
  bottom.SetVisible(true);
  window.OnPaint();
  CPPAINT_EXPECT_NEAR(top.Bounds().height, original_top_h, 0.1f);
}

CPPAINT_TEST(TabBarAndToggleButtonWorkWithoutOwningContent) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({360.0f, 120.0f});

  cppaint::VBox root;
  cppaint::TabBar tabs;
  tabs.AddTab("Slice");
  tabs.AddTab("Rig");
  tabs.AddTab("Animate");
  size_t active_mode = 0;
  tabs.on_tab_changed = [&](size_t idx) { active_mode = idx; };

  cppaint::ToggleButton brush("Brush");
  bool brush_active = false;
  brush.on_toggled = [&](bool on) { brush_active = on; };

  root.Add(tabs);
  root.Add(brush);
  window.SetRoot(&root);
  window.OnPaint();

  window.SetFocus(&tabs);
  window.OnKeyDown({.key_code = cppaint::key_code::kRight});
  CPPAINT_EXPECT_EQ(active_mode, 1u);

  window.SetFocus(&brush);
  window.OnKeyDown({.key_code = cppaint::key_code::kSpace});
  CPPAINT_EXPECT_TRUE(brush.IsToggled());
  CPPAINT_EXPECT_TRUE(brush_active);
}

CPPAINT_TEST(TreeViewExpandsCollapsesAndNavigatesWithKeys) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({240.0f, 200.0f});

  RigTreeModel model;
  cppaint::TreeView tree;
  tree.SetModel(&model);
  window.SetRoot(&tree);
  window.OnPaint();
  window.SetFocus(&tree);

  std::optional<cppaint::TreeNodeId> selected;
  tree.on_selection_changed = [&](std::optional<cppaint::TreeNodeId> id) {
    selected = id;
  };

  window.OnKeyDown({.key_code = cppaint::key_code::kDown});  // Torso (1)
  CPPAINT_EXPECT_TRUE(selected.has_value() && *selected == 1u);

  window.OnKeyDown({.key_code = cppaint::key_code::kRight});  // Expand Torso
  CPPAINT_EXPECT_TRUE(tree.IsExpanded(1));

  window.OnKeyDown({.key_code = cppaint::key_code::kDown});  // Arm (2)
  CPPAINT_EXPECT_TRUE(selected.has_value() && *selected == 2u);

  window.OnKeyDown({.key_code = cppaint::key_code::kRight});  // Expand Arm
  window.OnKeyDown({.key_code = cppaint::key_code::kDown});   // Slingshot (3)
  CPPAINT_EXPECT_TRUE(selected.has_value() && *selected == 3u);

  window.OnKeyDown({.key_code = cppaint::key_code::kLeft});  // Jump to Arm
  CPPAINT_EXPECT_TRUE(selected.has_value() && *selected == 2u);

  window.OnKeyDown({.key_code = cppaint::key_code::kLeft});  // Collapse Arm
  CPPAINT_EXPECT_TRUE(!tree.IsExpanded(2));
}

CPPAINT_TEST(WindowStateFileDropClickCountAndColorPicker) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);

  window.SetMinSize({400.0f, 300.0f});
  CPPAINT_EXPECT_NEAR(factory.last_created->min_size.width, 400.0f, 0.1f);
  CPPAINT_EXPECT_NEAR(factory.last_created->min_size.height, 300.0f, 0.1f);

  window.Maximize();
  CPPAINT_EXPECT_TRUE(window.IsMaximized());
  window.Restore();
  CPPAINT_EXPECT_TRUE(!window.IsMaximized());
  window.Minimize();
  CPPAINT_EXPECT_TRUE(factory.last_created->minimized);

  window.SetAcceptFileDrop(true);
  CPPAINT_EXPECT_TRUE(factory.last_created->accepts_file_drop);
  size_t dropped_count = 0;
  window.on_files_dropped = [&](const std::vector<std::filesystem::path>& f) {
    dropped_count = f.size();
  };
  factory.last_created->SimulateFilesDropped({"a.png", "b.cparig"});
  CPPAINT_EXPECT_EQ(dropped_count, 2u);

  cppaint::Canvas canvas;
  int last_click_count = 0;
  canvas.on_mouse_down = [&](const cppaint::MouseEvent& ev) {
    last_click_count = ev.click_count;
    return cppaint::EventResult::kHandled;
  };
  cppaint::ColorPicker picker(cppaint::Color::FromRgba8(255, 0, 0));
  cppaint::VBox root;
  root.Add(canvas);
  root.Add(picker);
  window.SetRoot(&root);
  window.OnPaint();

  window.OnMouseDown({.position = {10.0f, 10.0f},
                      .button = cppaint::MouseButton::kLeft,
                      .click_count = 2});
  CPPAINT_EXPECT_EQ(last_click_count, 2);

  picker.OpenPopup();
  CPPAINT_EXPECT_TRUE(picker.IsPopupOpen());
  picker.ClosePopup();
  CPPAINT_EXPECT_TRUE(!picker.IsPopupOpen());
}

CPPAINT_TEST(ImageViewUploadsBitmapAndModalDialogReturnsResult) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window owner(factory);
  owner.SetSize({200.0f, 120.0f});

  cppaint::ImageView img_view;
  cppaint::ImageData data{};
  data.width = 2;
  data.height = 2;
  data.rgba8.assign(2 * 2 * 4, 255);
  img_view.SetImage(data);
  owner.SetRoot(&img_view);
  owner.OnPaint();
  CPPAINT_EXPECT_EQ(factory.last_created->render_context.draw_bitmap_calls, 1);

  cppaint::Dialog dlg(factory);
  auto* owner_platform =
      static_cast<cppaint::test::MockPlatformWindow*>(&owner.PlatformWindow());
  factory.on_modal_loop = [&](const std::function<bool()>&) {
    CPPAINT_EXPECT_TRUE(!owner_platform->enabled);
    dlg.EndDialog(cppaint::DialogResult::kOk);
  };

  const int result = dlg.ShowModal(owner);
  CPPAINT_EXPECT_EQ(result, static_cast<int>(cppaint::DialogResult::kOk));
  CPPAINT_EXPECT_TRUE(owner_platform->enabled);
  CPPAINT_EXPECT_TRUE(!factory.quit_called);
}

CPPAINT_TEST(ComboBoxPopupSelectionAllowsReentrantSetItemsAndSelect) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 120.0f});

  cppaint::VBox root;
  cppaint::ComboBox combo;
  combo.SetItems({"Idle", "Walk", "Jump"});
  combo.SetSelectedIndex(0);

  int callback_count = 0;
  size_t received_index = 999;
  combo.on_selection_changed = [&](size_t idx) {
    ++callback_count;
    received_index = idx;
    combo.SetItems({"NewA", "NewB"});
    combo.SetSelectedIndex(1);
  };

  root.Add(combo);
  window.SetRoot(&root);
  window.OnPaint();

  combo.OpenPopup();
  CPPAINT_EXPECT_TRUE(combo.IsPopupOpen());
  CPPAINT_EXPECT_TRUE(factory.last_popup != nullptr);

  // Row 1 inside PopupListWidget (1px border + 28px row 0).
  factory.last_popup->SimulateMouseDown(
      {.position = {20.0f, 39.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_EQ(callback_count, 0);
  CPPAINT_EXPECT_TRUE(!factory.last_popup->visible);

  factory.dispatcher.Drain();
  CPPAINT_EXPECT_EQ(callback_count, 1);
  CPPAINT_EXPECT_EQ(received_index, 1u);
  CPPAINT_EXPECT_TRUE(!combo.IsPopupOpen());
  CPPAINT_EXPECT_EQ(combo.Items().size(), 2u);
  CPPAINT_EXPECT_TRUE(combo.SelectedIndex().has_value() &&
                      *combo.SelectedIndex() == 1u);
  CPPAINT_EXPECT_EQ(combo.SelectedText(), "NewB");
}

CPPAINT_TEST(ColorPickerPopupCallbackAllowsReentrantClosePopup) {
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({300.0f, 120.0f});

  cppaint::VBox root;
  cppaint::ColorPicker picker(cppaint::Color::FromRgba8(76, 154, 255));

  int callback_count = 0;
  cppaint::Color received_color{};
  picker.on_color_changed = [&](cppaint::Color c) {
    ++callback_count;
    received_color = c;
    picker.ClosePopup();
    picker.SetShowAlpha(true);
  };

  root.Add(picker);
  window.SetRoot(&root);
  window.OnPaint();

  picker.OpenPopup();
  CPPAINT_EXPECT_TRUE(picker.IsPopupOpen());
  CPPAINT_EXPECT_TRUE(factory.last_popup != nullptr);

  // First swatch inside 10px padding -> white (255, 255, 255).
  factory.last_popup->SimulateMouseDown(
      {.position = {16.0f, 16.0f}, .button = cppaint::MouseButton::kLeft});
  CPPAINT_EXPECT_EQ(callback_count, 0);

  factory.dispatcher.Drain();
  CPPAINT_EXPECT_EQ(callback_count, 1);
  CPPAINT_EXPECT_TRUE(!picker.IsPopupOpen());
  CPPAINT_EXPECT_TRUE(picker.ShowAlpha());
  CPPAINT_EXPECT_EQ(received_color, cppaint::Color::FromRgba8(255, 255, 255));
}

CPPAINT_TEST(SplitterClipsPanesAndWidgetSetClipChildrenWorks) {
  // Part 1: Splitter clips each visible pane to its own local bounds.
  cppaint::test::MockPlatformFactory factory;
  cppaint::Window window(factory);
  window.SetSize({306.0f, 200.0f});

  cppaint::Splitter splitter(cppaint::SplitOrientation::kHorizontal);
  cppaint::Label left("Left Pane");
  cppaint::Label right("Right Pane");
  splitter.SetRatio(0.5f);
  splitter.SetPanes(left, right);
  window.SetRoot(&splitter);
  window.OnPaint();

  auto& ctx = factory.last_created->render_context;
  CPPAINT_EXPECT_EQ(ctx.push_clip_calls, 2);
  CPPAINT_EXPECT_EQ(ctx.pop_clip_calls, 2);
  CPPAINT_EXPECT_TRUE(ctx.clip_stack.empty());
  CPPAINT_EXPECT_EQ(ctx.recorded_clips[0], left.Bounds().LocalRect());
  CPPAINT_EXPECT_EQ(ctx.recorded_clips[1], right.Bounds().LocalRect());

  // Collapsing second pane leaves one clip spanning the full width.
  right.SetVisible(false);
  ctx.recorded_clips.clear();
  ctx.push_clip_calls = 0;
  ctx.pop_clip_calls = 0;
  window.OnPaint();
  CPPAINT_EXPECT_EQ(ctx.push_clip_calls, 1);
  CPPAINT_EXPECT_EQ(ctx.pop_clip_calls, 1);
  CPPAINT_EXPECT_TRUE(ctx.clip_stack.empty());
  CPPAINT_EXPECT_NEAR(ctx.recorded_clips[0].width, 306.0f, 0.1f);

  // Part 2: Widget::SetClipChildren is opt-in (default false).
  cppaint::test::MockPlatformFactory factory2;
  cppaint::Window window2(factory2);
  window2.SetSize({200.0f, 80.0f});

  cppaint::HBox box;
  cppaint::Label child("Hello");
  box.Add(child);
  window2.SetRoot(&box);

  auto& ctx2 = factory2.last_created->render_context;
  CPPAINT_EXPECT_TRUE(!box.ClipChildren());
  window2.OnPaint();
  CPPAINT_EXPECT_EQ(ctx2.push_clip_calls, 0);

  box.SetClipChildren(true);
  CPPAINT_EXPECT_TRUE(box.ClipChildren());
  window2.OnPaint();
  CPPAINT_EXPECT_EQ(ctx2.push_clip_calls, 1);
  CPPAINT_EXPECT_EQ(ctx2.pop_clip_calls, 1);
  CPPAINT_EXPECT_TRUE(ctx2.clip_stack.empty());
  CPPAINT_EXPECT_EQ(ctx2.recorded_clips[0], box.Bounds().LocalRect());
}
