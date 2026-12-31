// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_WIN_MACRO_WINDOW_H
#define VIETIME_WIN_MACRO_WINDOW_H

#include "system.h"

namespace vietime_win
{
  constexpr wchar_t kMacroWindowClass[] = L"DauThanhMacros";

  void show_macro_window(HINSTANCE instance, HWND owner, UINT dpi, Settings &settings, void (*changed)(bool edited));
  void show_macro_problem(const std::string &problem);
  bool is_macro_window_message(MSG &message);
}

#endif
