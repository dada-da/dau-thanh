// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_WIN_SYSTEM_H
#define VIETIME_WIN_SYSTEM_H

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <string>
#include <string_view>
#include <vector>

#include "settings.h"

namespace vietime_win
{
  constexpr wchar_t kAppName[] = L"Dấu Thanh";
  constexpr wchar_t kReplaceArgument[] = L"--replace";

  struct RunningApp
  {
    std::string exe;
    std::string name;
  };

  std::wstring widen(std::string_view text);
  std::string narrow(std::wstring_view text);

  std::string window_exe(HWND window);
  std::string window_path(HWND window);
  std::string window_type(HWND window);
  std::string window_title(HWND window);
  bool covers_monitor(HWND window);
  bool is_shell_window(HWND window);
  bool runs_exclusive_fullscreen();

  std::vector<RunningApp> running_apps();
  std::string keyboard_conflict();

  bool load_settings(Settings &settings);
  bool save_settings(const Settings &settings);
  void load_macros(Settings &settings);
  bool save_macros(const Settings &settings);
  MacroFile read_macro_file(const std::wstring &path);
  void set_start_with_windows(bool enabled);

  bool taskbar_is_light();

  bool is_elevated();
  bool relaunch_as_admin();
}

#endif
