// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "macros.h"

#include <algorithm>
#include <initializer_list>

#include "case_map.h"
#include "utf8.h"

namespace vietime_win
{
  namespace
  {
    constexpr std::string_view kBom = "\xEF\xBB\xBF";
    constexpr std::string_view kHeader = "DO NOT DELETE THIS LINE*** version=";
    constexpr std::size_t kMaxKey = 32;
    constexpr std::size_t kMaxText = 1024;

    std::u32string to_upper(std::u32string text)
    {
      std::transform(text.begin(), text.end(), text.begin(), vietime::to_upper_viet);
      return text;
    }

    bool has_case(char32_t c)
    {
      return vietime::to_upper_viet(c) != c;
    }

    std::string_view trim(std::string_view text)
    {
      const std::size_t first = text.find_first_not_of(" \t\r");
      if (first == std::string_view::npos)
        return {};
      return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
    }

    bool is_header(std::string_view line)
    {
      if (!line.empty() && line.front() == ';')
        line.remove_prefix(1);
      return line.substr(0, kHeader.size()) == kHeader;
    }

    bool looks_like_viqr(std::string_view text)
    {
      if (std::any_of(text.begin(), text.end(), [](char c) { return static_cast<unsigned char>(c) >= 0x80; }))
        return false;
      const auto marks = {"a^", "e^", "o^", "a(", "o+", "u+"};
      return std::any_of(marks.begin(), marks.end(),
                         [&](const char *mark) { return text.find(mark) != std::string_view::npos; });
    }
  }

  MacroTable::MacroTable(const std::vector<Macro> &macros)
  {
    for (const Macro &macro : macros)
    {
      exact_[macro.key] = macro.text;
      any_case_[to_upper(vietime::utf8_to_utf32(macro.key))] = macro.text;
    }
  }

  std::optional<std::string> MacroTable::expand(const std::string &word) const
  {
    const auto exact = exact_.find(word);
    if (exact != exact_.end())
      return exact->second;

    const std::u32string typed = vietime::utf8_to_utf32(word);
    const auto found = any_case_.find(to_upper(typed));
    if (found == any_case_.end())
      return std::nullopt;

    std::u32string text = vietime::utf8_to_utf32(found->second);
    const auto upper_count = std::count_if(typed.begin(), typed.end(), [](char32_t c)
                                           { return !has_case(c) && has_case(vietime::to_lower_viet(c)); });
    if (upper_count >= 2 && std::none_of(typed.begin(), typed.end(), has_case))
      text = to_upper(text);
    else if (!text.empty() && !typed.empty() && has_case(vietime::to_lower_viet(typed.front())) && !has_case(typed.front()))
      text.front() = vietime::to_upper_viet(text.front());
    return vietime::utf32_to_utf8(text);
  }

  std::string macro_problem(const Macro &macro)
  {
    if (macro.key.empty())
      return "Nhập chữ gõ tắt, ví dụ vn.";
    if (macro.key.find_first_of(" \t\r\n") != std::string::npos)
      return "Chữ gõ tắt không được có dấu cách.";
    if (macro.key.find(':') != std::string::npos)
      return "Chữ gõ tắt không được có dấu hai chấm.";
    if (vietime::utf8_char_count(macro.key) > kMaxKey)
      return "Chữ gõ tắt dài quá 32 ký tự.";
    if (macro.text.empty())
      return "Nhập nội dung thay thế, ví dụ Việt Nam.";
    if (macro.text.find_first_of("\r\n") != std::string::npos)
      return "Nội dung thay thế chỉ được một dòng.";
    if (vietime::utf8_char_count(macro.text) > kMaxText)
      return "Nội dung thay thế dài quá 1024 ký tự.";
    return "";
  }

  bool put_macro(std::vector<Macro> &macros, const Macro &macro)
  {
    for (Macro &old : macros)
    {
      if (old.key == macro.key)
      {
        old.text = macro.text;
        return false;
      }
    }
    macros.push_back(macro);
    return true;
  }

  MacroFile macros_from_text(std::string_view text)
  {
    MacroFile file;
    if (text.substr(0, kBom.size()) == kBom)
      text.remove_prefix(kBom.size());
    if (!vietime::utf8_is_valid(std::string(text)))
    {
      file.problem = "File không phải Unicode. Mở file bằng UniKey rồi lưu lại, sau đó nhập lần nữa.";
      return file;
    }
    if (!is_header(text) && looks_like_viqr(text))
    {
      file.problem = "File gõ tắt kiểu cũ (VIQR). Mở file bằng UniKey 4 rồi lưu lại, sau đó nhập lần nữa.";
      return file;
    }

    while (!text.empty())
    {
      const std::size_t end = text.find('\n');
      std::string_view line = text.substr(0, end);
      text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
      if (trim(line).empty() || is_header(line))
        continue;

      const std::size_t colon = line.find(':');
      Macro macro;
      if (colon != std::string_view::npos)
      {
        macro.key = trim(line.substr(0, colon));
        macro.text = trim(line.substr(colon + 1));
      }
      if (macro_problem(macro).empty())
        put_macro(file.macros, macro);
      else
        file.skipped++;
    }
    return file;
  }

  std::string macros_to_text(const std::vector<Macro> &macros)
  {
    std::string text = std::string(kBom) + ";" + std::string(kHeader) + "1 ***\r\n";
    for (const Macro &macro : macros)
      text += macro.key + ":" + macro.text + "\r\n";
    return text;
  }
}
