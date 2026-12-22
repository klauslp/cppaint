#pragma once

#include <memory>
#include <string>
#include <vector>

#include "cppaint/core/observable.hpp"
#include "cppaint/widgets/button.hpp"
#include "cppaint/widgets/checkbox.hpp"
#include "cppaint/widgets/label.hpp"
#include "cppaint/widgets/slider.hpp"
#include "cppaint/widgets/text_box.hpp"
#include "cppaint/widgets/widget.hpp"

namespace cppaint {

// RAII collection of data bindings stored as a plain member variable on a
// Window or composite View. All bindings are automatically disconnected on
// destruction.
class BindingScope {
 public:
  BindingScope() = default;
  ~BindingScope() = default;

  BindingScope(const BindingScope&) = delete;
  BindingScope& operator=(const BindingScope&) = delete;

  void Track(ScopedConnection connection) {
    connections_.push_back(std::move(connection));
  }

  void Clear() { connections_.clear(); }

  // One-way: Observable<std::string> -> Label text
  void BindText(Label& label, Observable<std::string>& source) {
    Track(source.SubscribeAndNotify(
        [&label](const std::string& value) { label.SetText(value); }));
  }

  // One-way: Observable<std::string> -> Button text
  void BindText(Button& button, Observable<std::string>& source) {
    Track(source.SubscribeAndNotify(
        [&button](const std::string& value) { button.SetText(value); }));
  }

  // One-way: Observable<bool> -> Widget enabled state
  void BindEnabled(Widget& widget, Observable<bool>& source) {
    Track(source.SubscribeAndNotify(
        [&widget](const bool& enabled) { widget.SetEnabled(enabled); }));
  }

  // One-way: Observable<bool> -> Widget visibility
  void BindVisible(Widget& widget, Observable<bool>& source) {
    Track(source.SubscribeAndNotify(
        [&widget](const bool& visible) { widget.SetVisible(visible); }));
  }

  // Wires Button::on_click and Button::SetEnabled to a synchronous Command.
  void BindCommand(Button& button, Command& command) {
    button.on_click = [&command]() { command.Execute(); };
    BindEnabled(button, command.can_execute);
  }

  // Wires Button::on_click and Button::SetEnabled to an AsyncCommand.
  void BindCommand(Button& button, AsyncCommand& command,
                   std::stop_token stop_token = {}) {
    button.on_click = [&command, stop_token]() { command.Execute(stop_token); };
    BindEnabled(button, command.can_execute);
  }

  // Two-way: Observable<bool> <-> Checkbox (with re-entrancy guard)
  void BindChecked(Checkbox& checkbox, Observable<bool>& source) {
    auto updating = std::make_shared<bool>(false);
    Track(source.SubscribeAndNotify([&checkbox, updating](const bool& value) {
      if (*updating) {
        return;
      }
      *updating = true;
      checkbox.SetChecked(value);
      *updating = false;
    }));
    checkbox.on_changed = [&source, updating](bool checked) {
      if (*updating) {
        return;
      }
      *updating = true;
      source.Set(checked);
      *updating = false;
    };
  }

  // Two-way: Observable<float> <-> Slider (with re-entrancy guard)
  void BindValue(Slider& slider, Observable<float>& source) {
    auto updating = std::make_shared<bool>(false);
    Track(source.SubscribeAndNotify([&slider, updating](const float& value) {
      if (*updating) {
        return;
      }
      *updating = true;
      slider.SetValue(value);
      *updating = false;
    }));
    slider.on_changed = [&source, updating](float value) {
      if (*updating) {
        return;
      }
      *updating = true;
      source.Set(value);
      *updating = false;
    };
  }

  // Two-way: Observable<std::string> <-> TextBox (with re-entrancy guard)
  void BindValue(TextBox& text_box, Observable<std::string>& source) {
    auto updating = std::make_shared<bool>(false);
    Track(source.SubscribeAndNotify(
        [&text_box, updating](const std::string& value) {
          if (*updating) {
            return;
          }
          *updating = true;
          text_box.SetText(value);
          *updating = false;
        }));
    text_box.on_text_changed = [&source, updating](std::string_view text) {
      if (*updating) {
        return;
      }
      *updating = true;
      source.Set(std::string(text));
      *updating = false;
    };
  }

 private:
  std::vector<ScopedConnection> connections_;
};

}  // namespace cppaint
