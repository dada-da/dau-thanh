// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "typist.h"

#include <new>
#include <string_view>

#include "diff_apply.h"

namespace vietime_win
{
  namespace
  {
    Edit edit_between(const std::string &from, const std::string &to, Field field)
    {
      vietime_hook::Diff diff = vietime_hook::shortest_diff(from, to);

      Edit edit;
      edit.backspaces = diff.backspaces;
      edit.insert = diff.insert;
      edit.clear_suggestion = field == Field::Suggesting && edit.backspaces > 0;
      return edit;
    }

    std::string without_last(const std::string &text)
    {
      const std::string last = vietime_hook::utf8_suffix(text, 1, nullptr);
      return text.substr(0, text.size() - last.size());
    }

    bool ends_macro(char key)
    {
      const auto between = [key](char first, char last) { return first <= key && key <= last; };
      return !between('0', '9') && !between('a', 'z') && !between('A', 'Z') &&
             std::string_view("@/\\_-.").find(key) == std::string_view::npos;
    }

    constexpr std::size_t kMaxWord = 256;
    constexpr const char *kOpeners = "([{<\"'";
  }

  Typist::Typist() : ctx_(vietime_create())
  {
    if (ctx_ == nullptr)
      throw std::bad_alloc();
  }

  Typist::~Typist()
  {
    vietime_destroy(ctx_);
  }

  void Typist::configure(const EngineOptions &options, const MacroTable &macros)
  {
    forget();
    macros_ = macros;
    vietime_set_method(ctx_, options.vni ? VIETIME_METHOD_VNI : VIETIME_METHOD_TELEX);
    vietime_set_tone_placement(
        ctx_, options.modern_tone ? VIETIME_PLACEMENT_MODERN : VIETIME_PLACEMENT_CLASSIC);
    vietime_set_auto_restore(ctx_, options.auto_restore);
    vietime_set_standalone_w(ctx_, options.standalone_w);
  }

  void Typist::forget()
  {
    (void)vietime_reset(ctx_);
    shown_.clear();
    before_.clear();
    word_known_ = true;
  }

  void Typist::set_vietnamese(bool vietnamese)
  {
    if (vietnamese_ == vietnamese)
      return;
    forget();
    vietnamese_ = vietnamese;
  }

  void Typist::remember_ended(const std::string &text)
  {
    if (text.empty() || text.back() == ' ')
    {
      before_.clear();
      word_known_ = true;
      return;
    }
    if (uses_macros() && word_known_)
      before_ += text;
    if (before_.size() > kMaxWord)
    {
      before_.clear();
      word_known_ = false;
    }
  }

  std::optional<std::string> Typist::expand(const std::string &finished) const
  {
    if (!uses_macros() || !word_known_)
      return std::nullopt;

    for (const std::string &tail : {shown_, finished})
    {
      const std::string word = before_ + tail;
      const std::size_t start = word.find_first_not_of(kOpeners);
      for (const std::size_t from : {std::size_t{0}, start})
      {
        if (from >= word.size())
          continue;
        if (const std::optional<std::string> text = macros_.expand(word.substr(from)))
          return word.substr(0, from) + *text;
      }
    }
    return std::nullopt;
  }

  Reaction Typist::press(const KeyPress &key, Field field)
  {
    switch (key.kind)
    {
    case KeyKind::Char:
      return type(key.codepoint, field);
    case KeyKind::Backspace:
      return erase(field);
    case KeyKind::Submit:
      return submit(field);
    case KeyKind::Other:
      forget();
      return {};
    case KeyKind::Ignored:
      return {};
    }
    return {};
  }

  Reaction Typist::type(uint32_t codepoint, Field field)
  {
    if (codepoint < 0x20 || codepoint > 0x7E)
    {
      forget();
      return {};
    }

    const std::string key(1, static_cast<char>(codepoint));
    std::string wanted = key;
    bool ended = true;
    if (vietnamese_)
    {
      const VietimeKeyResult result = vietime_process_key(ctx_, codepoint);
      if (result.error != VIETIME_OK)
      {
        forget();
        return {};
      }
      wanted.assign(result.text, result.text_length);
      if (!result.key_consumed)
        wanted += key;
      ended = result.text_committed || !result.key_consumed;
    }

    std::string from = shown_;
    if (ended && ends_macro(key.front()))
    {
      if (const std::optional<std::string> text = expand(wanted.substr(0, wanted.size() - 1)))
      {
        from = before_ + shown_;
        wanted = *text + key;
        before_.clear();
      }
    }

    Reaction reaction;
    if (field == Field::Game)
    {
      reaction.edit = edit_between(from + key, wanted, field);
      reaction.swallow = reaction.key_before_edit = !reaction.edit.empty();
    }
    else if (wanted != from + key)
    {
      reaction.edit = edit_between(from, wanted, field);
      reaction.swallow = true;
    }

    shown_ = ended ? std::string() : wanted;
    if (ended)
      remember_ended(wanted);
    return reaction;
  }

  Reaction Typist::erase(Field field)
  {
    if (shown_.empty())
    {
      if (before_.empty() || field == Field::Suggesting)
        word_known_ = false;
      before_ = word_known_ ? without_last(before_) : std::string();
      return {};
    }

    const VietimeKeyResult result = vietime_backspace(ctx_);
    if (result.error != VIETIME_OK)
    {
      forget();
      return {};
    }

    const std::string wanted(result.text, result.text_length);
    const std::string native = without_last(shown_);

    Reaction reaction;
    if (field == Field::Game)
    {
      reaction.edit = edit_between(native, wanted, field);
      reaction.swallow = reaction.key_before_edit = !reaction.edit.empty();
    }
    else if (wanted != native || field == Field::Suggesting)
    {
      reaction.edit = edit_between(shown_, wanted, field);
      reaction.swallow = true;
    }

    shown_ = wanted;
    return reaction;
  }

  Reaction Typist::submit(Field field)
  {
    const VietimeKeyResult result = vietime_flush(ctx_);
    const bool changed = result.error == VIETIME_OK && result.text_committed;
    const std::string finished = changed ? std::string(result.text, result.text_length) : shown_;

    Reaction reaction;
    if (const std::optional<std::string> text = expand(finished))
      reaction.edit = edit_between(before_ + shown_, *text, field);
    else
      reaction.edit = edit_between(shown_, finished, field);
    reaction.swallow = reaction.key_after_edit = !reaction.edit.empty();

    forget();
    return reaction;
  }
}
