// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "spelling.h"

#include <algorithm>
#include <iterator>
#include <string_view>

#include "rime_table.h"
#include "syllable.h"

namespace vietime
{
  namespace
  {
    struct RimeRule
    {
      std::u32string_view nucleus;
      std::u32string_view codas;
    };

    constexpr std::u32string_view kInitials[] = {
        U"", U"b", U"c", U"ch", U"d", U"đ", U"g", U"gh", U"gi", U"h", U"k",
        U"kh", U"l", U"m", U"n", U"ng", U"ngh", U"nh", U"p", U"ph", U"qu",
        U"r", U"s", U"t", U"th", U"tr", U"v", U"x", U"kr", U"đr", U"pl"};

    constexpr RimeRule kRimeRules[] = {
        {U"a", U"|c|ch|m|n|ng|nh|p|t|"},
        {U"ă", U"c|k|m|n|ng|p|t|"},
        {U"â", U"c|m|n|ng|p|t|"},
        {U"e", U"|c|m|n|ng|p|t|"},
        {U"ê", U"|c|ch|m|n|ng|nh|p|t|"},
        {U"i", U"|c|ch|m|n|ng|nh|p|t|"},
        {U"o", U"|c|m|n|ng|p|t|"},
        {U"ô", U"|c|m|n|ng|p|t|"},
        {U"ơ", U"|m|n|p|t|"},
        {U"u", U"|c|m|n|ng|p|t|"},
        {U"ư", U"|c|m|n|ng|t|"},
        {U"y", U"|ch|n|nh|p|t|"},
        {U"ai", U"|"}, {U"ao", U"|"}, {U"au", U"|"}, {U"ay", U"|"},
        {U"âu", U"|"}, {U"ây", U"|"}, {U"eo", U"|"}, {U"êu", U"|"},
        {U"ia", U"|"}, {U"iu", U"|"}, {U"oi", U"|"}, {U"ôi", U"|"},
        {U"ơi", U"|"}, {U"ua", U"|"}, {U"ui", U"|"}, {U"ưa", U"|"},
        {U"ưi", U"|"}, {U"ưu", U"|"},
        {U"iê", U"c|m|n|ng|p|t|"},
        {U"yê", U"m|n|ng|t|"},
        {U"oa", U"|c|ch|m|n|ng|nh|p|t|"},
        {U"oă", U"c|m|n|ng|p|t|"},
        {U"oe", U"|m|n|ng|t|"},
        {U"oo", U"c|ng|"},
        {U"uâ", U"n|ng|t|"},
        {U"uê", U"|ch|n|nh|"},
        {U"uô", U"c|m|n|ng|p|t|"},
        {U"uơ", U"|"},
        {U"ươ", U"c|m|n|ng|p|t|"},
        {U"uy", U"|ch|n|nh|p|t|"},
        {U"iêu", U"|"}, {U"yêu", U"|"}, {U"oai", U"|"}, {U"oao", U"|"},
        {U"oay", U"|"}, {U"oeo", U"|"}, {U"uây", U"|"}, {U"uêu", U"|"},
        {U"uôi", U"|"}, {U"uya", U"|"}, {U"uyu", U"|"}, {U"ươi", U"|"},
        {U"ươu", U"|"},
        {U"uyê", U"n|t|"},
    };

    bool has_coda(std::u32string_view codas, std::u32string_view coda)
    {
      while (!codas.empty())
      {
        const std::size_t end = codas.find(U'|');

        if (codas.substr(0, end) == coda)
          return true;

        codas.remove_prefix(end + 1);
      }

      return false;
    }

    bool is_stop(std::u32string_view coda)
    {
      return coda == U"c" || coda == U"ch" || coda == U"k" || coda == U"p" || coda == U"t";
    }
  }

  bool is_valid_syllable(const std::u32string &base, Tone tone)
  {
    const SyllableParts p = split_syllable(base);

    if (std::find(std::begin(kInitials), std::end(kInitials), p.initial) == std::end(kInitials))
      return false;

    if (is_stop(p.coda) && tone != TONE_NONE && tone != TONE_SAC && tone != TONE_NANG)
      return false;

    if (p.coda.empty() && is_vowel_cluster_prefix(p.nucleus))
      return true;

    return std::any_of(std::begin(kRimeRules), std::end(kRimeRules), [&p](const RimeRule &rule)
                       { return rule.nucleus == p.nucleus && has_coda(rule.codas, p.coda); });
  }
}
