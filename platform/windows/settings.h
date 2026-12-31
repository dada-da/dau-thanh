// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_SETTINGS_H
#define VIETIME_SETTINGS_H

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "typist.h"

namespace vietime_win
{
  enum Modifier : unsigned
  {
    kCtrl = 1,
    kAlt = 2,
    kShift = 4,
    kWin = 8,
  };

  struct Hotkey
  {
    unsigned modifiers = kCtrl | kShift;
    unsigned key = 0;

    bool operator==(const Hotkey &other) const
    {
      return modifiers == other.modifiers && key == other.key;
    }
  };

  struct AppRule
  {
    std::string exe;
    std::string name;
    bool game = false;
    unsigned chat_key = 0;
  };

  struct AppMode
  {
    std::string exe;
    bool vietnamese = true;
  };

  struct Settings
  {
    bool vietnamese = true;
    EngineOptions engine;
    Hotkey hotkey;
    bool start_with_windows = false;
    bool show_panel = false;
    bool run_as_admin = false;
    bool use_macros = true;
    bool macros_in_english = false;
    bool remember_mode = false;
    std::vector<AppMode> modes;
    std::vector<Macro> macros;
    std::vector<AppRule> apps{{"mstsc.exe", "Remote Desktop", false, 0}};
  };

  bool same_exe(std::string_view a, std::string_view b);
  bool mode_for(const Settings &settings, std::string_view exe);
  void choose_mode(Settings &settings, const std::string &exe, bool vietnamese);
  const AppRule *find_rule(const Settings &settings, std::string_view exe);

  std::string key_name(unsigned key);
  std::optional<unsigned> key_from_name(std::string_view name);
  std::string hotkey_name(const Hotkey &hotkey);
  std::optional<Hotkey> hotkey_from_name(std::string_view name);
  std::string hotkey_problem(const Hotkey &hotkey);

  std::string to_text(const Settings &settings);
  Settings from_text(std::string_view text);
}

#endif
