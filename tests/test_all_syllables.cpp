// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "key_processor.h"
#include "utf8.h"

using namespace vietime;

namespace
{
  struct Rime
  {
    std::u32string nucleus;
    std::size_t tone_pos;
    std::vector<std::u32string> codas;
  };

  const std::vector<Rime> kRimes = {
      {U"a", 0, {U"", U"c", U"ch", U"m", U"n", U"ng", U"nh", U"p", U"t"}},
      {U"ă", 0, {U"c", U"m", U"n", U"ng", U"p", U"t"}},
      {U"â", 0, {U"c", U"m", U"n", U"ng", U"p", U"t"}},
      {U"e", 0, {U"", U"c", U"m", U"n", U"ng", U"p", U"t"}},
      {U"ê", 0, {U"", U"ch", U"m", U"n", U"nh", U"p", U"t"}},
      {U"i", 0, {U"", U"ch", U"m", U"n", U"nh", U"p", U"t"}},
      {U"o", 0, {U"", U"c", U"m", U"n", U"ng", U"p", U"t"}},
      {U"ô", 0, {U"", U"c", U"m", U"n", U"ng", U"p", U"t"}},
      {U"ơ", 0, {U"", U"m", U"n", U"p", U"t"}},
      {U"u", 0, {U"", U"c", U"m", U"n", U"ng", U"p", U"t"}},
      {U"ư", 0, {U"", U"c", U"m", U"n", U"ng", U"t"}},
      {U"y", 0, {U""}},
      {U"ai", 0, {U""}}, {U"ao", 0, {U""}}, {U"au", 0, {U""}}, {U"ay", 0, {U""}},
      {U"âu", 0, {U""}}, {U"ây", 0, {U""}}, {U"eo", 0, {U""}}, {U"êu", 0, {U""}},
      {U"ia", 0, {U""}}, {U"iu", 0, {U""}}, {U"oi", 0, {U""}}, {U"ôi", 0, {U""}},
      {U"ơi", 0, {U""}}, {U"ua", 0, {U""}}, {U"ui", 0, {U""}}, {U"ưa", 0, {U""}},
      {U"ưi", 0, {U""}}, {U"ưu", 0, {U""}},
      {U"iê", 1, {U"c", U"m", U"n", U"ng", U"p", U"t"}},
      {U"oa", 0, {U""}},
      {U"oa", 1, {U"c", U"ch", U"m", U"n", U"ng", U"nh", U"p", U"t"}},
      {U"oă", 1, {U"c", U"m", U"n", U"ng", U"t"}},
      {U"oe", 0, {U""}},
      {U"oe", 1, {U"n", U"t"}},
      {U"uâ", 1, {U"n", U"ng", U"t"}},
      {U"uê", 1, {U"", U"ch", U"nh"}},
      {U"uô", 1, {U"c", U"m", U"n", U"ng", U"t"}},
      {U"ươ", 1, {U"c", U"m", U"n", U"ng", U"p", U"t"}},
      {U"uy", 0, {U""}},
      {U"uy", 1, {U"ch", U"n", U"nh", U"t"}},
      {U"uơ", 1, {U""}},
      {U"iêu", 1, {U""}}, {U"oai", 1, {U""}}, {U"oao", 1, {U""}}, {U"oay", 1, {U""}},
      {U"oeo", 1, {U""}}, {U"uây", 1, {U""}}, {U"uôi", 1, {U""}}, {U"uya", 1, {U""}},
      {U"uyu", 1, {U""}}, {U"ươi", 1, {U""}}, {U"ươu", 1, {U""}},
      {U"uyê", 2, {U"n", U"t"}},
  };

  const std::vector<std::u32string> kInitials = {
      U"", U"b", U"c", U"ch", U"d", U"đ", U"g", U"gh", U"gi", U"h", U"k", U"kh",
      U"l", U"m", U"n", U"ng", U"ngh", U"nh", U"p", U"ph", U"qu", U"r", U"s",
      U"t", U"th", U"tr", U"v", U"x"};

  const std::vector<std::u32string> kToned = {
      U"aàảãáạ", U"ăằẳẵắặ", U"âầẩẫấậ", U"eèẻẽéẹ", U"êềểễếệ", U"iìỉĩíị",
      U"oòỏõóọ", U"ôồổỗốộ", U"ơờởỡớợ", U"uùủũúụ", U"ưừửữứự", U"yỳỷỹýỵ"};

  const std::string kTelexTones = " frxsj";
  const std::string kVniTones = " 23415";

  char32_t with_tone(char32_t vowel, std::size_t tone)
  {
    for (const std::u32string &row : kToned)
    {
      if (row[0] == vowel)
        return row[tone];
    }

    return vowel;
  }

  bool is_spelled(const std::u32string &initial, const Rime &rime)
  {
    const char32_t first = rime.nucleus[0];

    if (rime.nucleus == U"uơ")
      return initial == U"h" || initial == U"th" || initial == U"kh";
    if (initial == U"gi")
      return first != U'i' && first != U'y';
    if (initial == U"g")
      return rime.nucleus != U"iu" && rime.nucleus != U"ia";
    if (initial == U"qu")
      return first != U'u' && first != U'ư' && !(first == U'o' && rime.nucleus.size() > 1);

    return true;
  }

  struct Split
  {
    std::string letters;
    std::string marks;
  };

  Split spell(char32_t c, bool vni)
  {
    switch (c)
    {
    case U'ă':
      return {"a", vni ? "8" : "w"};
    case U'â':
      return {"a", vni ? "6" : "a"};
    case U'ê':
      return {"e", vni ? "6" : "e"};
    case U'ô':
      return {"o", vni ? "6" : "o"};
    case U'ơ':
      return {"o", vni ? "7" : "w"};
    case U'ư':
      return {"u", vni ? "7" : "w"};
    case U'đ':
      return {"d", vni ? "9" : "d"};
    default:
      return {std::string(1, static_cast<char>(c)), ""};
    }
  }

  std::string spell_inline(const std::u32string &text, bool vni)
  {
    std::string keys;

    for (char32_t c : text)
    {
      const Split s = spell(c, vni);
      keys += s.letters + s.marks;
    }

    return keys;
  }

  std::string spell_marks_last(const std::u32string &text, bool vni)
  {
    std::string keys;
    std::string marks;

    for (std::size_t i = 0; i < text.size(); i++)
    {
      const Split s = spell(text[i], vni);
      keys += s.letters;

      if (text[i] == U'ư' && i + 1 < text.size() && text[i + 1] == U'ơ')
        continue;

      marks += s.marks;
    }

    return keys + marks;
  }

  std::string commit_keys(const std::string &keys, bool vni)
  {
    KeyProcessor kp;
    kp.set_method(vni ? METHOD_VNI : METHOD_TELEX);

    for (char c : keys)
      kp.handle_key(c);

    return kp.commit();
  }

  bool is_natural(const std::u32string &coda, std::size_t tone)
  {
    const bool is_stop = coda == U"c" || coda == U"ch" || coda == U"p" || coda == U"t";

    return !is_stop || tone >= 4;
  }

  std::string type_keys(const std::string &keys, bool vni, char retype = 0)
  {
    KeyProcessor kp;
    kp.set_method(vni ? METHOD_VNI : METHOD_TELEX);

    for (char c : keys)
      kp.handle_key(c);

    if (retype != 0)
    {
      kp.backspace();
      kp.handle_key(retype);
    }

    return kp.preedit();
  }

  void check_syllable(const std::u32string &initial, const Rime &rime, const std::u32string &coda, std::size_t tone, bool vni)
  {
    std::u32string toned = rime.nucleus;
    toned[rime.tone_pos] = with_tone(toned[rime.tone_pos], tone);
    const std::string want = utf32_to_utf8(initial + toned + coda);

    const std::string tail = spell_inline(coda, vni);
    const std::string mark = tone == 0 ? "" : std::string(1, vni ? kVniTones[tone] : kTelexTones[tone]);
    const std::string head = spell_inline(initial + rime.nucleus, vni);

    std::vector<std::string> orders = {
        head + tail + mark,
        head + mark + tail,
        spell_marks_last(initial + rime.nucleus + coda, vni) + mark,
        spell_inline(initial, vni) + spell_marks_last(rime.nucleus, vni) + mark + tail,
    };

    if (rime.nucleus[0] == U'ư' && !vni && initial != U"gi")
      orders.push_back(spell_inline(initial, vni) + head.substr(spell_inline(initial, vni).size() + 1) + tail + mark);

    for (const std::string &keys : orders)
    {
      check_str(type_keys(keys, vni), want, keys);

      if (is_natural(coda, tone))
        check_str(commit_keys(keys, vni), want, keys + " commit");
    }

    if (!coda.empty())
    {
      const std::string keys = head + mark + tail;
      check_str(type_keys(keys, vni, keys.back()), want, keys + " <");
    }
  }
}

void test_all_syllables()
{
  for (const std::u32string &initial : kInitials)
  {
    for (const Rime &rime : kRimes)
    {
      if (!is_spelled(initial, rime))
        continue;

      for (const std::u32string &coda : rime.codas)
      {
        for (std::size_t tone = 0; tone < 6; tone++)
        {
          check_syllable(initial, rime, coda, tone, false);
          check_syllable(initial, rime, coda, tone, true);
        }
      }
    }
  }
}

void test_telex_rules()
{
  const std::vector<std::pair<std::string, std::string>> cases = {
      {"w", "ư"}, {"ww", "w"}, {"www", "ww"}, {"W", "Ư"}, {"WW", "W"},
      {"dw", "dư"}, {"ddwngs", "đứng"}, {"nhwng", "nhưng"}, {"dwowcj", "dược"},
      {"aaw", "ă"}, {"awa", "â"}, {"oow", "ơ"}, {"owo", "ô"}, {"aaww", "aw"},
      {"asfs", "á"}, {"ass", "as"}, {"thuowr", "thuở"}, {"thuowrng", "thưởng"},
      {"thuoww", "thuow"}, {"huowng", "hương"}, {"booong", "boong"}, {"uoow", "ươ"},
      {"dduowcj", "được"}, {"duowcjd", "được"}, {"muaw", "mưa"}, {"window", "window"}};

  for (const auto &[keys, want] : cases)
    check_str(type_keys(keys, false), want, keys);
}
