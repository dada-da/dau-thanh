// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <random>
#include <string>

#include "case_map.h"
#include "check.h"
#include "fake_field.h"
#include "macros.h"

using namespace vietime_win;

namespace
{
  const std::vector<Macro> kMacros = {
      {"vn", "Việt Nam"}, {"đc", "được"}, {"ko", "không"}, {"1h", "một giờ"}, {"a/c", "anh chị"}, {"HN", "Hà Nội"}, {"mail", "da@vidu.vn"}, {"hoà", "hoà bình"}};

  void types_to(const std::string &keys, const std::string &want, bool vietnamese = true, bool in_browser = true)
  {
    for (Field kind : {Field::Plain, Field::Suggesting, Field::Game})
    {
      if (kind == Field::Suggesting && !in_browser)
        continue;
      EngineOptions options;
      options.modern_tone = true;
      FakeField field(kind, options, MacroTable(kMacros));
      field.typist.set_vietnamese(vietnamese);
      field.type(keys);
      check_str(field.text, want, "go tat " + keys + " o " + std::to_string(static_cast<int>(kind)));
      check_eq(field.lost_keys, 0, "go tat khong mat phim");
    }
  }

  void test_expand()
  {
    types_to("vn ", "Việt Nam ");
    types_to("vn\n", "Việt Nam\n");
    types_to("vn, ko! ", "Việt Nam, không! ");
    types_to("ddc ", "được ");
    types_to("Vn VN vN ", "Việt Nam VIỆT NAM Việt Nam ");
    types_to("Ko KO DDc DDC ", "Không KHÔNG Được ĐƯỢC ");
    types_to("hn HN ", "Hà Nội Hà Nội ");
    types_to("1h a/c ", "một giờ anh chị ");
    types_to("(vn) \"ko\" ", "(Việt Nam) \"không\" ");
    types_to("hoaf tieengs ", "hoà bình tiếng ");
    types_to("vm\bn ", "Việt Nam ");
  }

  void test_leave_alone()
  {
    types_to("vnn avn svn ", "vnn avn svn ");
    types_to("shop.vn vn.com a@vn vn-1 ", "shop.vn vn.com a@vn vn-1 ");
    types_to("abc \bvn ", "abcvn ", true, false);
    types_to(std::string(300, '1') + "vn vn ", std::string(300, '1') + "vn Việt Nam ");
    types_to("tieengs vieetj ", "tiếng việt ");

    FakeField field(Field::Plain, {}, MacroTable(kMacros));
    field.typist.allow_macros(false);
    field.type("vn ");
    check_str(field.text, "vn ", "bang go tat khong tu thay");
  }

  void test_english()
  {
    types_to("vn vieetj as ko\n", "Việt Nam vieetj as không\n", false);
    types_to("1h vm\bn ", "một giờ Việt Nam ", false, false);
  }

  void test_file()
  {
    const std::string saved = macros_to_text(kMacros);
    check(saved.rfind("\xEF\xBB\xBF;DO NOT DELETE THIS LINE*** version=1 ***", 0) == 0, "dong dau giong UniKey");
    const MacroFile back = macros_from_text(saved);
    check(back.problem.empty() && back.skipped == 0, "doc lai file da luu");
    check_eq(back.macros.size(), kMacros.size(), "du so muc");
    for (std::size_t i = 0; i < back.macros.size() && i < kMacros.size(); i++)
      check(back.macros[i].key == kMacros[i].key && back.macros[i].text == kMacros[i].text, "muc " + kMacros[i].key);

    const MacroFile mixed = macros_from_text("DO NOT DELETE THIS LINE*** version=1 ***\nweb:https://da-da.dev\n\nhong\n:trong\na b:c\nvn:cũ\nvn:mới\nx:");
    check_eq(mixed.macros.size(), std::size_t{2}, "bo dong hong, gop dong trung");
    check_eq(mixed.skipped, std::size_t{4}, "dem dong bi bo");
    check_str(mixed.macros.front().text, "https://da-da.dev", "giu dau hai cham trong noi dung");
    check_str(mixed.macros.back().text, "mới", "dong sau thay dong truoc");

    check(!macros_from_text("vn:Vie^.t Nam").problem.empty(), "bao file VIQR");
    check(!macros_from_text("vn:Vi\xD6t").problem.empty(), "bao file khong phai Unicode");
    check(macros_from_text("ok:okay").problem.empty(), "file khong co dong dau");
    check(macros_from_text("").macros.empty(), "file trong");
  }

  void test_random()
  {
    const std::string alphabet = "vnkodch1a/.,( \b\b\nVN";
    std::mt19937 random(7);
    int wrong = 0;
    for (int round = 0; round < 3000; round++)
    {
      FakeField plain(Field::Plain, {}, MacroTable(kMacros));
      FakeField game(Field::Game, {}, MacroTable(kMacros));
      for (int i = 0; i < 50; i++)
      {
        const std::string key(1, alphabet[random() % alphabet.size()]);
        plain.type(key);
        game.type(key);
      }
      wrong += plain.text != game.text;
      wrong += game.lost_keys;
    }
    check_eq(wrong, 0, "phim ngau nhien co go tat");
  }

  void test_lower()
  {
    for (char32_t c : std::u32string(U"ĂÂĐÊÔƠƯÁẾỘỲZ"))
      check(vietime::to_upper_viet(vietime::to_lower_viet(c)) == c && vietime::to_lower_viet(c) != c, "chu thuong");
    for (char32_t c : std::u32string(U"ăđ1/ "))
      check(vietime::to_lower_viet(c) == c, "giu nguyen");
  }
}

void test_macros()
{
  test_lower();
  test_expand();
  test_leave_alone();
  test_english();
  test_file();
  test_random();
}
