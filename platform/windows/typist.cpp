// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "typist.h"

#include <new>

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

  void Typist::configure(const EngineOptions &options)
  {
    forget();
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

    const VietimeKeyResult result = vietime_process_key(ctx_, codepoint);
    if (result.error != VIETIME_OK)
    {
      forget();
      return {};
    }

    const std::string key(1, static_cast<char>(codepoint));
    std::string wanted(result.text, result.text_length);
    if (!result.key_consumed)
      wanted += key;

    Reaction reaction;
    if (field == Field::Game)
    {
      reaction.edit = edit_between(shown_ + key, wanted, field);
      reaction.swallow = reaction.key_before_edit = !reaction.edit.empty();
    }
    else if (wanted != shown_ + key)
    {
      reaction.edit = edit_between(shown_, wanted, field);
      reaction.swallow = true;
    }

    shown_ = result.text_committed || !result.key_consumed ? std::string() : wanted;
    return reaction;
  }

  Reaction Typist::erase(Field field)
  {
    if (shown_.empty())
      return {};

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
    const std::string wanted(result.text, result.text_length);

    Reaction reaction;
    if (result.error == VIETIME_OK && result.text_committed)
      reaction.edit = edit_between(shown_, wanted, field);
    reaction.swallow = reaction.key_after_edit = !reaction.edit.empty();

    shown_.clear();
    return reaction;
  }
}
