// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "game_chat.h"

#include <algorithm>
#include <iterator>
#include <string_view>
#include <utility>

#include "settings.h"

namespace vietime_win
{
  namespace
  {
    bool starts_with(const std::string &text, std::string_view prefix)
    {
      return same_exe(std::string_view(text).substr(0, prefix.size()), prefix);
    }

    bool contains(const std::string &text, std::string_view part)
    {
      for (std::size_t i = 0; i + part.size() <= text.size(); i++)
      {
        if (same_exe(std::string_view(text).substr(i, part.size()), part))
          return true;
      }
      return false;
    }

    template <std::size_t N>
    bool starts_with_any(const std::string &text, const char *const (&prefixes)[N])
    {
      return std::any_of(std::begin(prefixes), std::end(prefixes),
                         [&](const char *prefix) { return starts_with(text, prefix); });
    }
  }

  bool looks_like_game(const WindowTraits &window)
  {
    static constexpr const char *app_types[] = {
        "Chrome_", "Mozilla", "Qt", "SunAwt", "Notepad", "OpusApp", "XLMAIN", "PPTFrame", "PodiumParent",
        "screenClass", "CASCADIA_", "ConsoleWindow", "PseudoConsole", "mintty", "TscShell", "ApplicationFrame",
        "Windows.UI", "WinUIDesktop", "Xaml", "HwndWrapper", "WindowsForms", "Cabinet", "Progman", "WorkerW",
        "Shell_", "VMware", "VMPlayer", "gdkWindow", "Acrobat", "MediaPlayer", "PX_WINDOW", "SWT_", "wxWindow", "#32770"};
    static constexpr const char *game_types[] = {
        "UnityWndClass", "UnrealWindow", "OsWindow", "Valve001", "SDL_app", "GLFW30", "GxWindow", "RiotWindow",
        "CryENGINE", "LaunchUnrealUWindowsClient"};

    if (starts_with_any(window.type, app_types))
      return false;
    return starts_with_any(window.type, game_types) || contains(window.path, "\\steamapps\\common\\") ||
           window.fullscreen;
  }

  void GameChat::set_open_keys(std::vector<unsigned> keys)
  {
    open_keys_ = std::move(keys);
    open_ = false;
  }

  ChatAction GameChat::press(unsigned key, bool repeated, bool with_command_key)
  {
    if (!open_)
    {
      const bool opens = std::find(open_keys_.begin(), open_keys_.end(), key) != open_keys_.end();
      open_ = opens && !repeated && !with_command_key;
      return ChatAction::Play;
    }

    if (key == kKeyEscape)
    {
      open_ = false;
      return ChatAction::Cancel;
    }

    if (key == kKeyEnter)
    {
      if (repeated)
        return ChatAction::Play;
      open_ = false;
      return ChatAction::Send;
    }

    return ChatAction::Compose;
  }

  std::vector<unsigned> known_game_chat_keys(const std::string &exe, const std::string &title)
  {
    struct Game
    {
      const char *exe;
      const char *title;
      std::vector<unsigned> keys;
    };

    static const Game games[] = {
        {"League of Legends.exe", "", {kKeyEnter}},
        {"VALORANT-Win64-Shipping.exe", "", {kKeyEnter}},
        {"D2R.exe", "", {kKeyEnter}},
        {"fczf.exe", "", {kKeyEnter}},
        {"fifa4zf.exe", "", {kKeyEnter}},
        {"TslGame.exe", "", {kKeyEnter}},
        {"dota2.exe", "", {kKeyEnter}},
        {"crossfire.exe", "", {kKeyEnter}},
        {"cs2.exe", "", {'Y', 'U'}},
        {"RobloxPlayerBeta.exe", "", {kKeySlash}},
        {"Minecraft.Windows.exe", "", {'T', kKeySlash}},
        {"javaw.exe", "Minecraft", {'T', kKeySlash}},
    };

    for (const Game &game : games)
    {
      if (same_exe(exe, game.exe) && title.rfind(game.title, 0) == 0)
        return game.keys;
    }
    return {};
  }
}
