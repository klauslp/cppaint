#pragma once

#include <functional>

namespace cppaint {

class IUiDispatcher {
 public:
  virtual ~IUiDispatcher() = default;

  // Enqueues a callable to execute on the UI thread (thread-safe, FIFO).
  virtual void Post(std::function<void()> task) = 0;

  // Returns true if called from the UI thread.
  virtual bool IsUiThread() const = 0;
};

}  // namespace cppaint
