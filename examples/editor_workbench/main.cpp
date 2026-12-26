// cppaint v1.0 Example — Mini 2D Sprite & Rig Editor Workbench
//
// Demonstrates ALL v1.0 features working together cleanly:
// - Pixel-art Bitmap rendering (CreateBitmap / DrawBitmap nearest-neighbor)
// - FillPolygon + dashed selection outline (LineStyle::kDashed)
// - TabBar (Slice / Rig / Animate) sharing one Canvas
// - ToggleButton tool palette + ColorPicker swatch popup
// - TreeView backed by ITreeModel (Torso -> Arm -> Slingshot)
// - Collapsible Splitter hiding Timeline outside Animate mode
// - Canvas focus, on_key_down / on_key_up Space-pan, kCrosshair / kMove cursor
// - Focus-safe ShortcutScope::kWhenNotEditingText vs kGlobal
// - Window::SetMinSize, on_files_dropped, and custom modal Dialog::ShowModal

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "cppaint/core/application.hpp"
#include "cppaint/core/theme.hpp"
#include "cppaint/layout/box_layout.hpp"
#include "cppaint/layout/splitter.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/canvas.hpp"
#include "cppaint/widgets/color_picker.hpp"
#include "cppaint/widgets/dialog.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/tab_bar.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/toggle_button.hpp"
#include "cppaint/widgets/tree_view.hpp"
#include "cppaint/widgets/window.hpp"

namespace {

class SampleRigModel : public cppaint::ITreeModel {
 public:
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
        return "Torso (Root)";
      case 2:
        return "Right Arm";
      case 3:
        return "Slingshot";
      case 4:
        return "Head";
      default:
        return "";
    }
  }
};

class ExportDialog : public cppaint::Dialog {
 public:
  ExportDialog() {
    SetTitle("Export Settings");
    SetSize({340.0f, 160.0f});
    info_.SetText("Ready to export sprite sheet & rig JSON.");
    ok_btn_.SetText("Export");
    ok_btn_.on_click = [this]() { EndDialog(cppaint::DialogResult::kOk); };
    cancel_btn_.SetText("Cancel");
    cancel_btn_.on_click = [this]() {
      EndDialog(cppaint::DialogResult::kCancel);
    };
    buttons_.SetSpacing(8.0f);
    buttons_.Add(cancel_btn_, {.flex = 1.0f});
    buttons_.Add(ok_btn_, {.flex = 1.0f});
    root_.SetPadding({16.0f, 16.0f, 16.0f, 16.0f});
    root_.SetSpacing(14.0f);
    root_.Add(info_, {.flex = 1.0f});
    root_.Add(buttons_);
    SetRoot(&root_);
  }

 private:
  cppaint::VBox root_;
  cppaint::Label info_;
  cppaint::HBox buttons_;
  cppaint::Button cancel_btn_;
  cppaint::Button ok_btn_;
};

std::vector<uint8_t> BuildSamplePixelArt(int w, int h) {
  std::vector<uint8_t> rgba(static_cast<size_t>(w * h * 4), 0);
  auto put = [&](int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    const size_t idx = static_cast<size_t>((y * w + x) * 4);
    rgba[idx + 0] = r;
    rgba[idx + 1] = g;
    rgba[idx + 2] = b;
    rgba[idx + 3] = a;
  };
  for (int y = 2; y < 14; ++y) {
    for (int x = 4; x < 12; ++x) {
      put(x, y, 76, 154, 255, 255);
    }
  }
  put(6, 5, 255, 255, 255, 255);
  put(9, 5, 255, 255, 255, 255);
  put(6, 9, 255, 214, 70, 255);
  put(7, 9, 255, 214, 70, 255);
  put(8, 9, 255, 214, 70, 255);
  put(9, 9, 255, 214, 70, 255);
  return rgba;
}

class EditorWorkbenchWindow : public cppaint::Window {
 public:
  EditorWorkbenchWindow() {
    SetTitle("cppaint v1.0 — Editor Workbench");
    SetSize({880.0f, 560.0f});
    SetMinSize({640.0f, 400.0f});
    SetAcceptFileDrop(true);
    SetTheme(cppaint::Theme::Dark());

    on_files_dropped = [this](const std::vector<std::filesystem::path>& files) {
      if (!files.empty()) {
        status_.SetText("Dropped file: " + files.front().filename().string());
      }
    };

    // Focus-safe shortcuts: Space won't steal typing from name_box_!
    AddShortcut(
        {.key_code = 'E', .ctrl = true},
        [this]() { OpenExportDialog(); },
        ShortcutScope::kGlobal);
    AddShortcut(
        {.key_code = 'B'},
        [this]() {
          brush_btn_.SetToggled(true);
          lasso_btn_.SetToggled(false);
          status_.SetText("Tool: Brush (shortcut B)");
        },
        ShortcutScope::kWhenNotEditingText);

    // Top mode TabBar (no content ownership — shares the same Canvas!).
    mode_bar_.AddTab("Slice");
    mode_bar_.AddTab("Rig");
    mode_bar_.AddTab("Animate");
    mode_bar_.on_tab_changed = [this](size_t idx) {
      timeline_panel_.SetVisible(idx == 2);
      canvas_.Redraw();
      status_.SetText(idx == 2 ? "Mode: Animate (Timeline visible)"
                               : (idx == 1 ? "Mode: Rig" : "Mode: Slice"));
    };

    // Left panel: TreeView + tool toggles + ColorPicker + TextBox.
    rig_tree_.SetModel(&rig_model_);
    rig_tree_.ExpandAll();
    rig_tree_.on_selection_changed = [this](std::optional<cppaint::TreeNodeId> id) {
      if (id.has_value()) {
        name_box_.SetText(rig_model_.NodeText(*id));
      }
    };

    brush_btn_.SetToggled(true);
    brush_btn_.on_toggled = [this](bool on) {
      if (on) lasso_btn_.SetToggled(false);
      status_.SetText("Tool: Brush");
    };
    lasso_btn_.on_toggled = [this](bool on) {
      if (on) brush_btn_.SetToggled(false);
      status_.SetText("Tool: Lasso");
    };

    color_picker_.SetColor(accent_color_);
    color_picker_.SetShowAlpha(true);
    color_picker_.on_color_changed = [this](cppaint::Color c) {
      accent_color_ = c;
      canvas_.Redraw();
    };

    export_btn_.on_click = [this]() { OpenExportDialog(); };
    name_box_.SetPlaceholder("Part name (Space/B safe)...");

    tools_row_.SetSpacing(6.0f);
    tools_row_.Add(brush_btn_, {.flex = 1.0f});
    tools_row_.Add(lasso_btn_, {.flex = 1.0f});

    sidebar_.SetPadding({10.0f, 10.0f, 10.0f, 10.0f});
    sidebar_.SetSpacing(8.0f);
    sidebar_.Add(tools_row_);
    sidebar_.Add(color_picker_);
    sidebar_.Add(name_box_);
    sidebar_.Add(rig_tree_, {.flex = 1.0f});
    sidebar_.Add(export_btn_);

    // Center Canvas with pixel-art bitmap, polygon lasso, dashed guide, pan.
    canvas_.on_cursor_at = [this](cppaint::Point) {
      return panning_ ? cppaint::CursorType::kMove
                      : cppaint::CursorType::kCrosshair;
    };
    canvas_.on_key_down = [this](const cppaint::KeyEvent& e) {
      if (e.key_code == cppaint::key_code::kSpace) {
        panning_ = true;
        return cppaint::EventResult::kHandled;
      }
      return cppaint::EventResult::kIgnored;
    };
    canvas_.on_key_up = [this](const cppaint::KeyEvent& e) {
      if (e.key_code == cppaint::key_code::kSpace) {
        panning_ = false;
        return cppaint::EventResult::kHandled;
      }
      return cppaint::EventResult::kIgnored;
    };
    canvas_.on_mouse_down = [this](const cppaint::MouseEvent& ev) {
      if (panning_) {
        dragging_pan_ = true;
        pan_start_ = ev.position;
        pan_origin_ = pan_offset_;
        return cppaint::EventResult::kHandled;
      }
      return cppaint::EventResult::kIgnored;
    };
    canvas_.on_mouse_move = [this](const cppaint::MouseEvent& ev) {
      if (dragging_pan_) {
        pan_offset_ = pan_origin_ + (ev.position - pan_start_);
        canvas_.Redraw();
        return cppaint::EventResult::kHandled;
      }
      return cppaint::EventResult::kIgnored;
    };
    canvas_.on_mouse_up = [this](const cppaint::MouseEvent&) {
      dragging_pan_ = false;
      return cppaint::EventResult::kHandled;
    };
    canvas_.on_paint = [this](cppaint::IRenderContext& ctx,
                              cppaint::Rect bounds) {
      PaintWorkspace(ctx, bounds);
    };

    // Collapsible Timeline panel (hidden until Animate tab is selected).
    timeline_panel_.SetPadding({12.0f, 10.0f, 12.0f, 10.0f});
    timeline_panel_.Add(timeline_label_);
    timeline_panel_.SetVisible(false);

    center_split_.SetRatio(0.72f);
    center_split_.SetMinPaneSize(90.0f);
    center_split_.SetPanes(canvas_, timeline_panel_);

    main_split_.SetRatio(0.28f);
    main_split_.SetMinPaneSize(180.0f);
    main_split_.SetPanes(sidebar_, center_split_);

    status_.SetText("Hold Space + drag to pan | Press B for Brush | Ctrl+E Export | Drop files onto window");

    root_.Add(mode_bar_);
    root_.Add(main_split_, {.flex = 1.0f});
    status_wrap_.SetPadding({10.0f, 4.0f, 10.0f, 6.0f});
    status_wrap_.Add(status_);
    root_.Add(status_wrap_);
    SetRoot(&root_);
  }

 private:
  void OpenExportDialog() {
    ExportDialog dlg;
    const int res = dlg.ShowModal(*this);
    status_.SetText(res == static_cast<int>(cppaint::DialogResult::kOk)
                        ? "Export confirmed via modal Dialog!"
                        : "Export cancelled.");
  }

  void PaintWorkspace(cppaint::IRenderContext& ctx, cppaint::Rect bounds) {
    if (!sprite_bmp_.IsValid()) {
      const auto rgba = BuildSamplePixelArt(16, 16);
      sprite_bmp_ = ctx.CreateBitmap(16, 16, rgba,
                                     cppaint::PixelFormat::kRgba8Straight);
    }

    const cppaint::Theme& theme = ctx.CurrentTheme();
    ctx.FillRect(bounds, theme.bg_window);

    ctx.PushOffset(pan_offset_);
    const cppaint::Rect sprite_dst{
        bounds.width * 0.5f - 96.0f, bounds.height * 0.5f - 96.0f, 192.0f, 192.0f};
    ctx.FillRect(sprite_dst, theme.bg_control);
    ctx.DrawBitmap(sprite_bmp_, sprite_dst, std::nullopt, 1.0f,
                   cppaint::BitmapInterpolation::kNearestNeighbor);
    ctx.StrokeRect(sprite_dst, theme.accent, 1.5f, cppaint::LineStyle::kDashed);

    // Semi-transparent selection polygon overlay.
    const std::array<cppaint::Point, 4> lasso{{
        {sprite_dst.x - 16.0f, sprite_dst.y + 12.0f},
        {sprite_dst.x + 80.0f, sprite_dst.y - 18.0f},
        {sprite_dst.x + 120.0f, sprite_dst.y + 60.0f},
        {sprite_dst.x + 12.0f, sprite_dst.y + 90.0f},
    }};
    cppaint::Color poly_fill = accent_color_;
    poly_fill.a = 0.22f;
    ctx.FillPolygon(lasso, poly_fill);
    ctx.DrawPolyline(lasso, accent_color_, 1.5f, cppaint::LineStyle::kDashed);
    ctx.PopOffset();
  }

  SampleRigModel rig_model_;
  cppaint::BitmapHandle sprite_bmp_{};
  cppaint::Color accent_color_ = cppaint::Color::FromRgba8(76, 154, 255);
  bool panning_ = false;
  bool dragging_pan_ = false;
  cppaint::Point pan_start_{};
  cppaint::Point pan_offset_{};
  cppaint::Point pan_origin_{};

  cppaint::VBox root_;
  cppaint::TabBar mode_bar_;
  cppaint::Splitter main_split_{cppaint::SplitOrientation::kHorizontal};
  cppaint::Splitter center_split_{cppaint::SplitOrientation::kVertical};
  cppaint::VBox sidebar_;
  cppaint::HBox tools_row_;
  cppaint::ToggleButton brush_btn_{"Brush"};
  cppaint::ToggleButton lasso_btn_{"Lasso"};
  cppaint::ColorPicker color_picker_;
  cppaint::TextBox name_box_;
  cppaint::TreeView rig_tree_;
  cppaint::Button export_btn_{"Export (Ctrl+E)"};
  cppaint::Canvas canvas_;
  cppaint::VBox timeline_panel_;
  cppaint::Label timeline_label_{"Timeline Panel (Visible only in Animate mode — drag divider!)"};
  cppaint::VBox status_wrap_;
  cppaint::Label status_;
};

}  // namespace

int main() {
  cppaint::Application app;
  EditorWorkbenchWindow window;
  window.Show();
  return app.Run();
}
