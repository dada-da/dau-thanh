// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_FAKE_FIELD_H
#define VIETIME_FAKE_FIELD_H

#include <string>

#include "diff_apply.h"
#include "typist.h"

namespace vietime_win
{
  inline std::string pop_char(const std::string &text)
  {
    return text.substr(0, text.size() - vietime_hook::utf8_suffix(text, 1, nullptr).size());
  }

  class FakeField
  {
  public:
    explicit FakeField(Field kind, EngineOptions options = {}, const MacroTable &macros = {}) : kind_(kind)
    {
      typist.configure(options, macros);
    }

    void insert(const std::string &piece)
    {
      text += piece;
      suggestion = kind_ == Field::Suggesting ? "goi y" : "";
    }

    void backspace()
    {
      if (!suggestion.empty())
        suggestion.clear();
      else
        text = pop_char(text);
    }

    void apply(const Edit &edit)
    {
      std::size_t backspaces = edit.backspaces;
      if (edit.clear_suggestion)
      {
        suggestion.clear();
        text += "\xE2\x80\xAF";
        backspaces++;
      }
      for (std::size_t i = 0; i < backspaces; i++)
        backspace();
      if (!edit.insert.empty())
        insert(edit.insert);
    }

    void native(char key)
    {
      physical++;
      if (key == '\b')
        backspace();
      else
        insert(std::string(1, key));
    }

    void press(char key)
    {
      KeyPress press;
      press.kind = key == '\b'   ? KeyKind::Backspace
                   : key == '\n' ? KeyKind::Submit
                                 : KeyKind::Char;
      press.codepoint = static_cast<unsigned char>(key);

      const Reaction reaction = typist.press(press, kind_);
      if (kind_ == Field::Game && reaction.swallow && !reaction.key_before_edit && !reaction.key_after_edit)
        lost_keys++;
      if (reaction.key_before_edit)
        native(key);
      apply(reaction.edit);
      if (!reaction.swallow || reaction.key_after_edit)
        native(key);
    }

    void type(const std::string &keys)
    {
      for (char key : keys)
        press(key);
    }

    Typist typist;
    std::string text;
    std::string suggestion;
    int physical = 0;
    int lost_keys = 0;

  private:
    Field kind_;
  };
}

#endif
