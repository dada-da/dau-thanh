// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "settings.h"

#include <algorithm>
#include <cstdio>

namespace vietime_win
{
  namespace
  {
    struct NamedValue
    {
      const char *name;
      unsigned value;
    };

    constexpr NamedValue kModifiers[] = {
        {"Ctrl", kCtrl}, {"Alt", kAlt}, {"Shift", kShift}, {"Win", kWin}};

    constexpr NamedValue kKeys[] = {
        {"Space", 0x20}, {"Enter", 0x0D}, {"Tab", 0x09}, {"/", 0xBF}, {"`", 0xC0}, {";", 0xBA},
        {"[", 0xDB}, {"]", 0xDD}, {"\\", 0xDC}, {"'", 0xDE}, {",", 0xBC}, {".", 0xBE}, {"-", 0xBD}};

    constexpr unsigned kF1 = 0x70;
    constexpr unsigned kF24 = 0x87;

    struct Flag
    {
      const char *name;
      bool &(*field)(Settings &);
    };

    const Flag kFlags[] = {
        {"vietnamese", [](Settings &s) -> bool & { return s.vietnamese; }},
        {"vni", [](Settings &s) -> bool & { return s.engine.vni; }},
        {"auto_restore", [](Settings &s) -> bool & { return s.engine.auto_restore; }},
        {"standalone_w", [](Settings &s) -> bool & { return s.engine.standalone_w; }},
        {"modern_tone", [](Settings &s) -> bool & { return s.engine.modern_tone; }},
        {"start_with_windows", [](Settings &s) -> bool & { return s.start_with_windows; }},
        {"show_panel", [](Settings &s) -> bool & { return s.show_panel; }},
        {"run_as_admin", [](Settings &s) -> bool & { return s.run_as_admin; }},
        {"use_macros", [](Settings &s) -> bool & { return s.use_macros; }},
        {"macros_in_english", [](Settings &s) -> bool & { return s.macros_in_english; }},
        {"remember_mode", [](Settings &s) -> bool & { return s.remember_mode; }},
    };

    char lower(char c)
    {
      return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }

    std::string_view next_part(std::string_view &rest, char separator)
    {
      const std::size_t at = rest.find(separator);
      const std::string_view part = rest.substr(0, at);
      rest = at == std::string_view::npos ? std::string_view() : rest.substr(at + 1);
      return part;
    }

    std::string one_line(std::string text)
    {
      std::replace_if(
          text.begin(), text.end(),
          [](char c) { return c == '\n' || c == '\r' || c == '|'; }, ' ');
      return text;
    }

    std::optional<AppRule> rule_from_text(std::string_view text)
    {
      AppRule rule;
      rule.exe = next_part(text, '|');
      rule.name = next_part(text, '|');
      const std::string_view kind = next_part(text, '|');
      if (rule.exe.empty())
        return std::nullopt;
      if (rule.name.empty())
        rule.name = rule.exe;
      if (kind == "game")
      {
        rule.game = true;
        rule.chat_key = key_from_name(text).value_or(0x0D);
      }
      return rule;
    }
  }

  bool same_exe(std::string_view a, std::string_view b)
  {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return lower(x) == lower(y); });
  }

  const AppRule *find_rule(const Settings &settings, std::string_view exe)
  {
    for (const AppRule &rule : settings.apps)
    {
      if (same_exe(rule.exe, exe))
        return &rule;
    }
    return nullptr;
  }

  bool mode_for(const Settings &settings, std::string_view exe)
  {
    if (settings.remember_mode)
    {
      for (const AppMode &mode : settings.modes)
      {
        if (same_exe(mode.exe, exe))
          return mode.vietnamese;
      }
    }
    return settings.vietnamese;
  }

  void choose_mode(Settings &settings, const std::string &exe, bool vietnamese)
  {
    if (!settings.remember_mode || exe.empty())
    {
      settings.vietnamese = vietnamese;
      return;
    }
    for (AppMode &mode : settings.modes)
    {
      if (same_exe(mode.exe, exe))
      {
        mode.vietnamese = vietnamese;
        return;
      }
    }
    settings.modes.push_back({exe, vietnamese});
  }

  std::string key_name(unsigned key)
  {
    if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'))
      return std::string(1, static_cast<char>(key));
    if (key >= kF1 && key <= kF24)
      return "F" + std::to_string(key - kF1 + 1);
    for (const NamedValue &named : kKeys)
    {
      if (named.value == key)
        return named.name;
    }
    char text[8];
    std::snprintf(text, sizeof text, "#%u", key & 0xFFu);
    return text;
  }

  std::optional<unsigned> key_from_name(std::string_view name)
  {
    for (unsigned key = 1; key < 0xFF; key++)
    {
      if (key_name(key) == name)
        return key;
    }
    return std::nullopt;
  }

  std::string hotkey_name(const Hotkey &hotkey)
  {
    std::string text;
    for (const NamedValue &modifier : kModifiers)
    {
      if (hotkey.modifiers & modifier.value)
        text += (text.empty() ? "" : "+") + std::string(modifier.name);
    }
    if (hotkey.key != 0)
      text += (text.empty() ? "" : "+") + key_name(hotkey.key);
    return text;
  }

  std::optional<Hotkey> hotkey_from_name(std::string_view name)
  {
    Hotkey hotkey{0, 0};
    while (!name.empty())
    {
      const std::string_view part = next_part(name, '+');
      const auto *modifier = std::find_if(
          std::begin(kModifiers), std::end(kModifiers),
          [part](const NamedValue &named) { return part == named.name; });
      if (modifier != std::end(kModifiers))
      {
        hotkey.modifiers |= modifier->value;
        continue;
      }
      const std::optional<unsigned> key = key_from_name(part);
      if (!key || hotkey.key != 0)
        return std::nullopt;
      hotkey.key = *key;
    }
    if (!hotkey_problem(hotkey).empty())
      return std::nullopt;
    return hotkey;
  }

  std::string hotkey_problem(const Hotkey &hotkey)
  {
    struct Taken
    {
      Hotkey hotkey;
      const char *purpose;
    };
    static const Taken taken[] = {
        {{kCtrl, 'C'}, "sao chép"}, {{kCtrl, 'V'}, "dán"}, {{kCtrl, 'X'}, "cắt"},
        {{kCtrl, 'Z'}, "hoàn tác"}, {{kCtrl, 'S'}, "lưu"}, {{kCtrl, 'A'}, "chọn tất cả"},
        {{kCtrl, 'F'}, "tìm kiếm"}, {{kAlt, kF1 + 3}, "đóng cửa sổ"}, {{kAlt, 0x09}, "chuyển cửa sổ"}};

    if (hotkey.modifiers & kWin)
      return "Windows giữ riêng các tổ hợp có phím Win. Chọn tổ hợp khác.";
    if (hotkey.key == 0)
    {
      const unsigned m = hotkey.modifiers;
      if (m == 0 || (m & (m - 1)) == 0)
        return "Cần ít nhất hai phím, ví dụ Ctrl + Shift.";
      return "";
    }
    if (!(hotkey.modifiers & (kCtrl | kAlt)) && !(hotkey.key >= kF1 && hotkey.key <= kF24))
      return "Phím " + key_name(hotkey.key) + " cần đi kèm Ctrl hoặc Alt.";
    for (const Taken &item : taken)
    {
      if (item.hotkey == hotkey)
        return hotkey_name(hotkey) + " đang dùng để " + item.purpose + ". Chọn tổ hợp khác.";
    }
    return "";
  }

  std::string to_text(const Settings &settings)
  {
    Settings copy = settings;
    std::string text;
    for (const Flag &flag : kFlags)
      text += std::string(flag.name) + "=" + (flag.field(copy) ? "1" : "0") + "\n";
    text += "hotkey=" + hotkey_name(settings.hotkey) + "\n";
    text += "apps=\n";
    for (const AppRule &rule : settings.apps)
    {
      text += "app=" + one_line(rule.exe) + "|" + one_line(rule.name) + "|" +
              (rule.game ? "game|" + key_name(rule.chat_key) : "english") + "\n";
    }
    for (const AppMode &mode : settings.modes)
      text += "mode=" + one_line(mode.exe) + "|" + (mode.vietnamese ? "1" : "0") + "\n";
    return text;
  }

  Settings from_text(std::string_view text)
  {
    Settings settings;
    if (text.substr(0, 3) == "\xEF\xBB\xBF")
      text.remove_prefix(3);

    while (!text.empty())
    {
      std::string_view line = next_part(text, '\n');
      if (!line.empty() && line.back() == '\r')
        line.remove_suffix(1);
      const std::string_view name = next_part(line, '=');

      if (name == "hotkey")
        settings.hotkey = hotkey_from_name(line).value_or(Hotkey{});
      else if (name == "apps")
        settings.apps.clear();
      else if (name == "app")
      {
        std::optional<AppRule> rule = rule_from_text(line);
        if (rule && find_rule(settings, rule->exe) == nullptr)
          settings.apps.push_back(*rule);
      }
      else if (name == "mode")
      {
        AppMode mode;
        mode.exe = next_part(line, '|');
        mode.vietnamese = line != "0";
        if (!mode.exe.empty())
          settings.modes.push_back(mode);
      }
      else if (line == "0" || line == "1")
      {
        for (const Flag &flag : kFlags)
        {
          if (name == flag.name)
            flag.field(settings) = line == "1";
        }
      }
    }
    return settings;
  }
}
