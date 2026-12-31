// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "draw.h"
#include "hook.h"
#include "macro_window.h"
#include "panel.h"

using namespace vietime_win;

namespace
{
  constexpr wchar_t kInstanceName[] = L"Local\\DauThanh";

  bool show_existing_panel()
  {
    HWND panel = FindWindowW(kPanelClass, nullptr);
    if (panel == nullptr)
      return false;
    DWORD process_id = 0;
    GetWindowThreadProcessId(panel, &process_id);
    AllowSetForegroundWindow(process_id);
    PostMessageW(panel, kMsgShowPanel, 0, 0);
    return true;
  }

  HANDLE claim_instance(bool replace)
  {
    for (int i = 0; i < 50; i++)
    {
      HANDLE mutex = CreateMutexW(nullptr, TRUE, kInstanceName);
      if (mutex != nullptr && GetLastError() != ERROR_ALREADY_EXISTS)
        return mutex;
      if (mutex != nullptr)
        CloseHandle(mutex);
      if (!replace && show_existing_panel())
        return nullptr;
      Sleep(100);
    }
    return nullptr;
  }
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int)
{
  Settings settings;
  const bool found = load_settings(settings);
  load_macros(settings);
  if (settings.run_as_admin && !is_elevated() && FindWindowW(kPanelClass, nullptr) == nullptr && relaunch_as_admin())
    return 0;

  HANDLE mutex = claim_instance(std::wstring_view(GetCommandLineW()).find(kReplaceArgument) != std::wstring_view::npos);
  if (mutex == nullptr)
    return 0;

  start_drawing();
  HWND panel = create_panel(instance, settings, found);
  if (panel == nullptr || !start_hook(panel, settings))
  {
    MessageBoxW(nullptr, L"Không mở được bộ gõ.", kAppName, MB_ICONERROR);
    return 1;
  }
  set_start_with_windows(settings.start_with_windows);

  if (!found || settings.show_panel || !keyboard_conflict().empty())
    show_panel(panel);
  if (!found)
    ask_start_with_windows();

  MSG message;
  while (GetMessageW(&message, nullptr, 0, 0) > 0)
  {
    if (IsDialogMessageW(panel, &message) || is_macro_window_message(message))
      continue;
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }

  stop_hook();
  stop_drawing();
  CloseHandle(mutex);
  return 0;
}
