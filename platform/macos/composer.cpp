// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "composer.h"

#include "diff_apply.h"

namespace vietime_mac
{
  using vietime_win::Field;
  using vietime_win::KeyKind;
  using vietime_win::KeyPress;
  using vietime_win::Reaction;

  namespace
  {
    std::string drop_last(const std::string &text, std::size_t count)
    {
      return text.substr(0, text.size() - vietime_hook::utf8_suffix(text, static_cast<unsigned>(count), nullptr).size());
    }
  }

  Output Composer::press(const KeyPress &key)
  {
    if (key.kind == KeyKind::Ignored)
      return {};

    const Reaction reaction = typist_.press(key, Field::Plain);
    const bool is_char = key.kind == KeyKind::Char && key.codepoint >= 0x20 && key.codepoint <= 0x7E;
    const bool pass = !reaction.swallow || reaction.key_after_edit;

    std::string text = drop_last(shown_, reaction.edit.backspaces) + reaction.edit.insert;
    bool key_in_text = false;
    if (pass && is_char)
    {
      text += static_cast<char>(key.codepoint);
      key_in_text = true;
    }
    else if (pass && key.kind == KeyKind::Backspace && !text.empty())
    {
      text = drop_last(text, 1);
      key_in_text = true;
    }

    const std::string before = shown_;
    shown_ = typist_.composing() ? text : std::string();

    Output output;
    if (style_ == Style::Inline)
    {
      output.backspaces = reaction.edit.backspaces;
      output.insert = reaction.edit.insert;
      output.swallow = !pass;
      return output;
    }

    if (before.empty() && shown_.empty())
      return output;

    output.swallow = !pass || key_in_text;
    if (typist_.composing() || key.kind == KeyKind::Backspace)
    {
      output.update_marked = true;
      output.marked = shown_;
      return output;
    }

    output.insert = text;
    return output;
  }

  Output Composer::finish()
  {
    Output output;
    if (style_ == Style::Marked)
      output.insert = shown_;
    forget();
    return output;
  }

  void Composer::forget()
  {
    typist_.forget();
    shown_.clear();
  }
}
