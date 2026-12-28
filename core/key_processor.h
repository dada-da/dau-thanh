// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef KEY_PROCESSOR_H
#define KEY_PROCESSOR_H

#include <cstddef>
#include <string>
#include <vector>
#include <optional>
#include "tone_table.h"
#include "input_method.h"
#include "syllable.h"

namespace vietime
{
  constexpr std::size_t kDefaultMaxLen = 32;
  struct Transform
  {
    char key = 0;
    bool was_tone = false;
    bool inserted = false;
    std::size_t pos = 0;
    std::size_t count = 0;
    char32_t old_chars[2] = {0, 0};
    Tone old_tone = TONE_NONE;
  };

  struct RawKey
  {
    char key = 0;
    std::size_t pos = 0;
  };

  struct KeyResult
  {
    bool consumed = false;
    bool has_commit = false;
    std::string commit_text;
  };

  class KeyProcessor
  {
  public:
    KeyProcessor() = default;
    explicit KeyProcessor(size_t max_len);

    KeyResult handle_key(char c);
    bool backspace();
    void reset();
    void set_method(InputMethod m);
    void set_tone_placement(TonePlacement p);
    void set_auto_restore(bool enabled);
    void set_standalone_w(bool enabled);
    std::string commit();

    std::string preedit() const;
    bool empty() const;
    size_t char_count() const;

  private:
    std::u32string render() const;
    Tone tone_by_input_method(char key) const;
    bool is_active(const Transform &t) const;
    bool insert_standalone_horn(char key, bool is_upper);
    void push_raw(char key, bool is_upper);
    void record_key(char c, std::size_t pos);
    void forget_key(char key);
    bool is_digit_run(char key) const;
    void make_literal();
    bool should_restore() const;
    std::string raw_text() const;

    std::u32string base_;
    std::vector<int> upper_;
    Tone tone_ = TONE_NONE;
    std::optional<std::size_t> block_modified_pos_;
    size_t max_len_ = kDefaultMaxLen;
    InputMethod method_ = METHOD_TELEX;
    TonePlacement tone_placement_ = PLACEMENT_CLASSIC;
    std::vector<Transform> history_;
    std::vector<RawKey> raw_;
    bool literal_ = false;
    bool late_circumflex_ = false;
    bool deliberate_undo_ = false;
    bool auto_restore_ = true;
    bool standalone_w_ = false;
  };
}

#endif /* KEY_PROCESSOR_H */