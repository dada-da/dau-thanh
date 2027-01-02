// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "key_processor.h"

using namespace vietime;

namespace
{
  using Cases = std::vector<std::pair<std::string, std::string>>;

  std::string type_word(const std::string &keys, InputMethod method, bool auto_restore = true, bool standalone_w = false)
  {
    KeyProcessor kp;
    kp.set_method(method);
    kp.set_auto_restore(auto_restore);
    kp.set_standalone_w(standalone_w);

    for (char c : keys)
    {
      if (c == '<')
        kp.backspace();
      else
        kp.handle_key(c);
    }

    return kp.handle_key(' ').commit_text;
  }

  std::string show_word(const std::string &keys, InputMethod method)
  {
    KeyProcessor kp;
    kp.set_method(method);
    for (char c : keys)
      c == '<' ? static_cast<void>(kp.backspace()) : static_cast<void>(kp.handle_key(c));
    return kp.preedit();
  }

  void check_shown(const Cases &cases, InputMethod method)
  {
    for (const auto &[keys, want] : cases)
      check_str(show_word(keys, method), want, "dang go " + keys);
  }

  void check_words(const Cases &cases, InputMethod method)
  {
    for (const auto &[keys, want] : cases)
      check_str(type_word(keys, method), want + " ", keys);
  }
}

void test_restore()
{
  check_shown({{"Background", "Background"}, {"Backgr", "Backgr"}, {"browser", "browser"}, {"class", "class"},
               {"their", "their"}, {"framework", "framework"}, {"windows", "windows"},
               {"vieejtk<", "việt"}, {"vieejtk", "việtk"}, {"nghieengx", "nghiễng"}, {"thuongwf", "thường"},
               {"khuyeens", "khuyến"}, {"quoocs", "quốc"}, {"gieengs", "giếng"},
               {"giwx", "giữ"}, {"gixw", "giữ"}, {"Giwx", "Giữ"}, {"giwax", "giữa"}, {"giwowngf", "giường"},
               {"giww", "giw"}, {"giwx<", "gĩ"}, {"giuwx<", "gĩ"}, {"ddangwj", "đặng"}, {"nhwng", "nhưng"}, {"trwowngf", "trường"}, {"ngwowif", "người"},
               {"ddwowcj", "được"}, {"thwowng", "thương"}, {"chwa", "chưa"}, {"khwr", "khử"}, {"phwowng", "phương"},
               {"nhww", "nhw"}, {"w", "w"}, {"tw", "tw"}, {"swim", "swim"}, {"two", "two"}, {"ddawks", "đắk"}},
              METHOD_TELEX);
  check_shown({{"vie65t", "việt"}, {"thuong72", "thường"}, {"win10", "win10"}, {"class1", "class1"}}, METHOD_VNI);

  check_words({{"web", "web"}, {"Web", "Web"}, {"WEB", "WEB"}, {"data", "data"},
               {"with", "with"}, {"window", "window"}, {"windows", "windows"},
               {"text", "text"}, {"user", "user"}, {"show", "show"}, {"free", "free"},
               {"green", "green"}, {"book", "book"}, {"answer", "answer"},
               {"twitter", "twitter"}, {"two", "two"}, {"please", "please"},
               {"www", "www"}, {"google", "google"}, {"server", "server"},
               {"browser", "browser"}, {"pass", "pas"}, {"passs", "pass"}, {"sever", "sever"}, {"case", "case"}, {"theses", "theses"}, {"mana", "mân"}},
              METHOD_TELEX);

  check_words({{"ddc", "đc"}, {"ddt", "đt"}, {"soos1", "số1"}, {"dduowcj", "được"},
               {"dduowc", "đươc"}, {"ddawks", "đắk"}, {"Lawsk", "Lắk"}, {"Kroong", "Krông"},
               {"Ploong", "Plông"}, {"booong", "boong"}, {"tuyps", "tuýp"}, {"huow", "huơ"},
               {"nguowif", "người"}, {"tienges", "tiếng"}, {"vietej", "việt"},
               {"uwmf", "ừm"}, {"hoong", "hông"}, {"nguyeenx", "nguyễn"},
               {"dduwocj", "được"}, {"thuwongf", "thường"}, {"nguwoif", "người"}, {"huwou", "hươu"},
               {"giowf", "giờ"}, {"quoocs", "quốc"}, {"toansb<g<", "toán"}},
              METHOD_TELEX);

  check_words({{"nam2024", "nam2024"}, {"covid19", "covid19"}, {"Nam2026", "Nam2026"},
               {"toan2", "toàn"}, {"to12", "tò"}, {"na20", "na"}, {"d9uoc75", "được"},
               {"tie61ng", "tiếng"}, {"nam2024<<<<", "nam"}},
              METHOD_VNI);

  const Cases standalone_w = {{"w", "ư"}, {"ww", "w"}, {"nhw", "như"}, {"ddwngs", "đứng"}, {"dwowcj", "dược"},
                              {"web", "web"}, {"wweb", "web"}, {"window", "window"}, {"W", "Ư"}};

  for (const auto &[keys, want] : standalone_w)
    check_str(type_word(keys, METHOD_TELEX, true, true), want + " ", keys + " w bat");

  check_str(type_word("data", METHOD_TELEX, false), "dât ", "data, tat khoi phuc");

  const Cases without_restore = {{"amnesia", "amnesia"}, {"Amnesia", "Amnesia"}, {"camera", "camera"}, {"video", "video"},
                                 {"zajo", "zạo"}, {"zoo", "zô"}, {"tieengs", "tiếng"}, {"quoocs", "quốc"},
                                 {"giuwowngf", "giường"}, {"nguoiwf", "người"}, {"khuyur", "khuỷu"}, {"mana", "mân"}};

  for (const auto &[keys, want] : without_restore)
    check_str(type_word(keys, METHOD_TELEX, false), want + " ", keys + " tat khoi phuc");

  check_str(type_word("amne1", METHOD_VNI, false), "amne1 ", "amne1 vni tat khoi phuc");
}
