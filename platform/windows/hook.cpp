// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "hook.h"

#include <atomic>
#include <memory>
#include <utility>

#include "game_chat.h"
#include "macro_window.h"
#include "typist.h"
#include "vk_to_cp.h"

namespace vietime_win
{
  namespace
  {
    constexpr ULONG_PTR kOwnInput = 0x56696574;
    constexpr wchar_t kFiller = 0x202F;
    constexpr WORD kUnassignedKey = 0xE8;
    constexpr UINT kMsgSettings = WM_APP + 10;
    constexpr UINT kMsgMode = WM_APP + 11;
    constexpr UINT kCheckInterval = 3000;
    constexpr ULONGLONG kParkedLifetime = 120000;

    HWND g_owner = nullptr;
    HANDLE g_thread = nullptr;
    DWORD g_thread_id = 0;
    std::atomic<bool> g_paused{false};

    struct State
    {
      Settings settings;
      std::unique_ptr<Typist> typist = std::make_unique<Typist>();
      std::unique_ptr<Typist> parked = std::make_unique<Typist>();
      HWND parked_window = nullptr;
      ULONGLONG parked_at = 0;
      GameChat chat;
      HHOOK keyboard = nullptr;
      HHOOK mouse = nullptr;
      HWND window = nullptr;
      std::string app;
      bool vietnamese = true;
      Field field = Field::Plain;
      bool english_app = false;
      bool own_window = false;
      bool chord_broken = false;
      bool hotkey_down = false;
    };
    State *g = nullptr;

    bool is_down(int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; }

    unsigned modifier_of(DWORD key)
    {
      switch (key)
      {
      case VK_CONTROL:
      case VK_LCONTROL:
      case VK_RCONTROL:
        return kCtrl;
      case VK_MENU:
      case VK_LMENU:
      case VK_RMENU:
        return kAlt;
      case VK_SHIFT:
      case VK_LSHIFT:
      case VK_RSHIFT:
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
      return (is_down(VK_CONTROL) ? kCtrl : 0u) | (is_down(VK_MENU) ? kAlt : 0u) |
             (is_down(VK_SHIFT) ? kShift : 0u) | (is_down(VK_LWIN) || is_down(VK_RWIN) ? kWin : 0u);
    }

    void add_event(std::vector<INPUT> &inputs, WORD key, WORD scan, DWORD flags)
    {
      INPUT input = {};
      input.type = INPUT_KEYBOARD;
      input.ki.wVk = key;
      input.ki.wScan = scan;
      input.ki.dwFlags = flags;
      input.ki.dwExtraInfo = kOwnInput;
      inputs.push_back(input);
    }

    void add_key(std::vector<INPUT> &inputs, WORD key, WORD scan, DWORD flags)
    {
      add_event(inputs, key, scan, flags);
      add_event(inputs, key, scan, flags | KEYEVENTF_KEYUP);
    }

    void add_same_key(std::vector<INPUT> &inputs, const KBDLLHOOKSTRUCT &event)
    {
      add_event(inputs, static_cast<WORD>(event.vkCode), static_cast<WORD>(event.scanCode),
                event.flags & LLKHF_EXTENDED ? KEYEVENTF_EXTENDEDKEY : 0u);
    }

    void send(const Reaction &reaction, const KBDLLHOOKSTRUCT &event)
    {
      const Edit &edit = reaction.edit;
      std::vector<INPUT> inputs;
      if (reaction.key_before_edit)
        add_same_key(inputs, event);
      std::size_t backspaces = edit.backspaces;
      if (edit.clear_suggestion)
      {
        add_key(inputs, 0, kFiller, KEYEVENTF_UNICODE);
        backspaces++;
      }
      const WORD backspace_scan = static_cast<WORD>(MapVirtualKeyW(VK_BACK, MAPVK_VK_TO_VSC));
      for (std::size_t i = 0; i < backspaces; i++)
        add_key(inputs, VK_BACK, backspace_scan, 0);
      for (wchar_t c : widen(edit.insert))
        add_key(inputs, 0, static_cast<WORD>(c), KEYEVENTF_UNICODE);
      if (reaction.key_after_edit)
        add_same_key(inputs, event);
      if (!inputs.empty())
        SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
    }

    bool suggests_while_typing(const std::string &exe)
    {
      static constexpr const char *apps[] = {
          "chrome.exe", "msedge.exe", "firefox.exe", "brave.exe", "opera.exe",
          "vivaldi.exe", "browser.exe", "msedgewebview2.exe", "excel.exe"};
      for (const char *app : apps)
      {
        if (same_exe(exe, app))
          return true;
      }
      return false;
    }

    MacroTable active_macros()
    {
      return g->settings.use_macros ? MacroTable(g->settings.macros) : MacroTable();
    }

    void configure_typists()
    {
      const MacroTable macros = active_macros();
      for (Typist *typist : {g->typist.get(), g->parked.get()})
      {
        typist->configure(g->settings.engine, macros);
        typist->set_vietnamese(g->vietnamese);
      }
    }

    void forget_all()
    {
      g->typist->forget();
      g->parked->forget();
      g->parked_window = nullptr;
    }

    void switch_word(HWND next)
    {
      const bool keep = g->typist->composing() && g->field != Field::Game;
      const bool resume = next != nullptr && next == g->parked_window && g->parked->composing();
      if (keep || resume)
      {
        std::swap(g->typist, g->parked);
        g->parked_window = keep ? g->window : nullptr;
        g->parked_at = GetTickCount64();
      }
      if (!resume)
        g->typist->forget();
      if (!keep && resume)
        g->parked->forget();
    }

    void report_mode(bool chosen)
    {
      auto event = std::make_unique<ModeEvent>(ModeEvent{g->vietnamese, chosen, g->app});
      if (PostMessageW(g_owner, kMsgModeChanged, 0, reinterpret_cast<LPARAM>(event.get())))
        (void)event.release();
    }

    void follow_app_mode()
    {
      const bool vietnamese = mode_for(g->settings, g->app);
      g->typist->set_vietnamese(vietnamese);
      if (g->vietnamese == vietnamese)
        return;
      g->vietnamese = vietnamese;
      report_mode(false);
    }

    void change_mode(bool vietnamese)
    {
      forget_all();
      choose_mode(g->settings, g->app, vietnamese);
      g->vietnamese = vietnamese;
      g->typist->set_vietnamese(vietnamese);
      report_mode(true);
    }

    void inspect_window(HWND window)
    {
      const bool changed = window != g->window;
      if (changed)
      {
        switch_word(window);
        g->chat.close();
      }
      g->window = window;
      g->field = Field::Plain;

      DWORD process_id = 0;
      GetWindowThreadProcessId(window, &process_id);
      const bool ours = process_id == GetCurrentProcessId();
      const bool in_macro_window = ours && window_type(window) == narrow(kMacroWindowClass);
      g->own_window = ours && !in_macro_window;
      g->typist->allow_macros(!in_macro_window);
      if (ours)
      {
        g->english_app = false;
        return;
      }

      const std::string exe = window_exe(window);
      g->app = exe;
      follow_app_mode();
      const AppRule *rule = find_rule(g->settings, exe);
      g->english_app = rule != nullptr && !rule->game;
      if (g->english_app)
        return;

      std::vector<unsigned> chat_keys;
      if (rule != nullptr)
        chat_keys = {rule->chat_key};
      else
        chat_keys = known_game_chat_keys(exe, window_title(window));
      if (chat_keys.empty() &&
          (runs_exclusive_fullscreen() ||
           looks_like_game({window_type(window), window_path(window), covers_monitor(window)})))
        chat_keys = {kKeyEnter};

      if (!chat_keys.empty())
      {
        g->field = Field::Game;
        g->parked->forget();
        if (!g->chat.is_open())
          g->chat.set_open_keys(chat_keys);
      }
      else if (suggests_while_typing(exe))
      {
        g->field = Field::Suggesting;
      }
    }

    bool same_process(HWND a, HWND b)
    {
      DWORD process_a = 0;
      DWORD process_b = 0;
      GetWindowThreadProcessId(a, &process_a);
      GetWindowThreadProcessId(b, &process_b);
      return process_a == process_b;
    }

    LRESULT CALLBACK on_mouse(int code, WPARAM message, LPARAM param)
    {
      if (code == HC_ACTION && message != WM_MOUSEMOVE && message != WM_MOUSEWHEEL)
      {
        const HWND clicked = WindowFromPoint(reinterpret_cast<const MSLLHOOKSTRUCT *>(param)->pt);
        if (same_process(clicked, g->window))
          g->typist->forget();
        if (same_process(clicked, g->parked_window))
          g->parked->forget();
      }
      return CallNextHookEx(nullptr, code, message, param);
    }

    void watch_mouse()
    {
      const bool wanted = (g->typist->composing() || g->parked->composing()) && g->field != Field::Game;
      if (wanted && g->mouse == nullptr)
      {
        g->mouse = SetWindowsHookExW(WH_MOUSE_LL, on_mouse, GetModuleHandleW(nullptr), 0);
      }
      else if (!wanted && g->mouse != nullptr)
      {
        UnhookWindowsHookEx(g->mouse);
        g->mouse = nullptr;
      }
    }

    bool handle_hotkey(DWORD key, bool down)
    {
      const Hotkey &hotkey = g->settings.hotkey;
      const unsigned modifier = modifier_of(key);
      const unsigned held = held_modifiers();

      if (modifier == 0)
      {
        if (down)
          g->chord_broken = true;
        if (hotkey.key == 0 || key != hotkey.key)
          return false;
        if (!down)
        {
          const bool ours = g->hotkey_down;
          g->hotkey_down = false;
          return ours;
        }
        if (g->hotkey_down)
          return true;
        if (held != hotkey.modifiers)
          return false;
        g->hotkey_down = true;
        if (held & kAlt)
        {
          std::vector<INPUT> inputs;
          add_key(inputs, kUnassignedKey, 0, 0);
          SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
        }
        change_mode(!g->vietnamese);
        return true;
      }

      if (down)
      {
        if ((held & ~modifier) == 0 && !(held & modifier))
        {
          g->chord_broken = false;
          for (int button : {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON})
            GetAsyncKeyState(button);
        }
        return false;
      }

      if (hotkey.key == 0 && !g->chord_broken && g->field != Field::Game &&
          (held | modifier) == hotkey.modifiers)
      {
        const bool clicked = (GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON) |
                              GetAsyncKeyState(VK_MBUTTON)) != 0;
        if (!clicked)
          change_mode(!g->vietnamese);
        g->chord_broken = true;
      }
      if (modifier == kAlt && !g->chord_broken)
        g->typist->forget();
      return false;
    }

    KeyPress read_key(const KBDLLHOOKSTRUCT &event)
    {
      const DWORD key = event.vkCode;
      if (modifier_of(key) != 0 || key == VK_CAPITAL || (key == VK_TAB && (held_modifiers() & (kAlt | kWin))))
        return {KeyKind::Ignored, 0};
      if ((held_modifiers() & (kCtrl | kAlt | kWin)) || key == VK_PACKET ||
          (key >= VK_NUMPAD0 && key <= VK_DIVIDE))
        return {KeyKind::Other, 0};
      if (key == VK_BACK)
        return {KeyKind::Backspace, 0};
      if (key == VK_RETURN || key == VK_TAB)
        return {KeyKind::Submit, 0};

      const HKL layout = GetKeyboardLayout(GetWindowThreadProcessId(g->window, nullptr));
      const vietime_hook::KeyDecode decoded = vietime_hook::decode_vk(
          key, event.scanCode, is_down(VK_SHIFT), (GetKeyState(VK_CAPITAL) & 1) != 0, false, layout);
      if (decoded.kind != vietime_hook::KeyKind::Printable)
        return {KeyKind::Other, 0};
      return {KeyKind::Char, decoded.codepoint};
    }

    bool handle_text(const KBDLLHOOKSTRUCT &event)
    {
      KeyPress press = read_key(event);

      if (g->field == Field::Game)
      {
        const bool command = (held_modifiers() & (kCtrl | kAlt | kWin)) != 0;
        switch (g->chat.press(event.vkCode, is_down(static_cast<int>(event.vkCode)), command))
        {
        case ChatAction::Play:
          g->typist->forget();
          return false;
        case ChatAction::Cancel:
          press.kind = KeyKind::Other;
          break;
        case ChatAction::Send:
          press.kind = KeyKind::Submit;
          break;
        case ChatAction::Compose:
          break;
        }
      }

      const Reaction reaction = g->typist->press(press, g->field);
      if (!reaction.edit.empty())
        send(reaction, event);
      return reaction.swallow;
    }

    bool handle_key(const KBDLLHOOKSTRUCT &event, bool down)
    {
      if (g_paused)
        return false;

      const HWND window = GetForegroundWindow();
      if (window != g->window && !is_shell_window(window))
        inspect_window(window);

      if (handle_hotkey(event.vkCode, down))
        return true;
      if (!down || window == nullptr || window != g->window || g->english_app || g->own_window)
        return false;
      const bool expands_in_english = g->settings.use_macros && g->settings.macros_in_english && g->field != Field::Game;
      if (!g->vietnamese && !expands_in_english)
        return false;

      return handle_text(event);
    }

    LRESULT CALLBACK on_keyboard(int code, WPARAM message, LPARAM param)
    {
      const auto &event = *reinterpret_cast<const KBDLLHOOKSTRUCT *>(param);
      if (code != HC_ACTION || event.dwExtraInfo == kOwnInput)
        return CallNextHookEx(nullptr, code, message, param);

      const bool swallow = handle_key(event, message == WM_KEYDOWN || message == WM_SYSKEYDOWN);
      watch_mouse();
      return swallow ? 1 : CallNextHookEx(nullptr, code, message, param);
    }

    void follow_foreground()
    {
      const HWND window = GetForegroundWindow();
      if (window == nullptr || window == g->window || is_shell_window(window))
        return;
      inspect_window(window);
      watch_mouse();
    }

    void CALLBACK on_foreground(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD)
    {
      follow_foreground();
    }

    bool renew_keyboard_hook()
    {
      HHOOK fresh = SetWindowsHookExW(WH_KEYBOARD_LL, on_keyboard, GetModuleHandleW(nullptr), 0);
      if (fresh == nullptr)
        return false;
      if (g->keyboard != nullptr)
        UnhookWindowsHookEx(g->keyboard);
      g->keyboard = fresh;
      return true;
    }

    DWORD WINAPI run(void *param)
    {
      std::unique_ptr<Settings> initial(static_cast<Settings *>(param));
      State state;
      g = &state;
      state.settings = *initial;
      state.vietnamese = state.settings.vietnamese;
      configure_typists();
      SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

      if (!renew_keyboard_hook())
        PostMessageW(g_owner, kMsgHookFailed, 0, 0);
      const HWINEVENTHOOK foreground = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr,
                                                       on_foreground, 0, 0, WINEVENT_OUTOFCONTEXT);
      const UINT_PTR timer = SetTimer(nullptr, 0, kCheckInterval, nullptr);

      MSG message;
      while (GetMessageW(&message, nullptr, 0, 0) > 0)
      {
        if (message.message == kMsgSettings)
        {
          std::unique_ptr<Settings> next(reinterpret_cast<Settings *>(message.lParam));
          forget_all();
          state.settings = *next;
          configure_typists();
          follow_app_mode();
          state.chat.close();
          state.window = nullptr;
          watch_mouse();
        }
        else if (message.message == kMsgMode)
        {
          change_mode(message.wParam != 0);
        }
        else if (message.message == WM_TIMER)
        {
          renew_keyboard_hook();
          follow_foreground();
          if (GetTickCount64() - state.parked_at > kParkedLifetime)
            state.parked->forget();
          watch_mouse();
          if (state.window != nullptr && state.window == GetForegroundWindow() && !state.typist->composing())
            inspect_window(state.window);
        }
      }

      KillTimer(nullptr, timer);
      if (foreground != nullptr)
        UnhookWinEvent(foreground);
      if (state.mouse != nullptr)
        UnhookWindowsHookEx(state.mouse);
      if (state.keyboard != nullptr)
        UnhookWindowsHookEx(state.keyboard);
      g = nullptr;
      return 0;
    }
  }

  bool start_hook(HWND owner, const Settings &settings)
  {
    g_owner = owner;
    auto initial = std::make_unique<Settings>(settings);
    g_thread = CreateThread(nullptr, 0, run, initial.get(), 0, &g_thread_id);
    if (g_thread == nullptr)
      return false;
    (void)initial.release();
    return true;
  }

  void update_hook(const Settings &settings)
  {
    auto next = std::make_unique<Settings>(settings);
    if (PostThreadMessageW(g_thread_id, kMsgSettings, 0, reinterpret_cast<LPARAM>(next.get())))
      (void)next.release();
  }

  void request_mode(bool vietnamese)
  {
    PostThreadMessageW(g_thread_id, kMsgMode, vietnamese ? 1 : 0, 0);
  }

  void pause_hook(bool paused)
  {
    g_paused = paused;
  }

  void stop_hook()
  {
    if (g_thread == nullptr)
      return;
    PostThreadMessageW(g_thread_id, WM_QUIT, 0, 0);
    WaitForSingleObject(g_thread, 2000);
    CloseHandle(g_thread);
    g_thread = nullptr;
  }
}
