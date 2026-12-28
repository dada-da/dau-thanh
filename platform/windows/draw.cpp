// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "draw.h"

#include <objidl.h>

#include <algorithm>
#include <memory>

using std::max;
using std::min;
#include <gdiplus.h>

namespace vietime_win
{
  namespace
  {
    ULONG_PTR g_gdiplus = 0;

    Gdiplus::Color to_color(COLORREF color)
    {
      return Gdiplus::Color(GetRValue(color), GetGValue(color), GetBValue(color));
    }

    void add_round_box(Gdiplus::GraphicsPath &path, float x, float y, float width, float height, float radius)
    {
      const float d = radius * 2;
      path.AddArc(x, y, d, d, 180, 90);
      path.AddArc(x + width - d, y, d, d, 270, 90);
      path.AddArc(x + width - d, y + height - d, d, d, 0, 90);
      path.AddArc(x, y + height - d, d, d, 90, 90);
      path.CloseFigure();
    }
  }

  void start_drawing()
  {
    Gdiplus::GdiplusStartupInput input;
    Gdiplus::GdiplusStartup(&g_gdiplus, &input, nullptr);
  }

  void stop_drawing()
  {
    Gdiplus::GdiplusShutdown(g_gdiplus);
  }

  void fill(HDC dc, const RECT &area, COLORREF color)
  {
    SetDCBrushColor(dc, color);
    FillRect(dc, &area, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
  }

  void round_box(HDC dc, const RECT &area, int radius, COLORREF inside, COLORREF border, int border_width)
  {
    Gdiplus::Graphics graphics(dc);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);

    const auto paint = [&](int inset, COLORREF color)
    {
      Gdiplus::GraphicsPath path;
      add_round_box(path, static_cast<float>(area.left + inset), static_cast<float>(area.top + inset),
                    static_cast<float>(area.right - area.left - 2 * inset),
                    static_cast<float>(area.bottom - area.top - 2 * inset), static_cast<float>(radius - inset));
      Gdiplus::SolidBrush brush(to_color(color));
      graphics.FillPath(&brush, &path);
    };
    if (border_width > 0)
      paint(0, border);
    paint(border_width, inside);
  }

  void line(HDC dc, POINT from, POINT to, COLORREF color, int width)
  {
    Gdiplus::Graphics graphics(dc);
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::Pen pen(to_color(color), static_cast<float>(width));
    graphics.DrawLine(&pen, static_cast<INT>(from.x), static_cast<INT>(from.y), static_cast<INT>(to.x),
                      static_cast<INT>(to.y));
  }

  void text(HDC dc, const std::wstring &content, RECT area, HFONT font, COLORREF color, UINT format)
  {
    const HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, content.c_str(), static_cast<int>(content.size()), &area, format | DT_NOPREFIX);
    SelectObject(dc, old);
  }

  int text_width(HDC dc, const std::wstring &content, HFONT font)
  {
    const HGDIOBJ old = SelectObject(dc, font);
    SIZE size = {};
    GetTextExtentPoint32W(dc, content.c_str(), static_cast<int>(content.size()), &size);
    SelectObject(dc, old);
    return size.cx;
  }

  HFONT make_font(int pixels, bool bold)
  {
    return CreateFontW(-pixels, 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
  }

  HICON make_mode_icon(bool vietnamese, int size)
  {
    Gdiplus::Bitmap bitmap(size, size, PixelFormat32bppARGB);
    {
      Gdiplus::Graphics graphics(&bitmap);
      graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
      graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);

      const float s = static_cast<float>(size);
      Gdiplus::GraphicsPath box;
      add_round_box(box, 0, 0, s, s, s * 0.2f);
      Gdiplus::SolidBrush back(to_color(vietnamese ? kStrong : kEnglish));
      graphics.FillPath(&back, &box);

      Gdiplus::Pen pen(Gdiplus::Color(255, 255, 255), s * 0.14f);
      Gdiplus::GraphicsPath letter;
      if (vietnamese)
      {
        const Gdiplus::PointF points[] = {{s * 0.24f, s * 0.22f}, {s * 0.5f, s * 0.78f}, {s * 0.76f, s * 0.22f}};
        letter.AddLines(points, 3);
      }
      else
      {
        const Gdiplus::PointF points[] = {
            {s * 0.72f, s * 0.24f}, {s * 0.34f, s * 0.24f}, {s * 0.34f, s * 0.76f}, {s * 0.72f, s * 0.76f}};
        letter.AddLines(points, 4);
        letter.StartFigure();
        letter.AddLine(s * 0.34f, s * 0.5f, s * 0.66f, s * 0.5f);
      }
      graphics.DrawPath(&pen, &letter);
    }
    HICON icon = nullptr;
    bitmap.GetHICON(&icon);
    return icon;
  }
}
