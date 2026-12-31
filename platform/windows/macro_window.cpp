// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "macro_window.h"

#include <commctrl.h>
#include <commdlg.h>
#include <windowsx.h>

#include <algorithm>
#include <iterator>

#include "draw.h"

namespace vietime_win
{
  namespace
  {
    enum Id : int
    {
      kIdSave = IDOK,
      kIdDone = IDCANCEL,
      kIdKeyLabel = 100,
      kIdTextLabel,
      kIdKey,
      kIdText,
      kIdList,
      kIdNote,
      kIdEnglish,
      kIdImport,
      kIdRemove,
    };

    constexpr int kWidth = 520;
    constexpr int kKeyWidth = 120;
    constexpr int kRowHeight = 32;
    constexpr int kRows = 8;

    struct MacroWindow
    {
      HWND window = nullptr;
      HINSTANCE instance = nullptr;
      UINT dpi = 96;
      Settings *settings = nullptr;
      void (*changed)(bool edited) = nullptr;
      HFONT font = nullptr;
      HFONT small_font = nullptr;
      HFONT small_bold = nullptr;
      std::string problem;
      std::string notice;
    };
    MacroWindow g;

    int px(int value) { return MulDiv(value, static_cast<int>(g.dpi), 96); }
    HWND item(int id) { return GetDlgItem(g.window, id); }

    std::string typed(int id)
    {
      HWND edit = item(id);
      std::wstring content(static_cast<std::size_t>(GetWindowTextLengthW(edit)) + 1, L'\0');
      const int length = GetWindowTextW(edit, content.data(), static_cast<int>(content.size()));
      content.resize(static_cast<std::size_t>(length));
      const std::size_t first = content.find_first_not_of(L' ');
      if (first == std::wstring::npos)
        return "";
      return narrow(std::wstring_view(content).substr(first, content.find_last_not_of(L' ') - first + 1));
    }

    void refresh_note()
    {
      std::string note = g.problem;
      if (note.empty())
        note = g.notice;
      if (note.empty())
        note = std::to_string(g.settings->macros.size()) + " mục. Gõ chữ tắt rồi bấm dấu cách để thay.";
      SetWindowTextW(item(kIdNote), widen(note).c_str());
      InvalidateRect(item(kIdNote), nullptr, TRUE);
    }

    void refresh_list(const std::string &selected_key)
    {
      HWND list = item(kIdList);
      SendMessageW(list, WM_SETREDRAW, FALSE, 0);
      ListBox_ResetContent(list);
      int selected = -1;
      for (const Macro &macro : g.settings->macros)
      {
        const int index = ListBox_AddString(list, widen(macro.key + ", " + macro.text).c_str());
        if (macro.key == selected_key)
          selected = index;
      }
      ListBox_SetCurSel(list, selected);
      SendMessageW(list, WM_SETREDRAW, TRUE, 0);
      InvalidateRect(list, nullptr, TRUE);
      refresh_note();
    }

    void edited(const std::string &notice, const std::string &selected_key)
    {
      g.problem.clear();
      g.notice = notice;
      auto &macros = g.settings->macros;
      std::stable_sort(macros.begin(), macros.end(), [](const Macro &a, const Macro &b)
                       { return lstrcmpiW(widen(a.key).c_str(), widen(b.key).c_str()) < 0; });
      g.changed(true);
      refresh_list(selected_key);
    }

    void save()
    {
      const Macro macro = {typed(kIdKey), typed(kIdText)};
      g.problem = macro_problem(macro);
      if (!g.problem.empty())
      {
        refresh_note();
        SetFocus(item(g.problem.find("Nội dung") == 0 || (!macro.key.empty() && macro.text.empty()) ? kIdText : kIdKey));
        return;
      }
      const bool added = put_macro(g.settings->macros, macro);
      edited((added ? "Đã thêm " : "Đã sửa ") + macro.key + ".", macro.key);
      SetWindowTextW(item(kIdKey), L"");
      SetWindowTextW(item(kIdText), L"");
      SetFocus(item(kIdKey));
    }

    void remove_selected()
    {
      const int index = ListBox_GetCurSel(item(kIdList));
      auto &macros = g.settings->macros;
      if (index < 0 || index >= static_cast<int>(macros.size()))
      {
        g.problem = "Chọn một mục trong danh sách để xoá.";
        refresh_note();
        return;
      }
      const std::string key = macros[static_cast<std::size_t>(index)].key;
      macros.erase(macros.begin() + index);
      SetWindowTextW(item(kIdKey), L"");
      SetWindowTextW(item(kIdText), L"");
      const std::size_t next = std::min(static_cast<std::size_t>(index), macros.empty() ? 0 : macros.size() - 1);
      edited("Đã xoá " + key + ".", macros.empty() ? "" : macros[next].key);
    }

    void import_file()
    {
      wchar_t path[1024] = {};
      OPENFILENAMEW dialog = {};
      dialog.lStructSize = sizeof dialog;
      dialog.hwndOwner = g.window;
      dialog.lpstrFilter = L"File gõ tắt (*.txt)\0*.txt\0Tất cả\0*.*\0";
      dialog.lpstrFile = path;
      dialog.nMaxFile = static_cast<DWORD>(std::size(path));
      dialog.lpstrTitle = L"Chọn file gõ tắt của UniKey";
      dialog.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
      if (!GetOpenFileNameW(&dialog))
        return;

      const MacroFile file = read_macro_file(path);
      g.problem = file.problem;
      if (g.problem.empty() && file.macros.empty())
        g.problem = "File này không có mục gõ tắt nào.";
      if (!g.problem.empty())
      {
        refresh_note();
        return;
      }

      std::size_t added = 0;
      for (const Macro &macro : file.macros)
        added += put_macro(g.settings->macros, macro) ? 1 : 0;
      std::string notice = "Đã thêm " + std::to_string(added) + " mục";
      if (file.macros.size() > added)
        notice += ", ghi đè " + std::to_string(file.macros.size() - added) + " mục trùng";
      if (file.skipped > 0)
        notice += ", bỏ qua " + std::to_string(file.skipped) + " dòng không đọc được";
      edited(notice + ".", "");
    }

    void fill_edits()
    {
      const int index = ListBox_GetCurSel(item(kIdList));
      if (index < 0 || index >= static_cast<int>(g.settings->macros.size()))
        return;
      const Macro &macro = g.settings->macros[static_cast<std::size_t>(index)];
      SetWindowTextW(item(kIdKey), widen(macro.key).c_str());
      SetWindowTextW(item(kIdText), widen(macro.text).c_str());
    }

    void draw_row(const DRAWITEMSTRUCT &draw)
    {
      const bool selected = (draw.itemState & ODS_SELECTED) != 0;
      fill(draw.hDC, draw.rcItem, selected ? kTrack : kWhite);
      const RECT rule = {draw.rcItem.left, draw.rcItem.bottom - 1, draw.rcItem.right, draw.rcItem.bottom};
      fill(draw.hDC, rule, RGB(0xE9, 0xE9, 0xE9));
      if (draw.itemID >= g.settings->macros.size())
        return;

      const Macro &macro = g.settings->macros[draw.itemID];
      constexpr UINT format = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS;
      RECT key = draw.rcItem;
      key.left += px(10);
      key.right = key.left + px(kKeyWidth - 14);
      text(draw.hDC, widen(macro.key), key, g.small_bold, kInk, format);
      RECT content = draw.rcItem;
      content.left += px(kKeyWidth + 8);
      content.right -= px(8);
      text(draw.hDC, widen(macro.text), content, g.small_font, kInk, format);
    }

    void draw_button(const DRAWITEMSTRUCT &draw)
    {
      const bool strong = draw.CtlID == kIdSave;
      const bool pressed = (draw.itemState & ODS_SELECTED) != 0;
      fill(draw.hDC, draw.rcItem, strong ? kWhite : kFooter);
      const COLORREF inside = strong ? kStrong : pressed ? kPressed : kWhite;
      round_box(draw.hDC, draw.rcItem, px(6), inside, kBorder, strong ? 0 : px(1));
      wchar_t caption[64] = {};
      GetWindowTextW(draw.hwndItem, caption, static_cast<int>(std::size(caption)));
      text(draw.hDC, caption, draw.rcItem, strong ? g.small_bold : g.small_font, strong ? kWhite : kInk,
           DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      if ((draw.itemState & ODS_FOCUS) && !(draw.itemState & ODS_NOFOCUSRECT))
      {
        RECT ring = draw.rcItem;
        InflateRect(&ring, -px(3), -px(3));
        FrameRect(draw.hDC, &ring, static_cast<HBRUSH>(GetStockObject(strong ? WHITE_BRUSH : BLACK_BRUSH)));
      }
    }

    void draw_note(const DRAWITEMSTRUCT &draw)
    {
      wchar_t caption[256] = {};
      GetWindowTextW(draw.hwndItem, caption, static_cast<int>(std::size(caption)));
      fill(draw.hDC, draw.rcItem, kWhite);
      const bool strong = !g.problem.empty();
      RECT area = draw.rcItem;
      if (strong)
      {
        round_box(draw.hDC, area, px(6), RGB(0xE8, 0xE8, 0xE8), 0, 0);
        InflateRect(&area, -px(10), -px(3));
      }
      text(draw.hDC, caption, area, strong ? g.small_bold : g.small_font, strong ? kInk : kQuiet, DT_LEFT | DT_WORDBREAK);
    }

    HWND add_control(int id, const wchar_t *type, const wchar_t *caption, DWORD style, int x, int y, int width, int height)
    {
      HWND control = CreateWindowExW(0, type, caption, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(width), px(height),
                                     g.window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g.instance, nullptr);
      SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g.font), TRUE);
      return control;
    }

    LRESULT CALLBACK on_list(HWND window, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR, DWORD_PTR)
    {
      if (message == WM_KEYDOWN && wparam == VK_DELETE)
      {
        remove_selected();
        return 0;
      }
      return DefSubclassProc(window, message, wparam, lparam);
    }

    int create_controls()
    {
      int y = 14;
      add_control(kIdKeyLabel, L"STATIC", L"Gõ", SS_LEFTNOWORDWRAP, 20, y, kKeyWidth, 20);
      add_control(kIdTextLabel, L"STATIC", L"Thay bằng", SS_LEFTNOWORDWRAP, 20 + kKeyWidth + 8, y, 200, 20);
      y += 24;
      constexpr DWORD edit = WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL;
      add_control(kIdKey, L"EDIT", L"", edit, 20, y, kKeyWidth, 30);
      add_control(kIdText, L"EDIT", L"", edit, 20 + kKeyWidth + 8, y, 264, 30);
      SendMessageW(item(kIdKey), EM_LIMITTEXT, 32, 0);
      SendMessageW(item(kIdText), EM_LIMITTEXT, 1024, 0);
      add_control(kIdSave, L"BUTTON", L"Lưu", WS_TABSTOP | BS_OWNERDRAW, kWidth - 100, y, 80, 30);
      y += 42;
      HWND list = add_control(kIdList, L"LISTBOX", L"",
                              WS_TABSTOP | WS_BORDER | WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY,
                              20, y, kWidth - 40, kRows * kRowHeight + 2);
      ListBox_SetItemHeight(list, 0, px(kRowHeight));
      SetWindowSubclass(list, on_list, 1, 0);
      y += kRows * kRowHeight + 12;
      add_control(kIdNote, L"STATIC", L"", SS_OWNERDRAW, 20, y, kWidth - 40, 42);
      y += 48;
      add_control(kIdEnglish, L"BUTTON", L"Dùng cả khi đang gõ tiếng Anh", WS_TABSTOP | BS_AUTOCHECKBOX, 20, y, 300, 26);
      y += 38;
      add_control(kIdImport, L"BUTTON", L"Nhập từ UniKey", WS_TABSTOP | BS_OWNERDRAW, 20, y + 12, 136, 38);
      add_control(kIdRemove, L"BUTTON", L"Xoá", WS_TABSTOP | BS_OWNERDRAW, 164, y + 12, 70, 38);
      add_control(kIdDone, L"BUTTON", L"Đóng", WS_TABSTOP | BS_OWNERDRAW, kWidth - 100, y + 12, 80, 38);
      return y + 62;
    }

    LRESULT CALLBACK on_window(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
      switch (message)
      {
      case WM_COMMAND:
        switch (LOWORD(wparam))
        {
        case kIdSave:
          save();
          break;
        case kIdDone:
          DestroyWindow(window);
          break;
        case kIdImport:
          import_file();
          break;
        case kIdRemove:
          remove_selected();
          break;
        case kIdList:
          if (HIWORD(wparam) == LBN_SELCHANGE)
            fill_edits();
          break;
        case kIdEnglish:
          g.settings->macros_in_english = Button_GetCheck(item(kIdEnglish)) == BST_CHECKED;
          g.changed(false);
          break;
        default:
          break;
        }
        return 0;
      case WM_DRAWITEM:
      {
        const auto &draw = *reinterpret_cast<const DRAWITEMSTRUCT *>(lparam);
        if (draw.CtlID == kIdList)
          draw_row(draw);
        else if (draw.CtlID == kIdNote)
          draw_note(draw);
        else
          draw_button(draw);
        return TRUE;
      }
      case WM_MEASUREITEM:
        reinterpret_cast<MEASUREITEMSTRUCT *>(lparam)->itemHeight = static_cast<UINT>(px(kRowHeight));
        return TRUE;
      case WM_CTLCOLORSTATIC:
      case WM_CTLCOLORBTN:
        SetBkMode(reinterpret_cast<HDC>(wparam), TRANSPARENT);
        SetTextColor(reinterpret_cast<HDC>(wparam), kInk);
        return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
      case WM_ERASEBKGND:
      {
        RECT area = {};
        GetClientRect(window, &area);
        fill(reinterpret_cast<HDC>(wparam), area, kWhite);
        area.top = area.bottom - px(62);
        fill(reinterpret_cast<HDC>(wparam), area, kFooter);
        return 1;
      }
      case DM_GETDEFID:
        return MAKELRESULT(kIdSave, DC_HASDEFID);
      case WM_DESTROY:
        for (HFONT font : {g.font, g.small_font, g.small_bold})
          DeleteObject(font);
        g.window = nullptr;
        return 0;
      default:
        break;
      }
      return DefWindowProcW(window, message, wparam, lparam);
    }
  }

  void show_macro_window(HINSTANCE instance, HWND owner, UINT dpi, Settings &settings, void (*changed)(bool edited))
  {
    if (g.window != nullptr)
    {
      SetForegroundWindow(g.window);
      return;
    }

    static const bool registered = [instance]
    {
      WNDCLASSEXW type = {};
      type.cbSize = sizeof type;
      type.lpfnWndProc = on_window;
      type.hInstance = instance;
      type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
      type.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
      type.lpszClassName = kMacroWindowClass;
      return RegisterClassExW(&type) != 0;
    }();
    if (!registered)
      return;

    g = {};
    g.instance = instance;
    g.dpi = dpi;
    g.settings = &settings;
    g.changed = changed;
    g.font = make_font(px(15), false);
    g.small_font = make_font(px(14), false);
    g.small_bold = make_font(px(14), true);

    constexpr DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    g.window = CreateWindowExW(0, kMacroWindowClass, L"Bảng gõ tắt", style, 0, 0, 100, 100, owner, nullptr, instance, nullptr);
    if (g.window == nullptr)
      return;

    RECT frame = {0, 0, px(kWidth), px(create_controls())};
    AdjustWindowRectEx(&frame, style, FALSE, 0);
    const int width = frame.right - frame.left;
    const int height = frame.bottom - frame.top;
    RECT work = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    SetWindowPos(g.window, nullptr, work.left + (work.right - work.left - width) / 2,
                 work.top + (work.bottom - work.top - height) / 3, width, height, SWP_NOZORDER);
    Button_SetCheck(item(kIdEnglish), settings.macros_in_english ? BST_CHECKED : BST_UNCHECKED);
    refresh_list("");
    ShowWindow(g.window, SW_SHOWNORMAL);
    SetForegroundWindow(g.window);
    SetFocus(item(kIdKey));
  }

  void show_macro_problem(const std::string &problem)
  {
    g.problem = problem;
    if (g.window != nullptr)
      refresh_note();
  }

  bool is_macro_window_message(MSG &message)
  {
    return g.window != nullptr && IsDialogMessageW(g.window, &message);
  }
}
