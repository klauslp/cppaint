#include <d2d1.h>
#include <dwrite.h>
#include <shobjidl.h>
#include <windows.h>
#include <wrl/client.h>

#include <memory>
#include <stdexcept>
#include <vector>

#include "cppaint/platform/platform_factory.hpp"
#include "win32_dispatcher.hpp"
#include "win32_platform_window.hpp"
#include "win32_utf8.hpp"

namespace cppaint {

namespace {

class Win32PlatformFactory : public IPlatformFactory {
 public:
  Win32PlatformFactory() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                 d2d_factory_.GetAddressOf()))) {
      throw std::runtime_error("Failed to create Direct2D factory.");
    }

    if (FAILED(DWriteCreateFactory(
            DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(dwrite_factory_.GetAddressOf())))) {
      throw std::runtime_error("Failed to create DirectWrite factory.");
    }
  }

  std::unique_ptr<IPlatformWindow> CreatePlatformWindow(
      IWindowEventSink& sink, Size initial_size_dip,
      std::string_view title) override {
    return std::make_unique<win32::Win32PlatformWindow>(
        sink, d2d_factory_.Get(), dwrite_factory_.Get(), initial_size_dip,
        title);
  }

  std::unique_ptr<IPlatformWindow> CreatePopupWindow(
      IWindowEventSink& sink, IPlatformWindow* owner, Rect anchor_screen_dip,
      Size popup_size_dip) override {
    HWND owner_hwnd = nullptr;
    if (auto* win32_owner = dynamic_cast<win32::Win32PlatformWindow*>(owner)) {
      owner_hwnd = win32_owner->NativeHandle();
    }
    return std::make_unique<win32::Win32PlatformWindow>(
        sink, d2d_factory_.Get(), dwrite_factory_.Get(), owner_hwnd,
        anchor_screen_dip, popup_size_dip);
  }

  IUiDispatcher& Dispatcher() override { return dispatcher_; }

  int RunEventLoop() override {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
  }

  void RunModalLoop(const std::function<bool()>& keep_running) override {
    MSG msg{};
    while (keep_running && keep_running()) {
      const BOOL res = GetMessageW(&msg, nullptr, 0, 0);
      if (res <= 0) {
        if (res == 0) {
          PostQuitMessage(static_cast<int>(msg.wParam));
        }
        break;
      }
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }

  void QuitEventLoop(int exit_code) override { PostQuitMessage(exit_code); }

  MessageBoxResult ShowMessageBox(IPlatformWindow* owner,
                                  std::string_view title,
                                  std::string_view message,
                                  MessageBoxButtons buttons,
                                  MessageBoxIcon icon) override {
    HWND owner_hwnd = ExtractHwnd(owner);
    UINT flags = MB_APPLMODAL;
    switch (buttons) {
      case MessageBoxButtons::kOk:
        flags |= MB_OK;
        break;
      case MessageBoxButtons::kOkCancel:
        flags |= MB_OKCANCEL;
        break;
      case MessageBoxButtons::kYesNo:
        flags |= MB_YESNO;
        break;
    }
    switch (icon) {
      case MessageBoxIcon::kNone:
        break;
      case MessageBoxIcon::kInfo:
        flags |= MB_ICONINFORMATION;
        break;
      case MessageBoxIcon::kWarning:
        flags |= MB_ICONWARNING;
        break;
      case MessageBoxIcon::kError:
        flags |= MB_ICONERROR;
        break;
      case MessageBoxIcon::kQuestion:
        flags |= MB_ICONQUESTION;
        break;
    }

    const std::wstring wtitle = win32::Utf8ToWide(title);
    const std::wstring wmsg = win32::Utf8ToWide(message);
    const int res = MessageBoxW(owner_hwnd, wmsg.c_str(), wtitle.c_str(), flags);
    switch (res) {
      case IDYES:
        return MessageBoxResult::kYes;
      case IDNO:
        return MessageBoxResult::kNo;
      case IDCANCEL:
        return MessageBoxResult::kCancel;
      default:
        return MessageBoxResult::kOk;
    }
  }

  std::optional<std::filesystem::path> ShowOpenFileDialog(
      IPlatformWindow* owner, std::string_view title,
      std::span<const FileFilter> filters) override {
    return RunFileDialog(owner, title, "", filters, false, false);
  }

  std::optional<std::filesystem::path> ShowSaveFileDialog(
      IPlatformWindow* owner, std::string_view title,
      std::string_view default_name,
      std::span<const FileFilter> filters) override {
    return RunFileDialog(owner, title, default_name, filters, true, false);
  }

  std::optional<std::filesystem::path> ShowSelectFolderDialog(
      IPlatformWindow* owner, std::string_view title) override {
    return RunFileDialog(owner, title, "", {}, false, true);
  }

 private:
  static HWND ExtractHwnd(IPlatformWindow* owner) {
    if (auto* w = dynamic_cast<win32::Win32PlatformWindow*>(owner)) {
      return w->NativeHandle();
    }
    return nullptr;
  }

  struct ScopedComInit {
    bool should_uninit = false;
    ScopedComInit() {
      should_uninit = SUCCEEDED(CoInitializeEx(
          nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
    }
    ~ScopedComInit() {
      if (should_uninit) {
        CoUninitialize();
      }
    }
  };

  static void ConfigureFileDialog(IFileDialog* dialog, std::string_view title,
                                  std::string_view default_name,
                                  std::span<const FileFilter> filters,
                                  bool save_dialog, bool pick_folder) {
    if (!title.empty()) {
      const std::wstring wtitle = win32::Utf8ToWide(title);
      dialog->SetTitle(wtitle.c_str());
    }
    if (pick_folder) {
      DWORD opts = 0;
      if (SUCCEEDED(dialog->GetOptions(&opts))) {
        dialog->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
      }
      return;
    }
    if (!filters.empty()) {
      std::vector<std::wstring> names;
      std::vector<std::wstring> specs;
      std::vector<COMDLG_FILTERSPEC> com_filters;
      names.reserve(filters.size());
      specs.reserve(filters.size());
      com_filters.reserve(filters.size());
      for (const auto& f : filters) {
        names.push_back(win32::Utf8ToWide(f.name));
        specs.push_back(win32::Utf8ToWide(f.pattern));
        com_filters.push_back({names.back().c_str(), specs.back().c_str()});
      }
      dialog->SetFileTypes(static_cast<UINT>(com_filters.size()),
                           com_filters.data());
    }
    if (save_dialog && !default_name.empty()) {
      const std::wstring wname = win32::Utf8ToWide(default_name);
      dialog->SetFileName(wname.c_str());
    }
  }

  static std::optional<std::filesystem::path> ExtractDialogResultPath(
      IFileDialog* dialog) {
    Microsoft::WRL::ComPtr<IShellItem> item;
    if (FAILED(dialog->GetResult(&item)) || !item) {
      return std::nullopt;
    }
    PWSTR file_path = nullptr;
    if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &file_path)) ||
        file_path == nullptr) {
      return std::nullopt;
    }
    std::filesystem::path result(file_path);
    CoTaskMemFree(file_path);
    return result;
  }

  static std::optional<std::filesystem::path> RunFileDialog(
      IPlatformWindow* owner, std::string_view title,
      std::string_view default_name, std::span<const FileFilter> filters,
      bool save_dialog, bool pick_folder) {
    ScopedComInit com;
    Microsoft::WRL::ComPtr<IFileDialog> dialog;
    const CLSID clsid = save_dialog ? CLSID_FileSaveDialog : CLSID_FileOpenDialog;
    const IID iid = save_dialog ? IID_IFileSaveDialog : IID_IFileOpenDialog;
    const HRESULT hr = CoCreateInstance(
        clsid, nullptr, CLSCTX_ALL, iid,
        reinterpret_cast<void**>(dialog.GetAddressOf()));
    if (FAILED(hr) || !dialog) {
      return std::nullopt;
    }
    ConfigureFileDialog(dialog.Get(), title, default_name, filters, save_dialog,
                        pick_folder);
    if (FAILED(dialog->Show(ExtractHwnd(owner)))) {
      return std::nullopt;
    }
    return ExtractDialogResultPath(dialog.Get());
  }
  Microsoft::WRL::ComPtr<ID2D1Factory> d2d_factory_;
  Microsoft::WRL::ComPtr<IDWriteFactory> dwrite_factory_;
  win32::Win32UiDispatcher dispatcher_;
};

}  // namespace

std::unique_ptr<IPlatformFactory> CreateDefaultPlatformFactory() {
  return std::make_unique<Win32PlatformFactory>();
}

std::filesystem::path GetPlatformExecutableDir() {
  std::wstring buffer(MAX_PATH, L'\0');
  while (true) {
    const DWORD len =
        GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (len == 0) {
      return std::filesystem::current_path();
    }
    if (len < buffer.size()) {
      buffer.resize(len);
      return std::filesystem::path(buffer).parent_path();
    }
    buffer.resize(buffer.size() * 2);
  }
}

}  // namespace cppaint
