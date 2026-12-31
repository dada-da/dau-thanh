// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_WIN_PANEL_H
#define VIETIME_WIN_PANEL_H

#include "system.h"

namespace vietime_win
{
  constexpr UINT kMsgTray = WM_APP + 3;
  constexpr UINT kMsgShowPanel = WM_APP + 4;
  constexpr wchar_t kPanelClass[] = L"DauThanhPanel";

  HWND create_panel(HINSTANCE instance, const Settings &settings, bool settings_found);
  void show_panel(HWND panel);
  void ask_start_with_windows();
}

#endif
