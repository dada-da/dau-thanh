// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "draw.h"

#include <objidl.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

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

  namespace
  {
    struct Point
    {
      float x;
      float y;
    };

    constexpr Point kLetterV[] = {{0.8f, 2}, {3.2f, 2}, {8, 11.6f}, {12.8f, 2}, {15.2f, 2}, {9.2f, 14}, {6.8f, 14}};
    constexpr Point kLetterE[] = {{3, 2}, {13, 2}, {13, 4}, {6, 4}, {6, 7}, {12, 7}, {12, 9}, {6, 9}, {6, 12}, {13, 12}, {13, 14}, {3, 14}};
    constexpr int kSamples = 16;

    bool inside(const std::vector<Point> &shape, float x, float y)
    {
      bool in = false;
      for (std::size_t i = 0, j = shape.size() - 1; i < shape.size(); j = i++)
      {
        const Point a = shape[i];
        const Point b = shape[j];
        if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x)
          in = !in;
      }
      return in;
    }

    float coverage(const std::vector<Point> &shape, int left, int top, float radius)
    {
      float hits = 0;
      float total = 0;
      for (int i = 0; i < kSamples * kSamples; i++)
      {
        const float dx = ((static_cast<float>(i % kSamples) + 0.5f) / kSamples * 2 - 1) * radius;
        const float dy = ((static_cast<float>(i / kSamples) + 0.5f) / kSamples * 2 - 1) * radius;
        const float weight = radius > 0.5f ? (radius - std::fabs(dx)) * (radius - std::fabs(dy)) : 1;
        total += weight;
        if (inside(shape, static_cast<float>(left) + 0.5f + dx, static_cast<float>(top) + 0.5f + dy))
          hits += weight;
      }
      return hits / total;
    }

    float to_light(BYTE level)
    {
      const float c = static_cast<float>(level) / 255;
      return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    }

    float to_level(float light)
    {
      return 255 * (light <= 0.0031308f ? light * 12.92f : 1.055f * std::pow(light, 1 / 2.4f) - 0.055f);
    }

    BYTE visible_alpha(float covered, COLORREF color, COLORREF background)
    {
      const BYTE front = GetGValue(color);
      const BYTE back = GetGValue(background);
      const float level = to_level(to_light(back) + (to_light(front) - to_light(back)) * covered);
      const float alpha = (level - static_cast<float>(back)) / (static_cast<float>(front) - static_cast<float>(back));
      return static_cast<BYTE>(std::lround(255 * std::clamp(alpha, 0.0f, 1.0f)));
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

  HICON make_letter_icon(bool vietnamese, int size, COLORREF color, COLORREF background)
  {
    std::vector<Point> letter = vietnamese ? std::vector<Point>(std::begin(kLetterV), std::end(kLetterV))
                                           : std::vector<Point>(std::begin(kLetterE), std::end(kLetterE));
    const float scale = static_cast<float>(size) / 16;
    for (Point &p : letter)
    {
      p.x = vietnamese ? p.x * scale : std::round(p.x * scale);
      p.y = std::round(p.y * scale);
    }

    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void *bits = nullptr;
    HBITMAP picture = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (picture == nullptr)
      return nullptr;

    const float radius = vietnamese ? 0.8f : 0.5f;
    auto *pixels = static_cast<DWORD *>(bits);
    const DWORD rgb = static_cast<DWORD>(GetRValue(color)) << 16 | static_cast<DWORD>(GetGValue(color)) << 8 | GetBValue(color);
    for (int y = 0; y < size; y++)
    {
      for (int x = 0; x < size; x++)
        *pixels++ = static_cast<DWORD>(visible_alpha(coverage(letter, x, y, radius), color, background)) << 24 | rgb;
    }

    const std::vector<BYTE> empty(static_cast<std::size_t>((size + 15) / 16 * 2 * size), 0);
    ICONINFO parts = {};
    parts.fIcon = TRUE;
    parts.hbmColor = picture;
    parts.hbmMask = CreateBitmap(size, size, 1, 1, empty.data());
    HICON icon = CreateIconIndirect(&parts);
    DeleteObject(parts.hbmMask);
    DeleteObject(picture);
    return icon;
  }
}
