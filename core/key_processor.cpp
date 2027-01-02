// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <cstring>
#include <cassert>
#include <string>
#include <string_view>
#include <algorithm>
#include <iterator>

#include "key_processor.h"
#include "transform_engine.h"
#include "utf8.h"
#include "case_map.h"
#include "spelling.h"

namespace vietime
{
  KeyProcessor::KeyProcessor(size_t max_len) : max_len_(max_len)
  {
  }

  KeyResult KeyProcessor::handle_key(char c)
  {
    bool is_upper = is_upper_ascii(c);
    char key = is_upper ? to_lower_ascii(c) : c;
    KeyResult result;

    if (is_word_boundary(key))
    {
      if (empty())
        return result;

      result.commit_text = commit() + c;
      result.has_commit = true;
      result.consumed = true;

      return result;
    }

    if (is_digit_run(key))
      make_literal();

    bool is_pass_through = literal_ || has_split_vowels(base_) || (auto_restore_ && !can_become_syllable(base_));

    if (is_modifier_block_key(key, method_) && block_modified_pos_.has_value())
      is_pass_through = true;

    if (!is_pass_through)
    {
      ModResult mod_result = apply_modifier(base_, key, method_);

      if (mod_result.applied)
      {
        Transform last;
        last.key = key;
        last.was_tone = false;
        last.pos = mod_result.pos;
        last.count = mod_result.count;
        last.old_chars[0] = mod_result.old_chars[0];
        last.old_chars[1] = mod_result.old_chars[1];

        history_.push_back(last);
        record_key(c, mod_result.pos + mod_result.count - 1);

        if (method_ == METHOD_TELEX && key != 'w' && key != 'd' && !is_vowel(base_.back()))
          late_circumflex_ = true;

        result.consumed = true;

        return result;
      }

      std::size_t undo_pos = history_.size();

      for (std::size_t i = history_.size(); i > 0; i--)
      {
        if (history_[i - 1].key == key && is_active(history_[i - 1]))
        {
          undo_pos = i - 1;
          break;
        }
      }

      if (undo_pos != history_.size())
      {
        const Transform t = history_[undo_pos];

        if (t.inserted && t.pos + 1 == base_.size())
        {
          history_.erase(history_.begin() + static_cast<std::ptrdiff_t>(undo_pos));
          base_[t.pos] = t.old_chars[0];
          block_modified_pos_ = t.pos;
          deliberate_undo_ = true;
          result.consumed = true;

          return result;
        }

        if (base_.size() >= max_len_)
        {
          // Qua API khong toi duoc: max_len_ = VIETIME_MAX_CODE_POINT, API chan truoc
          // (xem ime_api.h). Chi chay khi goi thang KeyProcessor.
          result.consumed = true;

          return result;
        }

        history_.erase(history_.begin() + static_cast<std::ptrdiff_t>(undo_pos));

        if (t.was_tone)
        {
          tone_ = t.old_tone;
        }
        else
        {
          for (std::size_t k = 0; k < t.count; k++)
          {
            base_[t.pos + k] = t.old_chars[k];
          }
        }

        if (to_lower_ascii(raw_.back().key) == key)
        {
          forget_key(key);
          deliberate_undo_ = true;
        }

        push_raw(key, is_upper);
        record_key(c, base_.size() - 1);
        block_modified_pos_ = base_.size() - 1;
        result.consumed = true;

        return result;
      }

      if (is_tone_removal_key(key, method_) && tone_ != TONE_NONE)
      {
        tone_ = TONE_NONE;
        record_key(c, base_.size() - 1);

        history_.erase(
            std::remove_if(history_.begin(), history_.end(),
                           [](const Transform &t)
                           {
                             return t.was_tone;
                           }),
            history_.end());
        result.consumed = true;

        return result;
      }

      const Tone t = tone_by_input_method(key);
      if (t != TONE_NONE && has_vowel(base_) && !block_modified_pos_.has_value())
      {
        Transform last;
        last.key = key;
        last.was_tone = true;
        last.old_tone = tone_;

        history_.push_back(last);

        tone_ = t;
        record_key(c, base_.size() - 1);
        result.consumed = true;

        return result;
      }
    }

    if (base_.size() >= max_len_)
    {
      result.consumed = true;

      return result;
    }

    if (!is_pass_through && insert_standalone_horn(key, is_upper))
    {
      record_key(c, base_.size() - 1);
      result.consumed = true;

      return result;
    }

    push_raw(key, is_upper);
    record_key(c, base_.size() - 1);

    result.consumed = true;

    return result;
  }

  bool KeyProcessor::is_active(const Transform &t) const
  {
    if (t.was_tone)
      return tone_ == tone_by_input_method(t.key);

    return t.pos < base_.size() && base_[t.pos + t.count - 1] != t.old_chars[t.count - 1];
  }

  bool KeyProcessor::insert_standalone_horn(char key, bool is_upper)
  {
    if (method_ != METHOD_TELEX || key != 'w')
      return false;

    static constexpr std::u32string_view kSafeInitials[] = {U"ch", U"đ", U"gi", U"kh", U"ng", U"nh", U"ph", U"th", U"tr"};
    const bool is_safe = std::find(std::begin(kSafeInitials), std::end(kSafeInitials), base_) != std::end(kSafeInitials);
    if (!is_safe && (!standalone_w_ || std::any_of(base_.begin(), base_.end(), is_vowel)))
      return false;

    Transform t;
    t.key = key;
    t.inserted = true;
    t.pos = base_.size();
    t.count = 1;
    t.old_chars[0] = U'w';
    history_.push_back(t);

    upper_.push_back(is_upper ? 1 : 0);
    base_.push_back(U'ư');

    return true;
  }

  void KeyProcessor::push_raw(char key, bool is_upper)
  {
    upper_.push_back(is_upper ? 1 : 0);
    base_.push_back(static_cast<char32_t>(static_cast<unsigned char>(key)));
    complete_horn_pair(base_);
  }

  void KeyProcessor::record_key(char c, std::size_t pos)
  {
    raw_.push_back({c, pos});
  }

  void KeyProcessor::forget_key(char key)
  {
    for (std::size_t i = raw_.size(); i > 0; i--)
    {
      if (to_lower_ascii(raw_[i - 1].key) == key)
      {
        raw_.erase(raw_.begin() + static_cast<std::ptrdiff_t>(i - 1));
        return;
      }
    }
  }

  bool KeyProcessor::is_digit_run(char key) const
  {
    if (!auto_restore_ || method_ != METHOD_VNI || literal_ || block_modified_pos_.has_value())
      return false;

    if (key < '0' || key > '9' || raw_.size() < 2 || !has_vowel(base_))
      return false;

    return std::all_of(raw_.end() - 2, raw_.end(), [](const RawKey &r)
                       { return r.key >= '0' && r.key <= '5'; });
  }

  void KeyProcessor::make_literal()
  {
    if (raw_.size() >= max_len_)
      return;

    base_.clear();
    upper_.clear();
    history_.clear();
    tone_ = TONE_NONE;
    literal_ = true;

    for (std::size_t i = 0; i < raw_.size(); i++)
    {
      const char c = raw_[i].key;
      const bool is_upper = is_upper_ascii(c);

      base_.push_back(static_cast<char32_t>(static_cast<unsigned char>(is_upper ? to_lower_ascii(c) : c)));
      upper_.push_back(is_upper ? 1 : 0);
      raw_[i].pos = i;
    }
  }

  bool KeyProcessor::should_restore() const
  {
    if (!auto_restore_ || literal_ || deliberate_undo_ || raw_.size() > max_len_)
      return false;

    const std::u32string word = base_.substr(0, base_.find_first_of(U"0123456789"));

    if (!has_vowel(word))
      return false;

    if (preedit() == raw_text())
      return false;

    if (!is_valid_syllable(word, tone_))
      return true;

    const char32_t last = word.back();

    return late_circumflex_ && tone_ == TONE_NONE && (last == U'c' || last == U'p' || last == U't');
  }

  std::string KeyProcessor::raw_text() const
  {
    std::string out;

    for (const RawKey &r : raw_)
      out.push_back(r.key);

    return out;
  }

  std::u32string KeyProcessor::render() const
  {
    assert(base_.size() == upper_.size());
    std::u32string out = base_;

    if (tone_ != TONE_NONE)
    {
      const size_t pos = find_tone_position(out, tone_placement_);
      if (pos != NO_TONE_POS)
      {
        out[pos] = apply_tone_to_vowel(out[pos], tone_);
      }
    }

    for (size_t i = 0; i < out.size(); i++)
    {
      if (upper_[i] == 1)
      {
        out[i] = to_upper_viet(out[i]);
      }
    }

    return out;
  }

  std::string KeyProcessor::preedit() const
  {
    return utf32_to_utf8(render());
  }

  bool KeyProcessor::backspace()
  {
    assert(base_.size() == upper_.size());
    history_.clear();

    if (base_.empty())
    {
      if (tone_ == TONE_NONE)
        return false;

      tone_ = TONE_NONE;
      return true;
    }

    base_.pop_back();
    upper_.pop_back();

    raw_.erase(
        std::remove_if(raw_.begin(), raw_.end(),
                       [this](const RawKey &r)
                       {
                         return r.pos >= base_.size();
                       }),
        raw_.end());

    if (base_.empty())
      literal_ = false;

    if (base_.empty())
      tone_ = TONE_NONE;

    if (block_modified_pos_.has_value() && *block_modified_pos_ >= base_.size())
    {
      tone_ = TONE_NONE;
      block_modified_pos_.reset();
      deliberate_undo_ = false;
    }

    return true;
  }

  void KeyProcessor::reset()
  {
    base_.clear();
    upper_.clear();
    history_.clear();
    raw_.clear();
    literal_ = false;
    late_circumflex_ = false;
    deliberate_undo_ = false;
    tone_ = TONE_NONE;
    block_modified_pos_.reset();
  }

  void KeyProcessor::set_method(InputMethod m)
  {
    method_ = m;
  }

  bool KeyProcessor::empty() const
  {
    return base_.empty();
  }

  size_t KeyProcessor::char_count() const
  {
    return base_.size();
  }

  Tone KeyProcessor::tone_by_input_method(char key) const
  {
    switch (method_)
    {
    case METHOD_VNI:
      return tone_from_vni(key);

    default:
      return tone_from_telex(key);
    }
  }

  void KeyProcessor::set_tone_placement(TonePlacement p)
  {
    tone_placement_ = p;
  }

  void KeyProcessor::set_standalone_w(bool enabled)
  {
    standalone_w_ = enabled;
  }

  void KeyProcessor::set_auto_restore(bool enabled)
  {
    auto_restore_ = enabled;
  }

  std::string KeyProcessor::commit()
  {
    if (empty())
      return "";

    std::string out = should_restore() ? raw_text() : preedit();
    reset();
    return out;
  }
}
