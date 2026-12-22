#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>

#include "cppaint/platform/platform_factory.hpp"

namespace cppaint {

class Application {
 public:
  Application();
  explicit Application(std::unique_ptr<IPlatformFactory> factory);
  ~Application();

  Application(const Application&) = delete;
  Application& operator=(const Application&) = delete;

  static Application* Current();

  // Platform-independent path helpers (encapsulates OS executable discovery).
  static std::filesystem::path ExecutableDir();
  static std::optional<std::filesystem::path> ResolveResourcePath(
      const std::filesystem::path& relative);

  int Run();
  void Quit(int exit_code = 0);

  void Post(std::function<void()> task);
  bool IsUiThread() const;

  IPlatformFactory& PlatformFactory();

  void RegisterWindow();
  void UnregisterWindow();

 private:
  std::unique_ptr<IPlatformFactory> factory_;
  int open_window_count_ = 0;
  Application* previous_instance_ = nullptr;
};

}  // namespace cppaint
