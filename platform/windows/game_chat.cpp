// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "game_chat.h"

#include <algorithm>
#include <utility>

#include "settings.h"

namespace vietime_win
{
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
