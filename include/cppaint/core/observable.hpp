#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <stop_token>
#include <utility>
#include <vector>

namespace cppaint {

// RAII handle that automatically unsubscribes from an Observable on
// destruction. Safe regardless of whether the Observable or ScopedConnection
// is destroyed first.
class ScopedConnection {
 public:
  ScopedConnection() = default;
  explicit ScopedConnection(std::function<void()> disconnect)
      : disconnect_(std::move(disconnect)) {}

  ~ScopedConnection() { Disconnect(); }

  ScopedConnection(const ScopedConnection&) = delete;
  ScopedConnection& operator=(const ScopedConnection&) = delete;

  ScopedConnection(ScopedConnection&& other) noexcept
      : disconnect_(std::exchange(other.disconnect_, nullptr)) {}

  ScopedConnection& operator=(ScopedConnection&& other) noexcept {
    if (this != &other) {
      Disconnect();
      disconnect_ = std::exchange(other.disconnect_, nullptr);
    }
    return *this;
  }

  void Disconnect() {
    if (disconnect_) {
      auto fn = std::exchange(disconnect_, nullptr);
      fn();
    }
  }

  explicit operator bool() const { return static_cast<bool>(disconnect_); }

 private:
  std::function<void()> disconnect_;
};

// Lightweight, UI-independent reactive property for MVVM ViewModels.
template <typename T>
class Observable {
 public:
  Observable() = default;
  explicit Observable(T initial_value) : value_(std::move(initial_value)) {}

  const T& Get() const { return value_; }

  void Set(T new_value) {
    if (value_ == new_value) {
      return;
    }
    value_ = std::move(new_value);
    Notify();
  }

  Observable& operator=(T new_value) {
    Set(std::move(new_value));
    return *this;
  }

  ScopedConnection Subscribe(std::function<void(const T&)> callback) {
    const uint64_t id = ++state_->next_id;
    state_->subscribers.push_back({id, std::move(callback)});
    std::weak_ptr<SharedState> weak_state = state_;
    return ScopedConnection([weak_state, id]() {
      if (auto locked = weak_state.lock()) {
        std::erase_if(locked->subscribers,
                      [id](const Subscriber& s) { return s.id == id; });
      }
    });
  }

  ScopedConnection SubscribeAndNotify(std::function<void(const T&)> callback) {
    if (callback) {
      callback(value_);
    }
    return Subscribe(std::move(callback));
  }

 private:
  struct Subscriber {
    uint64_t id = 0;
    std::function<void(const T&)> callback;
  };

  struct SharedState {
    uint64_t next_id = 0;
    std::vector<Subscriber> subscribers;
  };

  void Notify() {
    // Snapshot subscribers so callbacks may safely subscribe/unsubscribe.
    const auto snapshot = state_->subscribers;
    for (const auto& sub : snapshot) {
      if (sub.callback) {
        sub.callback(value_);
      }
    }
  }

  T value_{};
  std::shared_ptr<SharedState> state_ = std::make_shared<SharedState>();
};

// Synchronous MVVM Command pairing an action with an observable can_execute.
class Command {
 public:
  Command() = default;
  explicit Command(std::function<void()> action) : action_(std::move(action)) {}

  void SetAction(std::function<void()> action) { action_ = std::move(action); }

  void Execute() {
    if (can_execute.Get() && action_) {
      action_();
    }
  }

  Observable<bool> can_execute{true};

 private:
  std::function<void()> action_;
};

// Asynchronous MVVM Command that automatically tracks is_busy and disables
// re-execution while an async operation is in flight.
class AsyncCommand {
 public:
  using ActionFn =
      std::function<void(std::stop_token, std::function<void()> on_done)>;

  AsyncCommand() = default;
  explicit AsyncCommand(ActionFn action) : action_(std::move(action)) {}

  void SetAction(ActionFn action) { action_ = std::move(action); }

  void Execute(std::stop_token stop_token = {}) {
    if (!can_execute.Get() || is_busy.Get() || !action_) {
      return;
    }
    is_busy.Set(true);
    can_execute.Set(false);

    std::weak_ptr<bool> weak_alive = alive_;
    action_(stop_token, [this, weak_alive]() {
      if (weak_alive.expired()) {
        return;
      }
      is_busy.Set(false);
      can_execute.Set(true);
    });
  }

  Observable<bool> is_busy{false};
  Observable<bool> can_execute{true};

 private:
  ActionFn action_;
  std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
};

}  // namespace cppaint
