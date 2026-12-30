// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_WIN_HOOK_H
#define VIETIME_WIN_HOOK_H

#include "system.h"

namespace vietime_win
{
  constexpr UINT kMsgModeChanged = WM_APP + 1;
  constexpr UINT kMsgHookFailed = WM_APP + 2;

  bool start_hook(HWND owner, const Settings &settings);
  void update_hook(const Settings &settings);
  void pause_hook(bool paused);
  void stop_hook();
}

#endif
