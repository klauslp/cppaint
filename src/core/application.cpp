#include "cppaint/core/application.hpp"

#include <utility>

namespace cppaint {

namespace {
Application* g_current_app = nullptr;
}  // namespace

Application::Application() : Application(CreateDefaultPlatformFactory()) {}

Application::Application(std::unique_ptr<IPlatformFactory> factory)
    : factory_(std::move(factory)), previous_instance_(g_current_app) {
  g_current_app = this;
}

Application::~Application() {
  if (g_current_app == this) {
    g_current_app = previous_instance_;
  }
}

Application* Application::Current() { return g_current_app; }

std::filesystem::path Application::ExecutableDir() {
  return GetPlatformExecutableDir();
}

std::optional<std::filesystem::path> Application::ResolveResourcePath(
    const std::filesystem::path& relative) {
  if (relative.empty()) {
    return std::nullopt;
  }
  std::error_code ec;
  if (relative.is_absolute()) {
    return std::filesystem::exists(relative, ec)
               ? std::optional<std::filesystem::path>(relative)
               : std::nullopt;
  }
  const auto exe_candidate = ExecutableDir() / relative;
  if (std::filesystem::exists(exe_candidate, ec)) {
    return exe_candidate;
  }
  const auto cwd_candidate = std::filesystem::current_path(ec) / relative;
  if (!ec && std::filesystem::exists(cwd_candidate, ec)) {
    return cwd_candidate;
  }
  return std::nullopt;
}

int Application::Run() { return factory_->RunEventLoop(); }

void Application::Quit(int exit_code) { factory_->QuitEventLoop(exit_code); }

void Application::Post(std::function<void()> task) {
  factory_->Dispatcher().Post(std::move(task));
}

bool Application::IsUiThread() const {
  return factory_->Dispatcher().IsUiThread();
}

IPlatformFactory& Application::PlatformFactory() { return *factory_; }

void Application::RegisterWindow() { ++open_window_count_; }

void Application::UnregisterWindow() {
  if (open_window_count_ > 0) {
    --open_window_count_;
    if (open_window_count_ == 0) {
      Quit(0);
    }
  }
}

}  // namespace cppaint
