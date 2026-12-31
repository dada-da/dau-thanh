// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_MACROS_H
#define VIETIME_MACROS_H

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vietime_win
{
  struct Macro
  {
    std::string key;
    std::string text;
  };

  struct MacroFile
  {
    std::vector<Macro> macros;
    std::size_t skipped = 0;
    std::string problem;
  };

  class MacroTable
  {
  public:
    MacroTable() = default;
    explicit MacroTable(const std::vector<Macro> &macros);

    bool empty() const { return exact_.empty(); }
    std::optional<std::string> expand(const std::string &word) const;

  private:
    std::map<std::string, std::string> exact_;
    std::map<std::u32string, std::string> any_case_;
  };

  std::string macro_problem(const Macro &macro);
  bool put_macro(std::vector<Macro> &macros, const Macro &macro);

  MacroFile macros_from_text(std::string_view text);
  std::string macros_to_text(const std::vector<Macro> &macros);
}

#endif
