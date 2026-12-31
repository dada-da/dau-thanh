// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "panel.h"

#include <commctrl.h>
#include <shellapi.h>
#include <windowsx.h>

#include <algorithm>
#include <iterator>
#include <memory>

#include "draw.h"
#include "hook.h"
#include "macro_window.h"

namespace vietime_win
{
  namespace
  {
    enum Id : int
    {
      kIdVietnamese = 100,
      kIdEnglish,
      kIdMethodLabel,
      kIdMethod,
      kIdHotkeyLabel,
      kIdHotkey,
      kIdPreset0,
      kIdPreset1,
      kIdPreset2,
      kIdMessage,
      kIdRestore,
      kIdHorn,
      kIdModern,
      kIdStartup,
      kIdShow,
      kIdAdmin,
      kIdMacros,
      kIdMacroTable,
      kIdRemember,
      kIdAddLabel,
      kIdAdd,
      kIdApps,
      kIdMore,
      kIdAdvanced,
      kIdExclude,
      kIdQuit,
      kIdClose,
      kIdTrayMode = 200,
      kIdTrayTelex,
      kIdTrayVni,
      kIdTrayPanel,
      kIdTrayMacros,
      kIdTrayQuit,
      kIdRuleEnglish = 300,
      kIdRuleGame0,
    };

    enum class Section
    {
      None,
      Advanced,
      Exclude,
    };

    struct Option
    {
      int id;
      const wchar_t *label;
      const wchar_t *example;
      bool &(*field)(Settings &);
    };

    const Option kOptions[] = {
        {kIdRestore, L"Khôi phục phím với từ sai", L"data, không ra dât",
         [](Settings &s) -> bool & { return s.engine.auto_restore; }},
        {kIdHorn, L"Gõ w thành ư", L"tw thành tư", [](Settings &s) -> bool & { return s.engine.standalone_w; }},
        {kIdModern, L"Đặt dấu kiểu mới", L"hoà, không phải hòa",
         [](Settings &s) -> bool & { return s.engine.modern_tone; }},
        {kIdMacros, L"Cho phép gõ tắt", L"", [](Settings &s) -> bool & { return s.use_macros; }},
        {kIdRemember, L"Nhớ Anh/Việt theo ứng dụng", L"đổi ở đâu, nhớ ở đó",
         [](Settings &s) -> bool & { return s.remember_mode; }},
        {kIdStartup, L"Khởi động cùng Windows", L"", [](Settings &s) -> bool & { return s.start_with_windows; }},
        {kIdShow, L"Mở bảng này mỗi khi khởi động", L"", [](Settings &s) -> bool & { return s.show_panel; }},
        {kIdAdmin, L"Chạy bằng quyền quản trị", L"cho game cần quyền này",
         [](Settings &s) -> bool & { return s.run_as_admin; }},
    };

    const Hotkey kPresets[] = {{kCtrl | kShift, 0}, {kAlt, 'Z'}, {kCtrl, 0x20}};
    const unsigned kChatKeys[] = {0x0D, 'T', 'Y', 'U', 0xBF};

    constexpr int kWidth = 450;
    constexpr int kCollapsedApps = 3;
    constexpr int kExpandedApps = 8;
    constexpr int kRowHeight = 36;
    constexpr int kRemoveWidth = 40;
    constexpr int kModeWidth = 170;
    constexpr UINT_PTR kToastTimer = 1;
    constexpr UINT_PTR kTrayTimer = 2;
    constexpr wchar_t kToastClass[] = L"DauThanhToast";

    struct Panel
    {
      HWND window = nullptr;
      HWND toast = nullptr;
      HINSTANCE instance = nullptr;
      Settings settings;
      bool vietnamese = true;
      UINT dpi = 96;
      HFONT font = nullptr;
      HFONT small_font = nullptr;
      HFONT bold = nullptr;
      HFONT small_bold = nullptr;
      HFONT large = nullptr;
      Section section = Section::None;
      bool all_apps = false;
      bool capturing = false;
      unsigned capture_held = 0;
      std::string capture_error;
      std::string conflict;
      std::string failure;
      std::vector<RunningApp> running;
      int footer_top = 0;
      int section_top = 0;
      UINT taskbar_created = 0;
      bool tray_added = false;
    };
    Panel g;

    int px(int value) { return MulDiv(value, static_cast<int>(g.dpi), 96); }
    HWND item(int id) { return GetDlgItem(g.window, id); }
    std::wstring spaced(const std::string &name)
    {
      std::wstring wide;
      for (wchar_t c : widen(name))
        wide += c == L'+' ? std::wstring(L" + ") : std::wstring(1, c);
      return wide;
    }

    UINT dpi_of(HWND window)
    {
      using GetDpi = UINT(WINAPI *)(HWND);
      static const auto get_dpi = reinterpret_cast<GetDpi>(
          reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow")));
      if (get_dpi != nullptr && get_dpi(window) != 0)
        return get_dpi(window);
      HDC dc = GetDC(nullptr);
      const int dpi = GetDeviceCaps(dc, LOGPIXELSX);
      ReleaseDC(nullptr, dc);
      return static_cast<UINT>(dpi);
    }

    void refresh_message()
    {
      std::string message;
      if (g.capturing)
        message = !g.capture_error.empty() ? g.capture_error : "Giữ Ctrl, Alt hoặc Shift rồi nhấn thêm một phím.";
      else if (!g.failure.empty())
        message = g.failure;
      else if (!g.conflict.empty())
        message = g.conflict;
      else if (g.settings.hotkey == Hotkey{kAlt | kShift, 0})
        message = "Windows cũng dùng Alt+Shift để đổi ngôn ngữ bàn phím. Nên chọn tổ hợp khác.";
      SetWindowTextW(item(kIdMessage), widen(message).c_str());
    }

    int tray_icon_size()
    {
      using GetMetric = int(WINAPI *)(int, UINT);
      static const auto get_metric = reinterpret_cast<GetMetric>(
          reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetSystemMetricsForDpi")));
      HWND taskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
      const int size = get_metric != nullptr && taskbar != nullptr ? get_metric(SM_CXSMICON, dpi_of(taskbar))
                                                                  : GetSystemMetrics(SM_CXSMICON);
      return std::max(16, size);
    }

    void update_tray()
    {
      NOTIFYICONDATAW data = {};
      data.cbSize = sizeof data;
      data.hWnd = g.window;
      data.uID = 1;
      data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
      data.uCallbackMessage = kMsgTray;

      const bool light = taskbar_is_light();
      const COLORREF color = light ? (g.vietnamese ? kInk : kEnglish)
                                                : (g.vietnamese ? kWhite : kEnglishOnDark);
      HICON icon = make_letter_icon(g.vietnamese, tray_icon_size(), color, light ? kTrack : kDarkTaskbar);
      data.hIcon = icon;
      const std::wstring tip = std::wstring(kAppName) + L": " + (g.vietnamese ? L"Tiếng Việt, " : L"Tiếng Anh, ") +
                               (g.settings.engine.vni ? L"VNI" : L"Telex") + L"\nĐổi: " +
                               spaced(hotkey_name(g.settings.hotkey));
      lstrcpynW(data.szTip, tip.c_str(), static_cast<int>(std::size(data.szTip)));

      if (!g.tray_added || !Shell_NotifyIconW(NIM_MODIFY, &data))
        g.tray_added = Shell_NotifyIconW(NIM_ADD, &data) != 0;
      if (!g.tray_added)
        SetTimer(g.window, kTrayTimer, 2000, nullptr);

      DestroyIcon(icon);
    }

    void remove_tray()
    {
      NOTIFYICONDATAW data = {};
      data.cbSize = sizeof data;
      data.hWnd = g.window;
      data.uID = 1;
      Shell_NotifyIconW(NIM_DELETE, &data);
    }

    void place(int id, bool visible, int x = 0, int y = 0, int width = 0, int height = 0)
    {
      HWND control = item(id);
      if (visible)
        SetWindowPos(control, nullptr, px(x), px(y), px(width), px(height), SWP_NOZORDER | SWP_NOACTIVATE);
      ShowWindow(control, visible ? SW_SHOWNA : SW_HIDE);
    }

    int app_rows()
    {
      const int count = static_cast<int>(g.settings.apps.size());
      return std::max(1, std::min(count, g.all_apps ? kExpandedApps : kCollapsedApps));
    }

    void fill_apps()
    {
      HWND list = item(kIdApps);
      const int selected = ListBox_GetCurSel(list);
      SendMessageW(list, WM_SETREDRAW, FALSE, 0);
      ListBox_ResetContent(list);
      for (const AppRule &rule : g.settings.apps)
        ListBox_AddString(list, widen(rule.name).c_str());
      if (g.settings.apps.empty())
        ListBox_AddString(list, L"Chưa có ứng dụng nào");
      ListBox_SetCurSel(list, std::min(selected, ListBox_GetCount(list) - 1));
      SendMessageW(list, WM_SETREDRAW, TRUE, 0);

      const int hidden = static_cast<int>(g.settings.apps.size()) - kCollapsedApps;
      const std::wstring label = g.all_apps ? L"Ẩn bớt" : L"Xem thêm " + std::to_wstring(hidden) + L" ứng dụng";
      SetWindowTextW(item(kIdMore), label.c_str());
    }

    void layout()
    {
      refresh_message();
      int y = 16;
      place(kIdVietnamese, true, 24, y + 4, 199, 44);
      place(kIdEnglish, true, 227, y + 4, 199, 44);
      y += 64;
      place(kIdMethodLabel, true, 20, y + 9, 98, 22);
      place(kIdMethod, true, 120, y, 310, 200);
      y += 50;
      place(kIdHotkeyLabel, true, 20, y + 9, 98, 22);
      place(kIdHotkey, true, 120, y, 310, 40);
      y += 48;
      const int presets[] = {106, 80, 110};
      int x = 120;
      for (int i = 0; i < 3; i++)
      {
        place(kIdPreset0 + i, g.capturing, x, y, presets[i], 30);
        x += presets[i] + 7;
      }
      if (g.capturing)
        y += 38;

      const bool has_message = GetWindowTextLengthW(item(kIdMessage)) > 0;
      place(kIdMessage, has_message, 20, y, 410, 50);
      if (has_message)
        y += 58;
      y += 6;

      g.section_top = y;
      const bool advanced = g.section == Section::Advanced;
      if (advanced)
        y += 8;
      for (const Option &option : kOptions)
      {
        const bool has_button = option.id == kIdMacros;
        place(option.id, advanced, 20, y, has_button ? 280 : 410, 34);
        if (has_button)
          place(kIdMacroTable, advanced, 310, y + 2, 120, 30);
        if (advanced)
          y += 34;
      }
      if (advanced)
        y += 10;

      const bool exclude = g.section == Section::Exclude;
      const bool more = static_cast<int>(g.settings.apps.size()) > kCollapsedApps;
      const int list_height = app_rows() * kRowHeight + 2;
      place(kIdAddLabel, exclude, 20, y + 21, 188, 22);
      place(kIdAdd, exclude, 210, y + 12, 220, 300);
      place(kIdApps, exclude, 20, y + 60, 410, list_height);
      place(kIdMore, exclude && more, 20, y + 60 + list_height + 4, 410, 32);
      if (exclude)
        y += 60 + list_height + (more ? 36 : 0) + 14;

      g.footer_top = y;
      place(kIdAdvanced, true, 20, y + 12, 86, 40);
      place(kIdExclude, true, 114, y + 12, 138, 40);
      place(kIdQuit, true, 278, y + 12, 78, 40);
      place(kIdClose, true, 364, y + 12, 66, 40);
      y += 64;

      RECT frame = {0, 0, px(kWidth), px(y)};
      AdjustWindowRectEx(&frame, static_cast<DWORD>(GetWindowLongW(g.window, GWL_STYLE)), FALSE, 0);
      const int width = frame.right - frame.left;
      const int height = frame.bottom - frame.top;

      RECT now = {};
      GetWindowRect(g.window, &now);
      MONITORINFO monitor = {};
      monitor.cbSize = sizeof monitor;
      GetMonitorInfoW(MonitorFromWindow(g.window, MONITOR_DEFAULTTONEAREST), &monitor);
      const LONG top = std::max(monitor.rcWork.top, std::min(now.top, monitor.rcWork.bottom - height));
      SetWindowPos(g.window, nullptr, now.left, top, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
      RedrawWindow(g.window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }

    void refresh_controls()
    {
      ComboBox_SetCurSel(item(kIdMethod), g.settings.engine.vni ? 1 : 0);
      for (const Option &option : kOptions)
        Button_SetCheck(item(option.id), option.field(g.settings) ? BST_CHECKED : BST_UNCHECKED);
      const std::wstring hotkey = L"Phím chuyển " + spaced(hotkey_name(g.settings.hotkey)) + L", bấm để đổi";
      SetWindowTextW(item(kIdHotkey), hotkey.c_str());
      fill_apps();
      layout();
    }

    void store()
    {
      g.failure = save_settings(g.settings) ? "" : "Không lưu được cài đặt. Kiểm tra quyền ghi vào thư mục chứa bộ gõ.";
    }

    void settings_changed()
    {
      store();
      update_hook(g.settings);
      update_tray();
      refresh_controls();
    }

    void show_toast()
    {
      if (IsWindowVisible(g.window) || covers_monitor(GetForegroundWindow()))
        return;
      RECT work = {};
      SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
      const int width = px(172);
      const int height = px(52);
      SetWindowPos(g.toast, HWND_TOPMOST, work.right - width - px(16), work.bottom - height - px(16), width, height,
                   SWP_NOACTIVATE | SWP_SHOWWINDOW);
      InvalidateRect(g.toast, nullptr, TRUE);
      SetTimer(g.window, kToastTimer, 1200, nullptr);
    }

    void macros_changed(bool edited)
    {
      if (edited && !save_macros(g.settings))
        show_macro_problem("Không lưu được bảng gõ tắt. Kiểm tra quyền ghi vào thư mục chứa bộ gõ.");
      settings_changed();
    }

    void open_macros()
    {
      show_macro_window(g.instance, g.window, g.dpi, g.settings, macros_changed);
    }

    void set_mode(bool vietnamese)
    {
      if (g.vietnamese != vietnamese)
        request_mode(vietnamese);
    }

    void on_mode_event(const ModeEvent &event)
    {
      g.vietnamese = event.vietnamese;
      if (event.chosen)
      {
        choose_mode(g.settings, event.app, event.vietnamese);
        store();
      }
      update_tray();
      if (IsWindowVisible(g.window))
        refresh_controls();
      if (event.chosen)
        show_toast();
    }

    void end_capture()
    {
      if (!g.capturing)
        return;
      g.capturing = false;
      g.capture_held = 0;
      g.capture_error.clear();
      pause_hook(false);
      layout();
    }

    void accept_hotkey(const Hotkey &hotkey)
    {
      const std::string problem = hotkey_problem(hotkey);
      if (!problem.empty())
      {
        g.capture_held = 0;
        g.capture_error = problem;
        layout();
        return;
      }
      g.settings.hotkey = hotkey;
      end_capture();
      settings_changed();
    }

    unsigned modifier_of(WPARAM key)
    {
      switch (key)
      {
      case VK_CONTROL:
        return kCtrl;
      case VK_MENU:
        return kAlt;
      case VK_SHIFT:
        return kShift;
      case VK_LWIN:
      case VK_RWIN:
        return kWin;
      default:
        return 0;
      }
    }

    unsigned held_modifiers()
    {
      const auto down = [](int key) { return (GetKeyState(key) & 0x8000) != 0; };
      return (down(VK_CONTROL) ? kCtrl : 0u) | (down(VK_MENU) ? kAlt : 0u) | (down(VK_SHIFT) ? kShift : 0u) |
             (down(VK_LWIN) || down(VK_RWIN) ? kWin : 0u);
    }

    LRESULT CALLBACK on_hotkey_button(HWND window, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR, DWORD_PTR)
    {
      if (g.capturing)
      {
        switch (message)
        {
        case WM_GETDLGCODE:
          return DLGC_WANTALLKEYS;
        case WM_CHAR:
        case WM_SYSCHAR:
          return 0;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
          if (wparam == VK_ESCAPE)
          {
            end_capture();
          }
          else if (modifier_of(wparam) != 0)
          {
            g.capture_held = held_modifiers();
            g.capture_error.clear();
            layout();
          }
          else
          {
            accept_hotkey({held_modifiers(), static_cast<unsigned>(wparam)});
          }
          return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
          if (modifier_of(wparam) != 0 && g.capture_held != 0)
            accept_hotkey({g.capture_held, 0});
          return 0;
        case WM_KILLFOCUS:
        {
          const HWND next = reinterpret_cast<HWND>(wparam);
          const int id = next != nullptr ? GetDlgCtrlID(next) : 0;
          if (id < kIdPreset0 || id > kIdPreset2)
            end_capture();
          break;
        }
        default:
          break;
        }
      }
      return DefSubclassProc(window, message, wparam, lparam);
    }

    std::wstring rule_mode(const AppRule &rule)
    {
      return rule.game ? L"Game, chat: " + widen(key_name(rule.chat_key)) : L"Gõ tiếng Anh";
    }

    void remove_app(int index)
    {
      if (index < 0 || index >= static_cast<int>(g.settings.apps.size()))
        return;
      g.settings.apps.erase(g.settings.apps.begin() + index);
      if (static_cast<int>(g.settings.apps.size()) <= kCollapsedApps)
        g.all_apps = false;
      settings_changed();
    }

    void choose_rule(int index, POINT at)
    {
      if (index < 0 || index >= static_cast<int>(g.settings.apps.size()))
        return;
      const AppRule &rule = g.settings.apps[static_cast<std::size_t>(index)];
      HMENU menu = CreatePopupMenu();
      AppendMenuW(menu, MF_STRING | (rule.game ? 0u : MF_CHECKED), kIdRuleEnglish, L"Luôn gõ tiếng Anh");
      AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
      for (int i = 0; i < static_cast<int>(std::size(kChatKeys)); i++)
      {
        const std::wstring label = L"Game, mở chat bằng " + widen(key_name(kChatKeys[i]));
        const bool chosen = rule.game && rule.chat_key == kChatKeys[i];
        AppendMenuW(menu, MF_STRING | (chosen ? MF_CHECKED : 0u), static_cast<UINT_PTR>(kIdRuleGame0 + i), label.c_str());
      }
      const int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, at.x, at.y, 0, g.window, nullptr);
      DestroyMenu(menu);
      if (choice == 0)
        return;
      AppRule &changed = g.settings.apps[static_cast<std::size_t>(index)];
      changed.game = choice >= kIdRuleGame0;
      changed.chat_key = changed.game ? kChatKeys[choice - kIdRuleGame0] : 0;
      settings_changed();
    }

    LRESULT CALLBACK on_app_list(HWND window, UINT message, WPARAM wparam, LPARAM lparam, UINT_PTR, DWORD_PTR)
    {
      if (message == WM_LBUTTONUP)
      {
        const LRESULT result = DefSubclassProc(window, message, wparam, lparam);
        const auto hit = static_cast<DWORD>(SendMessageW(window, LB_ITEMFROMPOINT, 0, lparam));
        RECT area = {};
        GetClientRect(window, &area);
        const int x = GET_X_LPARAM(lparam);
        if (HIWORD(hit) == 0 && x >= area.right - px(kRemoveWidth))
        {
          remove_app(LOWORD(hit));
        }
        else if (HIWORD(hit) == 0 && x >= area.right - px(kRemoveWidth + kModeWidth))
        {
          POINT at = {};
          GetCursorPos(&at);
          choose_rule(LOWORD(hit), at);
        }
        return result;
      }
      if (message == WM_KEYDOWN && (wparam == VK_DELETE || wparam == VK_SPACE))
      {
        const int index = ListBox_GetCurSel(window);
        if (wparam == VK_DELETE)
        {
          remove_app(index);
          return 0;
        }
        RECT row = {};
        ListBox_GetItemRect(window, index, &row);
        POINT at = {row.left + px(12), row.bottom};
        ClientToScreen(window, &at);
        choose_rule(index, at);
        return 0;
      }
      return DefSubclassProc(window, message, wparam, lparam);
    }

    void fill_running()
    {
      HWND combo = item(kIdAdd);
      g.running.clear();
      ComboBox_ResetContent(combo);
      ComboBox_AddString(combo, L"Thêm ứng dụng đang mở");
      for (const RunningApp &app : running_apps())
      {
        if (find_rule(g.settings, app.exe) != nullptr)
          continue;
        g.running.push_back(app);
        ComboBox_AddString(combo, widen(app.name).c_str());
      }
      ComboBox_SetCurSel(combo, 0);
    }

    void add_running(int choice)
    {
      if (choice < 1 || choice > static_cast<int>(g.running.size()))
        return;
      const RunningApp app = g.running[static_cast<std::size_t>(choice - 1)];
      g.settings.apps.insert(g.settings.apps.begin(), {app.exe, app.name, false, 0});
      settings_changed();
      fill_running();
    }

    void toggle_section(Section section)
    {
      g.section = g.section == section ? Section::None : section;
      if (g.section == Section::Exclude)
        fill_running();
      layout();
    }

    void show_tray_menu()
    {
      const std::wstring mode = L"Tiếng Việt\t" + spaced(hotkey_name(g.settings.hotkey));
      HMENU menu = CreatePopupMenu();
      AppendMenuW(menu, MF_STRING | (g.vietnamese ? MF_CHECKED : 0u), kIdTrayMode, mode.c_str());
      AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
      AppendMenuW(menu, MF_STRING | (g.settings.engine.vni ? 0u : MF_CHECKED), kIdTrayTelex, L"Telex");
      AppendMenuW(menu, MF_STRING | (g.settings.engine.vni ? MF_CHECKED : 0u), kIdTrayVni, L"VNI");
      AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
      AppendMenuW(menu, MF_STRING, kIdTrayPanel, L"Bảng điều khiển");
      AppendMenuW(menu, MF_STRING, kIdTrayMacros, L"Bảng gõ tắt");
      AppendMenuW(menu, MF_STRING, kIdTrayQuit, L"Kết thúc");
      SetMenuDefaultItem(menu, kIdTrayMode, FALSE);

      POINT at = {};
      GetCursorPos(&at);
      SetForegroundWindow(g.window);
      TrackPopupMenu(menu, TPM_RIGHTBUTTON, at.x, at.y, 0, g.window, nullptr);
      PostMessageW(g.window, WM_NULL, 0, 0);
      DestroyMenu(menu);
    }

    void change_admin()
    {
      store();
      if (!g.settings.run_as_admin || is_elevated())
        return;
      if (relaunch_as_admin())
      {
        DestroyWindow(g.window);
        return;
      }
      g.settings.run_as_admin = false;
      settings_changed();
    }

    void on_command(int id, int event)
    {
      for (const Option &option : kOptions)
      {
        if (id != option.id)
          continue;
        option.field(g.settings) = Button_GetCheck(item(id)) == BST_CHECKED;
        if (id == kIdAdmin)
        {
          change_admin();
          return;
        }
        if (id == kIdRemember)
          g.settings.vietnamese = g.vietnamese;
        if (id == kIdStartup)
          set_start_with_windows(g.settings.start_with_windows);
        settings_changed();
        return;
      }

      switch (id)
      {
      case kIdVietnamese:
        set_mode(true);
        break;
      case kIdEnglish:
        set_mode(false);
        break;
      case kIdMethod:
        if (event == CBN_SELCHANGE)
        {
          g.settings.engine.vni = ComboBox_GetCurSel(item(kIdMethod)) == 1;
          settings_changed();
        }
        break;
      case kIdHotkey:
        if (event == BN_CLICKED && !g.capturing)
        {
          g.capturing = true;
          pause_hook(true);
          SetFocus(item(kIdHotkey));
          layout();
        }
        break;
      case kIdPreset0:
      case kIdPreset1:
      case kIdPreset2:
        accept_hotkey(kPresets[id - kIdPreset0]);
        SetFocus(item(kIdHotkey));
        break;
      case kIdAdd:
        if (event == CBN_DROPDOWN)
          fill_running();
        else if (event == CBN_SELENDOK)
          add_running(ComboBox_GetCurSel(item(kIdAdd)));
        break;
      case kIdMore:
        g.all_apps = !g.all_apps;
        refresh_controls();
        break;
      case kIdAdvanced:
        toggle_section(Section::Advanced);
        break;
      case kIdExclude:
        toggle_section(Section::Exclude);
        break;
      case kIdClose:
      case IDCANCEL:
        ShowWindow(g.window, SW_HIDE);
        break;
      case kIdTrayMode:
        set_mode(!g.vietnamese);
        break;
      case kIdTrayTelex:
      case kIdTrayVni:
        g.settings.engine.vni = id == kIdTrayVni;
        settings_changed();
        break;
      case kIdMacroTable:
      case kIdTrayMacros:
        open_macros();
        break;
      case kIdTrayPanel:
        show_panel(g.window);
        break;
      case kIdQuit:
      case kIdTrayQuit:
        DestroyWindow(g.window);
        break;
      default:
        break;
      }
    }

    void draw_hotkey(HDC dc, const RECT &area)
    {
      RECT inner = area;
      inner.left += px(10);
      inner.right -= px(12);
      if (g.capturing)
      {
        const std::wstring prompt =
            g.capture_held != 0 ? spaced(hotkey_name({g.capture_held, 0})) + L" + …" : L"Nhấn tổ hợp phím mới";
        text(dc, prompt, inner, g.bold, kStrong, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        text(dc, L"Esc để huỷ", inner, g.small_font, kQuiet, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        return;
      }

      std::string rest = hotkey_name(g.settings.hotkey);
      int x = inner.left;
      while (!rest.empty())
      {
        const std::size_t plus = rest.find('+');
        const std::wstring key = widen(rest.substr(0, plus));
        rest = plus == std::string::npos ? "" : rest.substr(plus + 1);
        const int width = text_width(dc, key, g.small_bold) + px(18);
        const RECT cap = {x, area.top + px(7), x + width, area.bottom - px(7)};
        round_box(dc, cap, px(5), RGB(0xF8, 0xF8, 0xF8), kBorder, px(1));
        text(dc, key, cap, g.small_bold, kInk, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        x += width + px(5);
      }
      text(dc, L"Đổi", inner, g.small_bold, kStrong, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    void draw_button(const DRAWITEMSTRUCT &draw)
    {
      const int id = static_cast<int>(draw.CtlID);
      const RECT area = draw.rcItem;
      HDC dc = CreateCompatibleDC(draw.hDC);
      HBITMAP bitmap = CreateCompatibleBitmap(draw.hDC, area.right, area.bottom);
      const HGDIOBJ old = SelectObject(dc, bitmap);

      wchar_t caption[160] = {};
      GetWindowTextW(draw.hwndItem, caption, static_cast<int>(std::size(caption)));
      const bool pressed = (draw.itemState & ODS_SELECTED) != 0;
      const bool mode = id == kIdVietnamese || id == kIdEnglish;
      const bool footer = id >= kIdAdvanced && id <= kIdClose;
      fill(dc, area, mode ? kTrack : footer ? kFooter : kWhite);

      COLORREF inside = pressed ? kPressed : kWhite;
      COLORREF border = kBorder;
      COLORREF ink = kInk;
      HFONT font = g.small_font;
      int radius = px(6);
      int border_width = px(1);

      if (mode)
      {
        const bool on = g.vietnamese == (id == kIdVietnamese);
        inside = !on ? (pressed ? kPressed : kTrack) : id == kIdVietnamese ? kStrong : kEnglish;
        ink = on ? kWhite : kInk;
        border_width = 0;
      }
      else if (id == kIdClose)
      {
        inside = kStrong;
        ink = kWhite;
        font = g.small_bold;
        border_width = 0;
      }
      else if (id == kIdHotkey)
      {
        border = g.capturing ? kStrong : kInputBorder;
      }
      else if (id == kIdMore)
      {
        inside = pressed ? kPressed : RGB(0xF8, 0xF8, 0xF8);
        border_width = 0;
        font = g.small_bold;
      }
      else if (id >= kIdPreset0 && id <= kIdPreset2)
      {
        radius = px(14);
        if (g.settings.hotkey == kPresets[id - kIdPreset0])
          border = kStrong;
      }
      else if ((id == kIdAdvanced && g.section == Section::Advanced) ||
               (id == kIdExclude && g.section == Section::Exclude))
      {
        inside = kPressed;
      }

      round_box(dc, area, radius, inside, border, border_width);
      if (mode)
      {
        const std::wstring letter = id == kIdVietnamese ? L"V" : L"E";
        const int letter_width = text_width(dc, letter, g.large);
        const int total = letter_width + px(10) + text_width(dc, caption, g.bold);
        RECT at = area;
        at.left += (area.right - total) / 2;
        text(dc, letter, at, g.large, ink, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        at.left += letter_width + px(10);
        text(dc, caption, at, g.bold, ink, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
      }
      else if (id == kIdHotkey)
      {
        draw_hotkey(dc, area);
      }
      else
      {
        text(dc, caption, area, font, ink, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      }

      if ((draw.itemState & ODS_FOCUS) && !(draw.itemState & ODS_NOFOCUSRECT))
      {
        RECT ring = area;
        InflateRect(&ring, -px(3), -px(3));
        FrameRect(dc, &ring, static_cast<HBRUSH>(GetStockObject(inside == kStrong || inside == kEnglish ? WHITE_BRUSH : BLACK_BRUSH)));
      }

      BitBlt(draw.hDC, 0, 0, area.right, area.bottom, dc, 0, 0, SRCCOPY);
      SelectObject(dc, old);
      DeleteObject(bitmap);
      DeleteDC(dc);
    }

    void draw_message(const DRAWITEMSTRUCT &draw)
    {
      wchar_t caption[256] = {};
      GetWindowTextW(draw.hwndItem, caption, static_cast<int>(std::size(caption)));
      fill(draw.hDC, draw.rcItem, kWhite);
      round_box(draw.hDC, draw.rcItem, px(6), RGB(0xE8, 0xE8, 0xE8), 0, 0);
      RECT inner = draw.rcItem;
      InflateRect(&inner, -px(12), -px(6));
      RECT measured = inner;
      const HGDIOBJ old = SelectObject(draw.hDC, g.small_bold);
      DrawTextW(draw.hDC, caption, -1, &measured, DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
      SelectObject(draw.hDC, old);
      inner.top += std::max(0L, (inner.bottom - inner.top - (measured.bottom - measured.top)) / 2);
      text(draw.hDC, caption, inner, g.small_bold, kInk, DT_WORDBREAK);
    }

    void draw_app(const DRAWITEMSTRUCT &draw)
    {
      const RECT row = draw.rcItem;
      const bool focused = (draw.itemState & ODS_FOCUS) != 0;
      fill(draw.hDC, row, focused ? kFooter : kWhite);
      const RECT rule_line = {row.left, row.bottom - 1, row.right, row.bottom};
      fill(draw.hDC, rule_line, RGB(0xE9, 0xE9, 0xE9));

      RECT name = row;
      name.left += px(12);
      if (draw.itemID >= g.settings.apps.size())
      {
        text(draw.hDC, L"Chưa có ứng dụng nào", name, g.small_font, kQuiet, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        return;
      }

      const AppRule &rule = g.settings.apps[draw.itemID];
      name.right -= px(kRemoveWidth + kModeWidth);
      text(draw.hDC, widen(rule.name), name, g.font, kInk, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

      RECT mode = row;
      mode.right -= px(kRemoveWidth + 16);
      mode.left = row.right - px(kRemoveWidth + kModeWidth);
      text(draw.hDC, rule_mode(rule), mode, g.small_font, kQuiet, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
      const int arrow_x = row.right - px(kRemoveWidth + 6);
      const int middle = (row.top + row.bottom) / 2;
      line(draw.hDC, {arrow_x - px(4), middle - px(2)}, {arrow_x, middle + px(2)}, kQuiet, px(1));
      line(draw.hDC, {arrow_x, middle + px(2)}, {arrow_x + px(4), middle - px(2)}, kQuiet, px(1));

      const int cross_x = row.right - px(kRemoveWidth / 2);
      const int arm = px(4);
      line(draw.hDC, {cross_x - arm, middle - arm}, {cross_x + arm, middle + arm}, kQuiet, px(1) + 1);
      line(draw.hDC, {cross_x - arm, middle + arm}, {cross_x + arm, middle - arm}, kQuiet, px(1) + 1);
    }

    LRESULT draw_option(NMCUSTOMDRAW &draw)
    {
      if (draw.dwDrawStage != CDDS_PREPAINT)
        return CDRF_DODEFAULT;
      const int id = static_cast<int>(draw.hdr.idFrom);
      const auto *option = std::find_if(std::begin(kOptions), std::end(kOptions),
                                        [id](const Option &o) { return o.id == id; });
      if (option == std::end(kOptions))
        return CDRF_DODEFAULT;

      RECT area = {};
      GetClientRect(draw.hdr.hwndFrom, &area);
      fill(draw.hdc, area, kWhite);
      const int size = px(18);
      const int top = (area.bottom - size) / 2;
      const RECT box = {px(2), top, px(2) + size, top + size};
      const bool on = option->field(g.settings);
      round_box(draw.hdc, box, px(4), on ? kStrong : kWhite, on ? kStrong : kInputBorder, px(1));
      if (on)
      {
        line(draw.hdc, {box.left + px(4), top + px(9)}, {box.left + px(8), top + px(13)}, kWhite, px(2));
        line(draw.hdc, {box.left + px(8), top + px(13)}, {box.left + px(14), top + px(5)}, kWhite, px(2));
      }

      RECT label = area;
      label.left = box.right + px(10);
      text(draw.hdc, option->label, label, g.font, kInk, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
      label.right -= px(2);
      text(draw.hdc, option->example, label, g.small_font, kQuiet, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
      const bool hide_focus = (SendMessageW(draw.hdr.hwndFrom, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) != 0;
      if (GetFocus() == draw.hdr.hwndFrom && !hide_focus)
        FrameRect(draw.hdc, &area, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
      return CDRF_SKIPDEFAULT;
    }

    void draw_background(HDC dc)
    {
      RECT area = {};
      GetClientRect(g.window, &area);
      fill(dc, area, kWhite);
      round_box(dc, {px(20), px(16), px(430), px(68)}, px(8), kTrack, 0, 0);
      const RECT footer = {0, px(g.footer_top), area.right, area.bottom};
      fill(dc, footer, kFooter);
      if (g.section != Section::None)
        fill(dc, {0, px(g.section_top), area.right, px(g.section_top) + 1}, kPressed);
    }

    BOOL CALLBACK set_child_font(HWND child, LPARAM font)
    {
      SendMessageW(child, WM_SETFONT, static_cast<WPARAM>(font), TRUE);
      return TRUE;
    }

    void replace_fonts()
    {
      const struct
      {
        HFONT *font;
        int size;
        bool bold;
      } fonts[] = {{&g.font, 15, false}, {&g.small_font, 14, false}, {&g.bold, 15, true}, {&g.small_bold, 13, true}, {&g.large, 20, true}};
      for (const auto &wanted : fonts)
      {
        if (*wanted.font != nullptr)
          DeleteObject(*wanted.font);
        *wanted.font = make_font(px(wanted.size), wanted.bold);
      }
      EnumChildWindows(g.window, set_child_font, reinterpret_cast<LPARAM>(g.font));
      for (int id : {kIdMethod, kIdAdd})
      {
        SendMessageW(item(id), CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), px(34));
        SendMessageW(item(id), CB_SETITEMHEIGHT, 0, px(28));
      }
      ListBox_SetItemHeight(item(kIdApps), 0, px(kRowHeight));
    }

    HWND add_control(int id, const wchar_t *type, const wchar_t *caption, DWORD style, bool tab_stop = true)
    {
      return CreateWindowExW(0, type, caption, WS_CHILD | style | (tab_stop ? static_cast<DWORD>(WS_TABSTOP) : 0u), 0, 0, 0, 0,
                             g.window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g.instance, nullptr);
    }

    void create_controls()
    {
      constexpr DWORD drawn = BS_OWNERDRAW;
      add_control(kIdVietnamese, L"BUTTON", L"Tiếng Việt", drawn);
      add_control(kIdEnglish, L"BUTTON", L"Tiếng Anh", drawn);
      add_control(kIdMethodLabel, L"STATIC", L"Kiểu gõ", SS_LEFTNOWORDWRAP, false);
      add_control(kIdMethod, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL);
      ComboBox_AddString(item(kIdMethod), L"Telex");
      ComboBox_AddString(item(kIdMethod), L"VNI");
      add_control(kIdHotkeyLabel, L"STATIC", L"Phím chuyển", SS_LEFTNOWORDWRAP, false);
      SetWindowSubclass(add_control(kIdHotkey, L"BUTTON", L"", drawn), on_hotkey_button, 1, 0);
      for (int i = 0; i < 3; i++)
        add_control(kIdPreset0 + i, L"BUTTON", spaced(hotkey_name(kPresets[i])).c_str(), drawn);
      add_control(kIdMessage, L"STATIC", L"", SS_OWNERDRAW, false);
      for (const Option &option : kOptions)
        add_control(option.id, L"BUTTON", option.label, BS_AUTOCHECKBOX);
      add_control(kIdMacroTable, L"BUTTON", L"Bảng gõ tắt", drawn);
      add_control(kIdAddLabel, L"STATIC", L"Cách gõ riêng", SS_LEFTNOWORDWRAP, false);
      add_control(kIdAdd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL);
      SetWindowSubclass(add_control(kIdApps, L"LISTBOX", L"", LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | LBS_NOTIFY | WS_VSCROLL | WS_BORDER),
                        on_app_list, 1, 0);
      add_control(kIdMore, L"BUTTON", L"", drawn);
      add_control(kIdAdvanced, L"BUTTON", L"Nâng cao", drawn);
      add_control(kIdExclude, L"BUTTON", L"Loại trừ ứng dụng", drawn);
      add_control(kIdQuit, L"BUTTON", L"Kết thúc", drawn);
      add_control(kIdClose, L"BUTTON", L"Đóng", drawn);
    }

    LRESULT CALLBACK on_toast(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
      if (message != WM_PAINT)
        return DefWindowProcW(window, message, wparam, lparam);

      PAINTSTRUCT paint;
      HDC dc = BeginPaint(window, &paint);
      RECT area = {};
      GetClientRect(window, &area);
      fill(dc, area, kInk);
      const int size = px(30);
      HICON icon = make_letter_icon(g.vietnamese, size, g.vietnamese ? kWhite : kEnglishOnDark, kInk);
      DrawIconEx(dc, px(11), (area.bottom - size) / 2, icon, size, size, 0, nullptr, DI_NORMAL);
      DestroyIcon(icon);
      RECT label = area;
      label.left = px(11) + size + px(12);
      text(dc, g.vietnamese ? L"Tiếng Việt" : L"Tiếng Anh", label, g.bold, kWhite,
           DT_LEFT | DT_VCENTER | DT_SINGLELINE);
      EndPaint(window, &paint);
      return 0;
    }

    LRESULT CALLBACK on_panel(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
      if (g.taskbar_created != 0 && message == g.taskbar_created)
      {
        g.tray_added = false;
        update_tray();
        return 0;
      }

      switch (message)
      {
      case WM_COMMAND:
        on_command(LOWORD(wparam), HIWORD(wparam));
        return 0;
      case WM_DRAWITEM:
      {
        const auto &draw = *reinterpret_cast<const DRAWITEMSTRUCT *>(lparam);
        if (draw.CtlID == kIdMessage)
          draw_message(draw);
        else if (draw.CtlID == kIdApps)
          draw_app(draw);
        else
          draw_button(draw);
        return TRUE;
      }
      case WM_MEASUREITEM:
        reinterpret_cast<MEASUREITEMSTRUCT *>(lparam)->itemHeight = static_cast<UINT>(px(kRowHeight));
        return TRUE;
      case WM_NOTIFY:
        if (reinterpret_cast<const NMHDR *>(lparam)->code == static_cast<UINT>(NM_CUSTOMDRAW))
          return draw_option(*reinterpret_cast<NMCUSTOMDRAW *>(lparam));
        return 0;
      case WM_CTLCOLORSTATIC:
      case WM_CTLCOLORBTN:
        SetBkMode(reinterpret_cast<HDC>(wparam), TRANSPARENT);
        SetTextColor(reinterpret_cast<HDC>(wparam), kInk);
        return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
      case WM_ERASEBKGND:
        draw_background(reinterpret_cast<HDC>(wparam));
        return 1;
      case WM_DPICHANGED:
      {
        g.dpi = HIWORD(wparam);
        const RECT &area = *reinterpret_cast<const RECT *>(lparam);
        SetWindowPos(window, nullptr, area.left, area.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        replace_fonts();
        layout();
        return 0;
      }
      case WM_DISPLAYCHANGE:
        update_tray();
        break;
      case WM_SETTINGCHANGE:
        if (lparam != 0 && lstrcmpW(reinterpret_cast<const wchar_t *>(lparam), L"ImmersiveColorSet") == 0)
          update_tray();
        break;
      case WM_ACTIVATE:
        if (LOWORD(wparam) == WA_INACTIVE)
          end_capture();
        break;
      case WM_TIMER:
        KillTimer(window, wparam);
        if (wparam == kToastTimer)
          ShowWindow(g.toast, SW_HIDE);
        else if (wparam == kTrayTimer)
          update_tray();
        return 0;
      case kMsgTray:
        if (LOWORD(lparam) == WM_LBUTTONUP)
          set_mode(!g.vietnamese);
        else if (LOWORD(lparam) == WM_LBUTTONDBLCLK)
          show_panel(window);
        else if (LOWORD(lparam) == WM_RBUTTONUP)
          show_tray_menu();
        return 0;
      case kMsgModeChanged:
        on_mode_event(*std::unique_ptr<ModeEvent>(reinterpret_cast<ModeEvent *>(lparam)));
        return 0;
      case kMsgHookFailed:
        g.failure = "Không bắt được bàn phím. Hãy tắt phần mềm đang chặn rồi mở lại bộ gõ.";
        show_panel(window);
        return 0;
      case kMsgShowPanel:
        show_panel(window);
        return 0;
      case WM_CLOSE:
        ShowWindow(window, SW_HIDE);
        return 0;
      case WM_ENDSESSION:
        if (wparam)
          store();
        return 0;
      case WM_DESTROY:
        remove_tray();
        PostQuitMessage(0);
        return 0;
      default:
        break;
      }
      return DefWindowProcW(window, message, wparam, lparam);
    }
  }

  HWND create_panel(HINSTANCE instance, const Settings &settings, bool settings_found)
  {
    INITCOMMONCONTROLSEX controls = {sizeof controls, ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);

    WNDCLASSEXW type = {};
    type.cbSize = sizeof type;
    type.lpfnWndProc = on_panel;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    type.lpszClassName = kPanelClass;
    if (RegisterClassExW(&type) == 0)
      return nullptr;
    type.lpfnWndProc = on_toast;
    type.lpszClassName = kToastClass;
    RegisterClassExW(&type);

    g.instance = instance;
    g.settings = settings;
    g.vietnamese = settings.vietnamese;
    g.taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    g.window = CreateWindowExW(0, kPanelClass, kAppName, WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, 0, 0,
                               400, 300, nullptr, nullptr, instance, nullptr);
    if (g.window == nullptr)
      return nullptr;
    ChangeWindowMessageFilterEx(g.window, g.taskbar_created, MSGFLT_ALLOW, nullptr);
    ChangeWindowMessageFilterEx(g.window, kMsgShowPanel, MSGFLT_ALLOW, nullptr);
    g.toast = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED,
                              kToastClass, L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    SetLayeredWindowAttributes(g.toast, 0, 240, LWA_ALPHA);

    g.dpi = dpi_of(g.window);
    create_controls();
    replace_fonts();
    if (!settings_found)
      store();
    refresh_controls();
    update_tray();
    return g.window;
  }

  void ask_start_with_windows()
  {
    const int answer = MessageBoxW(
        g.window, L"Tự mở Dấu Thanh mỗi khi bật máy?\n\nĐổi lại lúc nào cũng được trong \"Nâng cao\".", kAppName,
        MB_YESNO | MB_ICONQUESTION);
    g.settings.start_with_windows = answer == IDYES;
    set_start_with_windows(g.settings.start_with_windows);
    settings_changed();
  }

  void show_panel(HWND panel)
  {
    g.conflict = keyboard_conflict();
    const bool was_visible = IsWindowVisible(panel) != 0;
    refresh_controls();
    if (g.section == Section::Exclude)
      fill_running();
    if (!was_visible)
    {
      RECT area = {};
      GetWindowRect(panel, &area);
      RECT work = {};
      SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
      const int x = work.left + (work.right - work.left - (area.right - area.left)) / 2;
      const int y = work.top + (work.bottom - work.top - (area.bottom - area.top)) / 3;
      SetWindowPos(panel, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
    }
    ShowWindow(panel, SW_SHOWNORMAL);
    SetForegroundWindow(panel);
  }
}
