#include "cppaint/widgets/window.hpp"

#include <algorithm>
#include <cassert>
#include <stdexcept>
#include <utility>
#include <vector>

#include "cppaint/core/application.hpp"

namespace cppaint {

namespace {

IPlatformFactory& RequireCurrentFactory() {
  Application* app = Application::Current();
  if (app == nullptr) {
    throw std::runtime_error(
        "cppaint::Window requires an active cppaint::Application instance.");
  }
  return app->PlatformFactory();
}

}  // namespace

class Window::TooltipContentWidget : public Widget {
 public:
  explicit TooltipContentWidget(std::string text) : text_(std::move(text)) {}

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size /*available*/) override {
    const Theme& theme = ctx.CurrentTheme();
    FontDesc font = theme.DefaultFont();
    font.size = 12.5f;
    const Size sz = ctx.TextMeasurer().MeasureText(text_, font, 320.0f);
    return {.min = {sz.width + 14.0f, sz.height + 8.0f},
            .preferred = {sz.width + 14.0f, sz.height + 8.0f},
            .max = {340.0f, 120.0f}};
  }

  void PaintSelf(IRenderContext& ctx) override {
    const Theme& theme = ctx.CurrentTheme();
    const Rect local = bounds_.LocalRect();
    ctx.FillRect(local, theme.bg_control);
    ctx.StrokeRect(local, theme.border, 1.0f);
    FontDesc font = theme.DefaultFont();
    font.size = 12.5f;
    ctx.DrawString(text_, local.Deflate({7.0f, 3.0f, 7.0f, 3.0f}), font,
                   theme.text_primary, TextAlignment::kLeading,
                   TextAlignment::kCenter, TextOverflow::kWrap);
  }

 private:
  std::string text_;
};

Window::Window() : Window(RequireCurrentFactory()) {}

Window::Window(IPlatformFactory& factory)
    : factory_(factory),
      platform_window_(nullptr),
      alive_token_(std::make_shared<bool>(true)) {
  platform_window_ =
      factory_.CreatePlatformWindow(*this, {640.0f, 480.0f}, "cppaint");
  platform_window_->RenderContext().SetTheme(theme_);
  SyncDarkTitleBar();
  if (Application* app = Application::Current()) {
    app->RegisterWindow();
    registered_with_app_ = true;
  }
}

Window::Window(IPlatformFactory& factory, NonRegisteringTag)
    : factory_(factory),
      platform_window_(nullptr),
      alive_token_(std::make_shared<bool>(true)) {
  platform_window_ =
      factory_.CreatePlatformWindow(*this, {640.0f, 480.0f}, "cppaint");
  platform_window_->RenderContext().SetTheme(theme_);
  SyncDarkTitleBar();
}

Window::Window(IPlatformFactory& factory, Window* owner, Rect anchor_screen_dip,
               Size popup_size_dip)
    : factory_(factory),
      platform_window_(nullptr),
      alive_token_(std::make_shared<bool>(true)),
      is_popup_(true) {
  if (owner != nullptr) {
    theme_ = owner->CurrentTheme();
  }
  platform_window_ = factory_.CreatePopupWindow(
      *this, owner != nullptr ? &owner->PlatformWindow() : nullptr,
      anchor_screen_dip, popup_size_dip);
  platform_window_->RenderContext().SetTheme(theme_);
}

Window::~Window() {
  HideTooltip();
  for (const auto& [id, entry] : timers_) {
    if (platform_window_) {
      platform_window_->StopTimer(id);
    }
  }
  timers_.clear();
  stop_source_.request_stop();
  if (alive_token_) {
    *alive_token_ = false;
  }
  if (root_ != nullptr) {
    root_->SetOwnerWindowRecursive(nullptr);
    root_ = nullptr;
  }
  platform_window_.reset();
  if (registered_with_app_) {
    if (Application* app = Application::Current()) {
      app->UnregisterWindow();
    }
    registered_with_app_ = false;
  }
}

void Window::SetTitle(std::string_view title) {
  platform_window_->SetTitle(title);
}

void Window::SetSize(Size size_dip) {
  platform_window_->SetSize(size_dip);
  RequestLayout();
}

void Window::SetMinSize(Size min_size_dip) {
  platform_window_->SetMinSize(min_size_dip);
}

Size Window::GetSize() const { return platform_window_->GetSize(); }

void Window::Maximize() { platform_window_->Maximize(); }

void Window::Minimize() { platform_window_->Minimize(); }

void Window::Restore() { platform_window_->Restore(); }

bool Window::IsMaximized() const { return platform_window_->IsMaximized(); }

void Window::SetAcceptFileDrop(bool accept) {
  platform_window_->SetAcceptFileDrop(accept);
}

void Window::SetTheme(Theme theme) {
  theme_ = std::move(theme);
  platform_window_->RenderContext().SetTheme(theme_);
  SyncDarkTitleBar();
  if (root_ != nullptr) {
    root_->InvalidateSubtreeLayout();
  }
  RequestLayout();
}

void Window::SyncDarkTitleBar() {
  if (is_popup_ || !platform_window_) {
    return;
  }
  const Color& bg = theme_.bg_window;
  const float luminance = 0.299f * bg.r + 0.587f * bg.g + 0.114f * bg.b;
  platform_window_->SetDarkTitleBar(luminance < 0.5f);
}

void Window::SetSurfacePainter(std::shared_ptr<ISurfacePainter> painter) {
  surface_painter_ =
      painter ? std::move(painter) : std::make_shared<DefaultSurfacePainter>();
  RequestPaint();
}

void Window::SetRoot(Widget* root) {
  if (root_ == root) {
    return;
  }
  if (root_ != nullptr) {
    root_->SetOwnerWindowRecursive(nullptr);
  }
  hovered_ = nullptr;
  captured_ = nullptr;
  focused_ = nullptr;

  root_ = root;
  if (root_ != nullptr) {
    root_->SetOwnerWindowRecursive(this);
  }
  RequestLayout();
}

void Window::SetFocus(Widget* widget) {
  if (widget != nullptr && (!widget->IsVisible() || !widget->IsEnabled() ||
                            !widget->IsFocusable())) {
    widget = nullptr;
  }
  if (focused_ == widget) {
    return;
  }
  if (focused_ != nullptr) {
    focused_->OnFocusLost();
  }
  focused_ = widget;
  if (focused_ != nullptr) {
    focused_->OnFocusGained();
  }
}

void Window::FocusNext(bool reverse) {
  if (root_ == nullptr) {
    return;
  }
  std::vector<Widget*> focusables;
  auto collect = [&](auto&& self, Widget* node) -> void {
    if (node == nullptr || !node->IsVisible() || !node->IsEnabled()) {
      return;
    }
    if (node->IsFocusable()) {
      focusables.push_back(node);
    }
    for (Widget* child = node->FirstChild(); child != nullptr;
         child = child->NextSibling()) {
      self(self, child);
    }
  };
  collect(collect, root_);

  if (focusables.empty()) {
    SetFocus(nullptr);
    return;
  }

  auto it = std::find(focusables.begin(), focusables.end(), focused_);
  if (it == focusables.end()) {
    SetFocus(reverse ? focusables.back() : focusables.front());
    return;
  }

  const size_t idx = static_cast<size_t>(it - focusables.begin());
  const size_t next_idx = reverse
                              ? (idx == 0 ? focusables.size() - 1 : idx - 1)
                              : (idx + 1) % focusables.size();
  SetFocus(focusables[next_idx]);
}

void Window::Show() {
  EnsureLayout();
  platform_window_->Show();
  RequestPaint();
}

void Window::Hide() { platform_window_->Hide(); }

void Window::Close() { platform_window_->Close(); }

uint32_t Window::SetInterval(uint32_t interval_ms,
                             std::function<void()> callback) {
  const uint32_t id = next_timer_id_++;
  timers_[id] = TimerEntry{.callback = std::move(callback), .one_shot = false};
  if (platform_window_) {
    platform_window_->StartTimer(id, std::max<uint32_t>(1, interval_ms));
  }
  return id;
}

uint32_t Window::SetTimeout(uint32_t delay_ms, std::function<void()> callback) {
  const uint32_t id = next_timer_id_++;
  timers_[id] = TimerEntry{.callback = std::move(callback), .one_shot = true};
  if (platform_window_) {
    platform_window_->StartTimer(id, std::max<uint32_t>(1, delay_ms));
  }
  return id;
}

void Window::ClearTimer(uint32_t timer_id) {
  if (timer_id == 0) {
    return;
  }
  timers_.erase(timer_id);
  if (platform_window_) {
    platform_window_->StopTimer(timer_id);
  }
}

void Window::AddShortcut(KeyChord chord, std::function<void()> action,
                         ShortcutScope scope) {
  shortcuts_.push_back({chord, std::move(action), scope});
}

void Window::ClearShortcuts() { shortcuts_.clear(); }

MessageBoxResult Window::ShowMessageBox(std::string_view title,
                                        std::string_view message,
                                        MessageBoxButtons buttons,
                                        MessageBoxIcon icon) {
  return factory_.ShowMessageBox(platform_window_.get(), title, message,
                                 buttons, icon);
}

std::optional<std::filesystem::path> Window::OpenFileDialog(
    std::string_view title, std::span<const FileFilter> filters) {
  return factory_.ShowOpenFileDialog(platform_window_.get(), title, filters);
}

std::optional<std::filesystem::path> Window::SaveFileDialog(
    std::string_view title, std::string_view default_name,
    std::span<const FileFilter> filters) {
  return factory_.ShowSaveFileDialog(platform_window_.get(), title,
                                     default_name, filters);
}

std::optional<std::filesystem::path> Window::SelectFolderDialog(
    std::string_view title) {
  return factory_.ShowSelectFolderDialog(platform_window_.get(), title);
}

void Window::Post(std::function<void()> task) {
  std::weak_ptr<bool> weak_token = alive_token_;
  factory_.Dispatcher().Post([weak_token, task = std::move(task)]() mutable {
    auto token = weak_token.lock();
    if (token && *token && task) {
      task();
    }
  });
}

void Window::RequestLayout() {
  layout_dirty_ = true;
  if (platform_window_) {
    platform_window_->Invalidate();
  }
}

void Window::RequestPaint() {
  if (platform_window_) {
    platform_window_->Invalidate();
  }
}

void Window::NotifyWidgetDestroyed(Widget* widget) {
  if (hovered_ == widget) {
    hovered_ = nullptr;
  }
  if (captured_ == widget) {
    captured_ = nullptr;
    if (platform_window_) {
      platform_window_->ReleaseCapture();
    }
  }
  if (focused_ == widget) {
    focused_ = nullptr;
  }
  if (root_ == widget) {
    root_ = nullptr;
  }
}

Point Window::ClientToScreen(Point client_dip) const {
  return platform_window_->ClientToScreen(client_dip);
}

void Window::EnsureLayout() {
  if (!layout_dirty_ || root_ == nullptr) {
    return;
  }
  const Size client_size = platform_window_->GetSize();
  MeasureContext measure_ctx(theme_, platform_window_->TextMeasurer());
  root_->Measure(measure_ctx, client_size);
  root_->Arrange({0.0f, 0.0f, client_size.width, client_size.height});
  layout_dirty_ = false;
}

void Window::OnResize(Size /*new_size_dip*/) { RequestLayout(); }

void Window::OnPaint() {
  EnsureLayout();

  IRenderContext& ctx = platform_window_->RenderContext();
  ctx.SetTheme(theme_);
  ctx.BeginDraw(platform_window_->GetSize());
  ctx.Clear(theme_.bg_window);

  if (root_ != nullptr) {
    root_->Paint(ctx);
  }

  if (!ctx.EndDraw()) {
    // Device target was recreated; schedule another paint pass.
    RequestPaint();
  }
}

void Window::UpdateHoveredWidget(Point window_point) {
  last_mouse_pos_ = window_point;
  Widget* hit = root_ != nullptr ? root_->HitTest(window_point) : nullptr;
  if (hit == hovered_) {
    return;
  }
  HideTooltip();
  if (hovered_ != nullptr) {
    hovered_->OnMouseLeave();
  }
  hovered_ = hit;
  if (hovered_ != nullptr) {
    hovered_->OnMouseEnter();
    if (!is_popup_ && !hovered_->Tooltip().empty()) {
      Widget* target = hovered_;
      tooltip_timer_id_ = SetTimeout(450, [this, target]() {
        tooltip_timer_id_ = 0;
        if (hovered_ == target && target != nullptr &&
            !target->Tooltip().empty()) {
          ShowTooltipFor(target, last_mouse_pos_);
        }
      });
    }
  }
}

void Window::ShowTooltipFor(Widget* widget, Point window_point) {
  HideTooltip();
  if (widget == nullptr || widget->Tooltip().empty() || !platform_window_) {
    return;
  }
  FontDesc font = theme_.DefaultFont();
  font.size = 12.5f;
  const Size text_sz = platform_window_->TextMeasurer().MeasureText(
      widget->Tooltip(), font, 320.0f);
  const Size popup_size{text_sz.width + 16.0f, text_sz.height + 10.0f};
  const Point screen_pt = ClientToScreen({window_point.x, window_point.y + 18.0f});
  const Rect anchor{screen_pt.x, screen_pt.y, 0.0f, 0.0f};

  tooltip_popup_ = std::make_unique<Window>(factory_, this, anchor, popup_size);
  tooltip_content_ =
      std::make_unique<TooltipContentWidget>(std::string(widget->Tooltip()));
  tooltip_popup_->SetRoot(tooltip_content_.get());
  tooltip_popup_->Show();
}

void Window::HideTooltip() {
  if (tooltip_timer_id_ != 0) {
    ClearTimer(tooltip_timer_id_);
    tooltip_timer_id_ = 0;
  }
  if (tooltip_popup_) {
    tooltip_popup_->SetRoot(nullptr);
    tooltip_popup_.reset();
  }
  tooltip_content_.reset();
}

void Window::UpdateCursor(Point window_point) {
  Widget* target = captured_ != nullptr ? captured_ : hovered_;
  CursorType cursor = CursorType::kArrow;
  if (target != nullptr) {
    const Point local_pt = window_point - target->LocalToWindow({0.0f, 0.0f});
    cursor = target->CursorAt(local_pt);
  }
  platform_window_->SetCursor(cursor);
}

MouseEvent Window::ToLocalMouseEvent(const MouseEvent& window_event,
                                     const Widget& target) {
  MouseEvent local = window_event;
  local.position = window_event.position - target.LocalToWindow({0.0f, 0.0f});
  return local;
}

void Window::OnMouseMove(const MouseEvent& event) {
  EnsureLayout();
  UpdateHoveredWidget(event.position);
  UpdateCursor(event.position);

  Widget* target = captured_ != nullptr ? captured_ : hovered_;
  while (target != nullptr) {
    if (target->OnMouseMove(ToLocalMouseEvent(event, *target)) ==
        EventResult::kHandled) {
      break;
    }
    target = target->Parent();
  }
}

void Window::OnMouseDown(const MouseEvent& event) {
  HideTooltip();
  if (on_before_mouse_down) {
    on_before_mouse_down();
  }
  EnsureLayout();
  UpdateHoveredWidget(event.position);

  // Move keyboard focus to the nearest focusable ancestor of the clicked widget.
  Widget* focus_candidate = hovered_;
  while (focus_candidate != nullptr &&
         (!focus_candidate->IsFocusable() || !focus_candidate->IsEnabled())) {
    focus_candidate = focus_candidate->Parent();
  }
  SetFocus(focus_candidate);

  Widget* target = hovered_;
  while (target != nullptr) {
    if (target->OnMouseDown(ToLocalMouseEvent(event, *target)) ==
        EventResult::kHandled) {
      captured_ = target;
      platform_window_->SetCapture();
      break;
    }
    target = target->Parent();
  }
}

void Window::OnMouseUp(const MouseEvent& event) {
  EnsureLayout();
  UpdateHoveredWidget(event.position);

  Widget* target = captured_ != nullptr ? captured_ : hovered_;
  if (captured_ != nullptr) {
    captured_ = nullptr;
    platform_window_->ReleaseCapture();
  }

  while (target != nullptr) {
    if (target->OnMouseUp(ToLocalMouseEvent(event, *target)) ==
        EventResult::kHandled) {
      break;
    }
    target = target->Parent();
  }
  UpdateCursor(event.position);
}

void Window::OnMouseWheel(const MouseEvent& event) {
  EnsureLayout();
  UpdateHoveredWidget(event.position);

  Widget* target = hovered_;
  while (target != nullptr) {
    if (target->OnMouseWheel(ToLocalMouseEvent(event, *target)) ==
        EventResult::kHandled) {
      break;
    }
    target = target->Parent();
  }
}

void Window::OnMouseLeave() {
  HideTooltip();
  if (hovered_ != nullptr) {
    hovered_->OnMouseLeave();
    hovered_ = nullptr;
  }
}

void Window::OnKeyDown(const KeyEvent& event) {
  // 1. Global shortcuts always fire first (e.g., Ctrl+S, Ctrl+Z).
  for (const auto& sc : shortcuts_) {
    if (sc.scope == ShortcutScope::kGlobal && sc.chord.Matches(event)) {
      if (sc.action) {
        sc.action();
      }
      return;
    }
  }

  // 2. Tab focus navigation (unless focused widget accepts Tab input, e.g.
  // TextArea; Ctrl+Tab always cycles focus).
  if (event.key_code == key_code::kTab &&
      (focused_ == nullptr || !focused_->WantsTabInput() || event.ctrl)) {
    FocusNext(event.shift);
    return;
  }

  // 3. Dispatch to focused widget (bubbling up parent chain).
  Widget* target = focused_;
  while (target != nullptr) {
    if (target->OnKeyDown(event) == EventResult::kHandled) {
      return;
    }
    target = target->Parent();
  }

  // 4. Non-text-editing shortcuts (e.g., Space, B, Delete) fire only if the
  // focused widget is not a text input control and did not consume the key.
  if (focused_ != nullptr && focused_->WantsTextInput()) {
    return;
  }
  for (const auto& sc : shortcuts_) {
    if (sc.scope == ShortcutScope::kWhenNotEditingText &&
        sc.chord.Matches(event)) {
      if (sc.action) {
        sc.action();
      }
      return;
    }
  }
}

void Window::OnKeyUp(const KeyEvent& event) {
  Widget* target = focused_;
  while (target != nullptr) {
    if (target->OnKeyUp(event) == EventResult::kHandled) {
      break;
    }
    target = target->Parent();
  }
}

void Window::OnFilesDropped(std::vector<std::filesystem::path> files) {
  if (on_files_dropped) {
    on_files_dropped(files);
  }
}

void Window::OnTextInput(const TextInputEvent& event) {
  Widget* target = focused_;
  while (target != nullptr) {
    if (target->OnTextInput(event) == EventResult::kHandled) {
      break;
    }
    target = target->Parent();
  }
}

void Window::OnDpiChanged(float /*new_dpi_scale*/) {
  if (root_ != nullptr) {
    root_->InvalidateSubtreeLayout();
  }
  RequestLayout();
}

void Window::OnTimer(uint32_t timer_id) {
  auto it = timers_.find(timer_id);
  if (it == timers_.end()) {
    return;
  }
  auto cb = it->second.callback;
  const bool one_shot = it->second.one_shot;
  if (one_shot) {
    timers_.erase(it);
    if (platform_window_) {
      platform_window_->StopTimer(timer_id);
    }
  }
  if (cb) {
    cb();
  }
}

bool Window::OnCloseRequested() { return true; }

void Window::OnDestroyed() {
  if (registered_with_app_) {
    if (Application* app = Application::Current()) {
      app->UnregisterWindow();
    }
    registered_with_app_ = false;
  }
}

}  // namespace cppaint
