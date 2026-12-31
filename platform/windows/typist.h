// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_TYPIST_H
#define VIETIME_TYPIST_H

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "ime_api.h"
#include "macros.h"

namespace vietime_win
{
  enum class KeyKind
  {
    Char,
    Backspace,
    Submit,
    Other,
    Ignored,
  };

  struct KeyPress
  {
    KeyKind kind = KeyKind::Other;
    uint32_t codepoint = 0;
  };

  enum class Field
  {
    Plain,
    Suggesting,
    Game,
  };

  struct Edit
  {
    std::size_t backspaces = 0;
    std::string insert;
    bool clear_suggestion = false;

    bool empty() const { return backspaces == 0 && insert.empty(); }
  };

  struct Reaction
  {
    bool swallow = false;
    bool key_before_edit = false;
    bool key_after_edit = false;
    Edit edit;
  };

  struct EngineOptions
  {
    bool vni = false;
    bool auto_restore = true;
    bool standalone_w = false;
    bool modern_tone = false;
  };

  class Typist
  {
  public:
    Typist();
    ~Typist();
    Typist(const Typist &) = delete;
    Typist &operator=(const Typist &) = delete;

    void configure(const EngineOptions &options, const MacroTable &macros = {});
    void set_vietnamese(bool vietnamese);
    void allow_macros(bool allowed) { macros_allowed_ = allowed; }
    Reaction press(const KeyPress &key, Field field);
    void forget();
    bool composing() const { return !shown_.empty() || !before_.empty(); }

  private:
    Reaction type(uint32_t codepoint, Field field);
    Reaction erase(Field field);
    Reaction submit(Field field);

    bool uses_macros() const { return macros_allowed_ && !macros_.empty(); }
    void remember_ended(const std::string &text);
    std::optional<std::string> expand(const std::string &finished) const;

    vietime_ctx *ctx_;
    MacroTable macros_;
    bool vietnamese_ = true;
    bool macros_allowed_ = true;
    bool word_known_ = true;
    std::string before_;
    std::string shown_;
  };
}

#endif
