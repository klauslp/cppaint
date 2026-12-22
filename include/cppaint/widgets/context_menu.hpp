#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "cppaint/core/geometry.hpp"

namespace cppaint {

class Window;

struct MenuItem {
  std::string label;
  std::string shortcut;
  std::function<void()> on_click;
  bool separator = false;
  bool enabled = true;
  bool checkable = false;
  bool checked = false;

  static MenuItem Separator() { return MenuItem{.separator = true}; }
};

class ContextMenu {
 public:
  using Item = MenuItem;

  ContextMenu();
  ~ContextMenu();

  ContextMenu(const ContextMenu&) = delete;
  ContextMenu& operator=(const ContextMenu&) = delete;

  void AddItem(std::string label, std::function<void()> on_click);
  void AddItem(MenuItem item);
  void AddSeparator();
  void SetItems(std::vector<MenuItem> items);
  void Clear();

  void ShowAt(Window& owner, Point window_dip);
  void Close();
  bool IsOpen() const { return popup_window_ != nullptr; }

  std::function<void()> on_closed;

 private:
  class MenuListWidget;

  static constexpr float kItemHeight = 28.0f;
  static constexpr float kSeparatorHeight = 9.0f;
  static constexpr float kMenuWidth = 210.0f;

  float ComputePopupHeight() const;

  std::vector<MenuItem> items_;
  Window* owner_ = nullptr;
  std::unique_ptr<MenuListWidget> list_widget_;
  std::unique_ptr<Window> popup_window_;
};

}  // namespace cppaint
