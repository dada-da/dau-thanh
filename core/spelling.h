// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef SPELLING_H
#define SPELLING_H

#include <string>

#include "tone_table.h"

namespace vietime
{
  bool has_split_vowels(const std::u32string &base);
  bool can_become_syllable(const std::u32string &base);
  bool is_valid_syllable(const std::u32string &base, Tone tone);
}

#endif
