// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <string>

#include "check.h"
#include "composer.h"
#include "diff_apply.h"

using namespace vietime_mac;
using vietime_win::EngineOptions;
using vietime_win::KeyKind;
using vietime_win::KeyPress;

namespace
{
  struct Field
  {
    explicit Field(Style style, EngineOptions options = {})
    {
      composer.configure(options);
      composer.set_style(style);
    }

    void erase()
    {
      text.erase(text.size() - vietime_hook::utf8_suffix(text, 1, nullptr).size());
    }

    void apply(const Output &output)
    {
      for (std::size_t i = 0; i < output.backspaces; i++)
        erase();
      if (!output.insert.empty())
      {
        text += output.insert;
        marked.clear();
      }
      if (output.update_marked)
        marked = output.marked;
    }

    void press(char key)
    {
      KeyPress press;
      press.kind = key == '\b'   ? KeyKind::Backspace
                   : key == '\n' ? KeyKind::Submit
                   : key == '\x1b' ? KeyKind::Other
                                   : KeyKind::Char;
      press.codepoint = static_cast<unsigned char>(key);
      const Output output = composer.press(press);
      apply(output);
      if (output.swallow || key == '\x1b')
        return;
      check_str(marked, "", "khong con gach chan khi nhuong phim");
      if (key == '\b')
      {
        if (!text.empty())
          erase();
      }
      else
        text += key;
    }

    std::string type(const std::string &keys)
    {
      for (char key : keys)
        press(key);
      return text + "|" + marked;
    }

    Composer composer;
    std::string text;
    std::string marked;
  };
}

void test_mac_composer()
{
  check_str(Field(Style::Inline).type("tieengs Vieetj "), "tiếng Việt |", "mac thay tai cho");
  check_str(Field(Style::Inline).type("tieengs"), "tiếng|", "mac thay tai cho, dang go");
  check_str(Field(Style::Inline).type("tieengs\b\bn\n"), "tiến\n|", "mac thay tai cho, xoa lui");
  check_str(Field(Style::Inline).type("data\n"), "data\n|", "mac thay tai cho, khoi phuc khi Enter");

  check_str(Field(Style::Marked).type("tieengs"), "|tiếng", "mac gach chan, dang go");
  check_str(Field(Style::Marked).type("tieengs Vieetj "), "tiếng Việt |", "mac gach chan");
  check_str(Field(Style::Marked).type("tieengs\b\bn"), "|tiến", "mac gach chan, xoa lui");
  check_str(Field(Style::Marked).type("a\b\b"), "|", "mac gach chan, xoa het");
  check_str(Field(Style::Marked).type("ab\b\b b"), " |b", "mac gach chan, xoa het roi go tiep");
  check_str(Field(Style::Marked).type("data\n"), "data\n|", "mac gach chan, khoi phuc khi Enter");
  check_str(Field(Style::Marked).type("vieetj\x1b"), "việt|", "mac gach chan, phim khac thi chot chu");
  check_str(Field(Style::Marked).type(" , "), " , |", "mac gach chan, dau cau khi chua co chu");

  Field left(Style::Marked);
  left.type("vieetj");
  left.apply(left.composer.finish());
  check_str(left.text + "|" + left.marked, "việt|", "mac gach chan, mat focus");

  Field stayed(Style::Inline);
  stayed.type("vieetj");
  stayed.apply(stayed.composer.finish());
  check_str(stayed.text, "việt", "mac thay tai cho, mat focus");
  check_eq(stayed.composer.composing(), false, "mac thay tai cho, mat focus thi quen chu");

  EngineOptions vni;
  vni.vni = true;
  check_str(Field(Style::Marked, vni).type("vie65t "), "việt |", "mac VNI");
}
