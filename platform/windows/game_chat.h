// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_GAME_CHAT_H
#define VIETIME_GAME_CHAT_H

#include <string>
#include <vector>

namespace vietime_win
{
  constexpr unsigned kKeyEnter = 0x0D;
  constexpr unsigned kKeyEscape = 0x1B;
  constexpr unsigned kKeySlash = 0xBF;

  enum class ChatAction
  {
    Play,
    Compose,
    Send,
    Cancel,
  };

  class GameChat
  {
  public:
    void set_open_keys(std::vector<unsigned> keys);
    ChatAction press(unsigned key, bool repeated, bool with_command_key);
    void close() { open_ = false; }
    bool is_open() const { return open_; }

  private:
    std::vector<unsigned> open_keys_{kKeyEnter};
    bool open_ = false;
  };

  struct WindowTraits
  {
    std::string type;
    std::string path;
    bool fullscreen = false;
  };

  bool looks_like_game(const WindowTraits &window);
  std::vector<unsigned> known_game_chat_keys(const std::string &exe, const std::string &title);
}

#endif
