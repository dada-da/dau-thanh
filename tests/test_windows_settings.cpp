// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "check.h"
#include "game_chat.h"
#include "settings.h"

using namespace vietime_win;

namespace
{
  void test_round_trip()
  {
    Settings s;
    s.vietnamese = false;
    s.engine = {true, false, true, true};
    s.hotkey = {kAlt, 'Z'};
    s.start_with_windows = false;
    s.show_panel = true;
    s.run_as_admin = true;
    s.apps = {{"Code.exe", "Visual Studio Code", false, 0}, {"game.exe", "Trò chơi|x\ny", true, 0xBF}};

    const Settings back = from_text(to_text(s));
    check_eq(back.vietnamese, false, "vietnamese");
    check(back.engine.vni && !back.engine.auto_restore, "kieu go, tra tu");
    check(back.engine.standalone_w && back.engine.modern_tone, "w, dau moi");
    check(back.hotkey == s.hotkey, "phim chuyen");
    check(!back.start_with_windows && back.show_panel && back.run_as_admin, "khoi dong");
    check_eq(back.apps.size(), std::size_t{2}, "so ung dung");
    check_str(back.apps[1].name, "Trò chơi x y", "ten khong pha dong");
    check(back.apps[1].game && back.apps[1].chat_key == 0xBF, "phim mo chat");

    s.apps.clear();
    check(from_text(to_text(s)).apps.empty(), "xoa het ung dung thi van trong");
  }

  void test_modes()
  {
    Settings s;
    choose_mode(s, "Code.exe", false);
    check(!s.vietnamese && s.modes.empty(), "tat nho thi doi cho moi ung dung");
    s.vietnamese = true;
    s.remember_mode = true;
    choose_mode(s, "Code.exe", false);
    choose_mode(s, "Zalo.exe", true);
    choose_mode(s, "", true);
    check(s.vietnamese && !mode_for(s, "code.EXE") && mode_for(s, "Zalo.exe"), "moi ung dung mot che do");
    check(mode_for(s, "notepad.exe"), "ung dung moi dung che do chung");
    choose_mode(s, "CODE.exe", true);
    check_eq(s.modes.size(), std::size_t{2}, "khong ghi trung ung dung");
    choose_mode(s, "Code.exe", false);
    const Settings back = from_text(to_text(s));
    check(back.remember_mode && back.modes.size() == 2 && !mode_for(back, "Code.exe"), "luu va doc lai");
    s.remember_mode = false;
    check(mode_for(s, "Code.exe"), "tat nho thi bo qua danh sach");
  }

  void test_bad_text()
  {
    const Settings s = from_text("\xEF\xBB\xBFvni=1\r\nauto_restore=co\r\nhotkey=Ctrl+C\r\nla=1\r\n=\r\napp=|x|game\r\napp");
    check(s.engine.vni, "doc dong hop le");
    check(s.engine.auto_restore, "gia tri la thi giu mac dinh");
    check(s.hotkey == Hotkey{}, "phim tat bi chiem thi ve mac dinh");
    check_eq(s.apps.size(), std::size_t{1}, "file thieu danh sach thi giu mac dinh");
  }

  void test_hotkeys()
  {
    for (const char *name : {"Ctrl+Shift", "Alt+Z", "Ctrl+Space", "Ctrl+Alt+Shift", "F12", "Ctrl+`", "Alt+#33"})
    {
      const auto hotkey = hotkey_from_name(name);
      check(hotkey.has_value(), std::string("nhan ") + name);
      if (hotkey)
        check_str(hotkey_name(*hotkey), name, std::string("ten ") + name);
    }
    for (const char *name : {"", "Ctrl", "A", "Shift+A", "Win+Space", "Ctrl+V", "Alt+Tab", "Alt+F4", "Ctrl+A+B", "Ctrl+??"})
      check(!hotkey_from_name(name).has_value(), std::string("tu choi ") + name);
  }

  void test_chat()
  {
    GameChat chat;
    chat.set_open_keys({kKeyEnter});
    check(chat.press('W', false, false) == ChatAction::Play, "choi");
    check(chat.press(kKeyEnter, true, false) == ChatAction::Play && !chat.is_open(), "giu Enter khong mo chat");
    check(chat.press(kKeyEnter, false, true) == ChatAction::Play && !chat.is_open(), "Alt+Enter khong mo chat");
    chat.press(kKeyEnter, false, false);
    check(chat.is_open(), "Enter mo chat");
    check(chat.press('W', false, false) == ChatAction::Compose, "go trong chat");
    check(chat.press(kKeyEnter, false, false) == ChatAction::Send && !chat.is_open(), "Enter gui");
    chat.press(kKeyEnter, false, false);
    check(chat.press(kKeyEscape, false, false) == ChatAction::Cancel && !chat.is_open(), "Esc dong");

    chat.set_open_keys({'T', kKeySlash});
    chat.press(kKeyEnter, false, false);
    check(!chat.is_open(), "Enter khong mo neu game dung T");
    chat.press('T', false, false);
    check(chat.press('T', false, false) == ChatAction::Compose, "chu t trong chat");
  }

  void test_games()
  {
    check(!known_game_chat_keys("league of legends.EXE", "").empty(), "ten game khong phan biet hoa thuong");
    check(!known_game_chat_keys("javaw.exe", "Minecraft 1.21").empty(), "Minecraft Java");
    check(known_game_chat_keys("javaw.exe", "IntelliJ").empty(), "ung dung Java khac khong phai game");
    check(!known_game_chat_keys("D2R.exe", "").empty(), "Diablo II Resurrected");
    check(looks_like_game({"OsWindow", "", false}), "game chay cua so");
    check(looks_like_game({"UnityWndClass", "", false}), "game Unity");
    check(looks_like_game({"La", "D:\\SteamLibrary\\SteamApps\\common\\x\\x.exe", false}), "game Steam");
    check(looks_like_game({"La", "", true}), "game la chay toan man hinh");
    check(!looks_like_game({"La", "", false}), "ung dung la");
    for (const char *type : {"Chrome_WidgetWin_1", "MozillaWindowClass", "PPTFrameClass", "SunAwtFrame", "CASCADIA_HOSTING_WINDOW_CLASS"})
      check(!looks_like_game({type, "", true}), std::string("toan man hinh khong phai game: ") + type);
    check(known_game_chat_keys("notepad.exe", "").empty(), "Notepad khong phai game");
  }
}

void test_windows_settings()
{
  test_round_trip();
  test_modes();
  test_bad_text();
  test_hotkeys();
  test_chat();
  test_games();
}
