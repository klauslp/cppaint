#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cppaint/widgets/widget.hpp"

namespace cppaint {

class Window;

class ComboBox : public Widget {
 public:
  ComboBox();
  ~ComboBox() override;

  void SetItems(std::vector<std::string> items);
  const std::vector<std::string>& Items() const { return items_; }

  void SetSelectedIndex(std::optional<size_t> index);
  std::optional<size_t> SelectedIndex() const { return selected_index_; }
  std::string_view SelectedText() const;

  void SetPlaceholder(std::string placeholder);

  void OpenPopup();
  void ClosePopup();
  bool IsPopupOpen() const { return popup_window_ != nullptr; }

  EventResult OnMouseDown(const MouseEvent& event) override;
  EventResult OnKeyDown(const KeyEvent& event) override;
  void OnFocusLost() override;

  std::function<void(size_t)> on_selection_changed;

 protected:
  SizeMetrics MeasureCore(const MeasureContext& ctx, Size available) override;
  void PaintSelf(IRenderContext& ctx) override;

 private:
  class PopupListWidget;

  void SelectFromPopup(size_t index);

  static constexpr float kItemHeight = 28.0f;
  static constexpr float kMaxPopupHeight = 224.0f;

  std::vector<std::string> items_;
  std::optional<size_t> selected_index_;
  std::string placeholder_ = "Select...";

  std::shared_ptr<bool> alive_token_ = std::make_shared<bool>(true);
  bool popup_closing_ = false;

  std::unique_ptr<PopupListWidget> popup_list_;
  std::unique_ptr<Window> popup_window_;
};

}  // namespace cppaint
