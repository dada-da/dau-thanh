// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "system.h"

#include <shellapi.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <uxtheme.h>

#include <algorithm>
#include <iterator>

namespace vietime_win
{
  namespace
  {
    constexpr wchar_t kSettingsName[] = L"DauThanh.ini";
    constexpr wchar_t kMacrosName[] = L"DauThanh-macro.txt";
    constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    constexpr wchar_t kRunValue[] = L"DauThanh";
    constexpr wchar_t kFolder[] = L"DauThanh";

    constexpr wchar_t kOldSettingsName[] = L"viet-ime.ini";
    constexpr wchar_t kOldMacrosName[] = L"viet-ime-macro.txt";
    constexpr wchar_t kOldName[] = L"viet-ime";

    std::wstring own_path()
    {
      std::wstring path(MAX_PATH, L'\0');
      for (;;)
      {
        const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (size < path.size())
        {
          path.resize(size);
          return path;
        }
        path.resize(path.size() * 2);
      }
    }

    std::wstring base_name(const std::wstring &path)
    {
      return path.substr(path.find_last_of(L"\\/") + 1);
    }

    std::wstring portable_path(const wchar_t *name)
    {
      const std::wstring path = own_path();
      return path.substr(0, path.find_last_of(L"\\/") + 1) + name;
    }

    std::wstring user_path(const wchar_t *name, const wchar_t *app = kFolder)
    {
      wchar_t folder[MAX_PATH] = {};
      if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, folder)))
        return L"";
      const std::wstring own = std::wstring(folder) + L"\\" + app;
      if (app == kFolder)
        CreateDirectoryW(own.c_str(), nullptr);
      return own + L"\\" + name;
    }

    bool read_file(const std::wstring &path, std::string &text)
    {
      HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
      if (file == INVALID_HANDLE_VALUE)
        return false;
      char buffer[4096];
      DWORD size = 0;
      bool ok = true;
      while ((ok = ReadFile(file, buffer, sizeof buffer, &size, nullptr) != 0) && size > 0)
        text.append(buffer, size);
      CloseHandle(file);
      return ok;
    }

    bool replace_file(const std::wstring &path, const std::string &text)
    {
      const std::wstring draft = path + L".new";
      HANDLE file = CreateFileW(draft.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
      if (file == INVALID_HANDLE_VALUE)
        return false;
      DWORD size = 0;
      const bool written = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &size, nullptr) &&
                           size == text.size() && FlushFileBuffers(file);
      CloseHandle(file);
      if (written && MoveFileExW(draft.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
      DeleteFileW(draft.c_str());
      return false;
    }

    std::wstring process_path(DWORD process_id)
    {
      HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id);
      if (process == nullptr)
        return L"";
      wchar_t path[1024];
      DWORD size = static_cast<DWORD>(std::size(path));
      const bool ok = QueryFullProcessImageNameW(process, 0, path, &size) != 0;
      CloseHandle(process);
      return ok ? std::wstring(path, size) : L"";
    }

    template <typename Visit>
    void each_process(Visit visit)
    {
      HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
      if (snapshot == INVALID_HANDLE_VALUE)
        return;
      PROCESSENTRY32W entry = {};
      entry.dwSize = sizeof entry;
      for (BOOL more = Process32FirstW(snapshot, &entry); more; more = Process32NextW(snapshot, &entry))
        visit(entry);
      CloseHandle(snapshot);
    }

    std::string process_exe(DWORD process_id)
    {
      std::wstring name = base_name(process_path(process_id));
      if (name.empty())
      {
        each_process([&](const PROCESSENTRY32W &entry)
                     { if (entry.th32ProcessID == process_id) name = entry.szExeFile; });
      }
      return narrow(name);
    }

    std::string app_name(const std::wstring &path)
    {
      const std::wstring exe = base_name(path);
      std::wstring name = exe.substr(0, exe.find_last_of(L'.'));

      DWORD unused = 0;
      const DWORD size = GetFileVersionInfoSizeW(path.c_str(), &unused);
      std::vector<BYTE> info(size);
      if (size == 0 || !GetFileVersionInfoW(path.c_str(), 0, size, info.data()))
        return narrow(name);

      WORD *language = nullptr;
      UINT length = 0;
      if (!VerQueryValueW(info.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void **>(&language), &length) ||
          length < 2 * sizeof(WORD))
        return narrow(name);

      wchar_t key[64];
      wsprintfW(key, L"\\StringFileInfo\\%04x%04x\\FileDescription", language[0], language[1]);
      wchar_t *text = nullptr;
      if (VerQueryValueW(info.data(), key, reinterpret_cast<void **>(&text), &length) && length > 1 && text[0] != 0)
        name = text;
      return narrow(name);
    }

    struct ContentSearch
    {
      DWORD host;
      HWND found;
    };

    BOOL CALLBACK find_content(HWND child, LPARAM param)
    {
      auto *search = reinterpret_cast<ContentSearch *>(param);
      DWORD process_id = 0;
      GetWindowThreadProcessId(child, &process_id);
      if (process_id == search->host)
        return TRUE;
      search->found = child;
      return FALSE;
    }

    HWND content_window(HWND window)
    {
      ContentSearch search = {0, nullptr};
      GetWindowThreadProcessId(window, &search.host);
      EnumChildWindows(window, find_content, reinterpret_cast<LPARAM>(&search));
      return search.found != nullptr ? search.found : window;
    }
  }

  std::wstring widen(std::string_view text)
  {
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), size);
    return wide;
  }

  std::string narrow(std::wstring_view text)
  {
    const int length = static_cast<int>(text.size());
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr);
    std::string bytes(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), length, bytes.data(), size, nullptr, nullptr);
    return bytes;
  }

  std::string window_exe(HWND window)
  {
    DWORD process_id = 0;
    GetWindowThreadProcessId(window, &process_id);
    const std::string exe = process_exe(process_id);
    if (!same_exe(exe, "ApplicationFrameHost.exe"))
      return exe;
    GetWindowThreadProcessId(content_window(window), &process_id);
    return process_exe(process_id);
  }

  std::string window_path(HWND window)
  {
    DWORD process_id = 0;
    GetWindowThreadProcessId(window, &process_id);
    return narrow(process_path(process_id));
  }

  std::string window_type(HWND window)
  {
    wchar_t type[256];
    const int length = GetClassNameW(window, type, static_cast<int>(std::size(type)));
    return narrow(std::wstring_view(type, static_cast<std::size_t>(std::max(length, 0))));
  }

  std::string window_title(HWND window)
  {
    wchar_t title[256];
    const int length = GetWindowTextW(window, title, static_cast<int>(std::size(title)));
    return narrow(std::wstring_view(title, static_cast<std::size_t>(std::max(length, 0))));
  }

  bool covers_monitor(HWND window)
  {
    if (window == nullptr || window == GetShellWindow() || window == GetDesktopWindow())
      return false;
    RECT area = {};
    MONITORINFO monitor = {};
    monitor.cbSize = sizeof monitor;
    if (!GetWindowRect(window, &area) ||
        !GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor))
      return false;
    const bool whole = area.left <= monitor.rcMonitor.left && area.top <= monitor.rcMonitor.top &&
                       area.right >= monitor.rcMonitor.right && area.bottom >= monitor.rcMonitor.bottom;
    return whole && (GetWindowLongW(window, GWL_STYLE) & WS_CAPTION) != WS_CAPTION;
  }

  bool is_shell_window(HWND window)
  {
    static constexpr const char *types[] = {
        "Shell_TrayWnd", "Shell_SecondaryTrayWnd", "NotifyIconOverflowWindow", "TopLevelWindowForOverflowXamlIsland",
        "MultitaskingViewFrame", "XamlExplorerHostIslandWindow", "ForegroundStaging", "TaskSwitcherWnd"};
    const std::string type = window_type(window);
    return std::any_of(std::begin(types), std::end(types), [&](const char *name) { return type == name; });
  }

  bool runs_exclusive_fullscreen()
  {
    QUERY_USER_NOTIFICATION_STATE state = QUNS_NOT_PRESENT;
    return SUCCEEDED(SHQueryUserNotificationState(&state)) && state == QUNS_RUNNING_D3D_FULL_SCREEN;
  }

  namespace
  {
    BOOL CALLBACK add_running_app(HWND window, LPARAM param)
    {
      auto &list = *reinterpret_cast<std::vector<RunningApp> *>(param);
      if (!IsWindowVisible(window) || GetWindow(window, GW_OWNER) != nullptr ||
          GetWindowTextLengthW(window) == 0 || (GetWindowLongW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW))
        return TRUE;

      DWORD process_id = 0;
      GetWindowThreadProcessId(window, &process_id);
      if (process_id == GetCurrentProcessId())
        return TRUE;
      std::wstring path = process_path(process_id);
      if (same_exe(narrow(base_name(path)), "ApplicationFrameHost.exe"))
      {
        GetWindowThreadProcessId(content_window(window), &process_id);
        path = process_path(process_id);
      }
      const std::string exe = path.empty() ? process_exe(process_id) : narrow(base_name(path));
      if (exe.empty() || same_exe(exe, "explorer.exe") || same_exe(exe, "ApplicationFrameHost.exe"))
        return TRUE;
      for (const RunningApp &app : list)
      {
        if (same_exe(app.exe, exe))
          return TRUE;
      }
      list.push_back({exe, path.empty() ? exe : app_name(path)});
      return TRUE;
    }
  }

  std::vector<RunningApp> running_apps()
  {
    std::vector<RunningApp> apps;
    EnumWindows(add_running_app, reinterpret_cast<LPARAM>(&apps));
    std::sort(apps.begin(), apps.end(), [](const RunningApp &a, const RunningApp &b)
              { return lstrcmpiW(widen(a.name).c_str(), widen(b.name).c_str()) < 0; });
    return apps;
  }

  std::string keyboard_conflict()
  {
    static constexpr const char *others[][2] = {
        {"viet-ime.exe", "Bản cũ viet-ime"}, {"UniKeyNT.exe", "UniKey"}, {"UniKey.exe", "UniKey"}, {"EVKey64.exe", "EVKey"}, {"EVKey32.exe", "EVKey"}, {"EVKey.exe", "EVKey"}, {"OpenKey64.exe", "OpenKey"}, {"OpenKey32.exe", "OpenKey"}, {"OpenKey.exe", "OpenKey"}, {"GoTiengViet.exe", "GoTiengViet"}, {"VKEY.exe", "Vietkey"}};

    std::string found;
    each_process([&](const PROCESSENTRY32W &entry)
                 {
                   for (const auto &other : others)
                   {
                     if (same_exe(narrow(entry.szExeFile), other[0]))
                       found = other[1];
                   } });
    if (!found.empty())
      return found + " cũng đang chạy. Hãy tắt bớt một bộ gõ, nếu không chữ sẽ bị lặp.";

    HKL layouts[32];
    const int count = GetKeyboardLayoutList(static_cast<int>(std::size(layouts)), layouts);
    for (int i = 0; i < count; i++)
    {
      const auto value = reinterpret_cast<ULONG_PTR>(layouts[i]);
      if (LOWORD(value) == 0x042A && HIWORD(value) != 0x0409)
        return "Windows đang có bàn phím tiếng Việt riêng. Nên chọn bàn phím English (US) khi dùng bộ gõ này.";
    }
    return "";
  }

  bool load_settings(Settings &settings)
  {
    const std::wstring old_paths[] = {portable_path(kOldSettingsName), user_path(kOldSettingsName, kOldName)};
    for (const std::wstring &path : {portable_path(kSettingsName), user_path(kSettingsName), old_paths[0], old_paths[1]})
    {
      std::string text;
      if (path.empty() || !read_file(path, text) || text.empty())
        continue;
      settings = from_text(text);
      if (path == old_paths[0] || path == old_paths[1])
        save_settings(settings);
      return true;
    }
    return false;
  }

  bool save_settings(const Settings &settings)
  {
    const std::string text = to_text(settings);
    return replace_file(portable_path(kSettingsName), text) || replace_file(user_path(kSettingsName), text);
  }

  MacroFile read_macro_file(const std::wstring &path)
  {
    MacroFile file;
    std::string text;
    if (!read_file(path, text))
    {
      file.problem = "Không đọc được file.";
      return file;
    }
    if (text.substr(0, 2) == "\xFF\xFE")
    {
      std::wstring wide((text.size() - 2) / sizeof(wchar_t), L'\0');
      CopyMemory(wide.data(), text.data() + 2, wide.size() * sizeof(wchar_t));
      text = narrow(wide);
    }
    return macros_from_text(text);
  }

  void load_macros(Settings &settings)
  {
    const std::wstring old_paths[] = {portable_path(kOldMacrosName), user_path(kOldMacrosName, kOldName)};
    for (const std::wstring &path : {portable_path(kMacrosName), user_path(kMacrosName), old_paths[0], old_paths[1]})
    {
      if (path.empty() || GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
        continue;
      const MacroFile file = read_macro_file(path);
      if (!file.problem.empty() || file.skipped > 0)
        CopyFileW(path.c_str(), (path + L".bak").c_str(), FALSE);
      settings.macros = file.macros;
      if (path == old_paths[0] || path == old_paths[1])
        save_macros(settings);
      return;
    }
  }

  bool save_macros(const Settings &settings)
  {
    const std::string text = macros_to_text(settings.macros);
    return replace_file(portable_path(kMacrosName), text) || replace_file(user_path(kMacrosName), text);
  }

  void set_start_with_windows(bool enabled)
  {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
      return;
    RegDeleteValueW(key, kOldName);
    if (enabled)
    {
      const std::wstring command = L"\"" + own_path() + L"\"";
      RegSetValueExW(key, kRunValue, 0, REG_SZ, reinterpret_cast<const BYTE *>(command.c_str()),
                     static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
    }
    else
    {
      RegDeleteValueW(key, kRunValue);
    }
    RegCloseKey(key);
  }

  bool taskbar_is_light()
  {
    DWORD light = 0;
    DWORD size = sizeof light;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size) != ERROR_SUCCESS)
      return !IsThemeActive();
    return light != 0;
  }

  bool is_elevated()
  {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
      return false;
    TOKEN_ELEVATION elevation = {};
    DWORD size = 0;
    const bool ok = GetTokenInformation(token, TokenElevation, &elevation, sizeof elevation, &size) != 0;
    CloseHandle(token);
    return ok && elevation.TokenIsElevated != 0;
  }

  bool relaunch_as_admin()
  {
    const std::wstring path = own_path();
    const auto result = reinterpret_cast<INT_PTR>(
        ShellExecuteW(nullptr, L"runas", path.c_str(), kReplaceArgument, nullptr, SW_SHOWNORMAL));
    return result > 32;
  }
}
