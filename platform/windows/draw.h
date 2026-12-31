// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_WIN_DRAW_H
#define VIETIME_WIN_DRAW_H

#include "system.h"

namespace vietime_win
{
  constexpr COLORREF kWhite = RGB(0xFF, 0xFF, 0xFF);
  constexpr COLORREF kInk = RGB(0x1A, 0x1A, 0x1A);
  constexpr COLORREF kStrong = RGB(0x1F, 0x1F, 0x1F);
  constexpr COLORREF kQuiet = RGB(0x5A, 0x5A, 0x5A);
  constexpr COLORREF kEnglish = RGB(0x6B, 0x6B, 0x6B);
  constexpr COLORREF kEnglishOnDark = RGB(0xB8, 0xB8, 0xB8);
  constexpr COLORREF kDarkTaskbar = RGB(0x20, 0x20, 0x20);
  constexpr COLORREF kTrack = RGB(0xE6, 0xE6, 0xE6);
  constexpr COLORREF kFooter = RGB(0xF3, 0xF3, 0xF3);
  constexpr COLORREF kPressed = RGB(0xDE, 0xDE, 0xDE);
  constexpr COLORREF kBorder = RGB(0xB5, 0xB5, 0xB5);
  constexpr COLORREF kInputBorder = RGB(0x85, 0x85, 0x85);

  void start_drawing();
  void stop_drawing();

  void fill(HDC dc, const RECT &area, COLORREF color);
  void round_box(HDC dc, const RECT &area, int radius, COLORREF inside, COLORREF border, int border_width);
  void line(HDC dc, POINT from, POINT to, COLORREF color, int width);
  void text(HDC dc, const std::wstring &content, RECT area, HFONT font, COLORREF color, UINT format);
  int text_width(HDC dc, const std::wstring &content, HFONT font);

  HFONT make_font(int pixels, bool bold);
  HICON make_letter_icon(bool vietnamese, int size, COLORREF color, COLORREF background);
}

#endif
