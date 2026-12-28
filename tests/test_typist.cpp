// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <random>
#include <string>

#include "check.h"
#include "diff_apply.h"
#include "typist.h"

using namespace vietime_win;

namespace
{
  std::string pop_char(const std::string &text)
  {
    return text.substr(0, text.size() - vietime_hook::utf8_suffix(text, 1, nullptr).size());
  }

  class FakeField
  {
  public:
    explicit FakeField(Field kind, EngineOptions options = {}) : kind_(kind)
    {
      typist.configure(options);
    }

    void insert(const std::string &piece)
    {
      text += piece;
      suggestion = kind_ == Field::Suggesting ? "goi y" : "";
    }

    void backspace()
    {
      if (!suggestion.empty())
        suggestion.clear();
      else
        text = pop_char(text);
    }

    void apply(const Edit &edit)
    {
      std::size_t backspaces = edit.backspaces;
      if (edit.clear_suggestion)
      {
        suggestion.clear();
        text += "\xE2\x80\xAF";
        backspaces++;
      }
      for (std::size_t i = 0; i < backspaces; i++)
        backspace();
      if (!edit.insert.empty())
        insert(edit.insert);
    }

    void native(char key)
    {
      physical++;
      if (key == '\b')
        backspace();
      else
        insert(std::string(1, key));
    }

    void press(char key)
    {
      KeyPress press;
      press.kind = key == '\b'   ? KeyKind::Backspace
                   : key == '\n' ? KeyKind::Submit
                                 : KeyKind::Char;
      press.codepoint = static_cast<unsigned char>(key);

      const Reaction reaction = typist.press(press, kind_);
      if (kind_ == Field::Game && reaction.swallow && !reaction.key_before_edit && !reaction.key_after_edit)
        lost_keys++;
      if (reaction.key_before_edit)
        native(key);
      apply(reaction.edit);
      if (!reaction.swallow || reaction.key_after_edit)
        native(key);
    }

    void type(const std::string &keys)
    {
      for (char key : keys)
        press(key);
    }

    Typist typist;
    std::string text;
    std::string suggestion;
    int physical = 0;
    int lost_keys = 0;

  private:
    Field kind_;
  };

  const Field kFields[] = {Field::Plain, Field::Suggesting, Field::Game};

  void types_to(const std::string &keys, const std::string &want, EngineOptions options = {})
  {
    for (Field kind : kFields)
    {
      FakeField field(kind, options);
      field.type(keys);
      check_str(field.text, want, "go " + keys + " o " + std::to_string(static_cast<int>(kind)));
    }
  }

  void test_plain_keys_pass_through()
  {
    FakeField field(Field::Plain);
    field.type("trong khi anh con ");
    check_eq(field.physical, 18, "phim chi them chinh no thi di thang");
  }

  void test_forget_keeps_text()
  {
    FakeField field(Field::Plain);
    field.type("vieet");
    KeyPress other;
    check(!field.typist.press(other, Field::Plain).swallow, "phim khac di thang");
    check(!field.typist.composing(), "phim khac ket thuc chu");
    field.type("j");
    check_str(field.text, "viêtj", "sang cho khac thi khong sua chu cu");

    field.type(" ddi");
    field.typist.forget();
    field.text = "o khac ";
    field.type("vieetj\b");
    check_str(field.text, "o khac việ", "doi cua so khong lap chu");
  }

  void test_random_keys()
  {
    const std::string alphabet = "aeiouydwsfrxjbcghklmnpqtv12356789 \b\b\n";
    for (int vni = 0; vni < 2; vni++)
    {
      for (int restore = 0; restore < 2; restore++)
      {
        EngineOptions options;
        options.vni = vni == 1;
        options.auto_restore = restore == 1;
        std::mt19937 random(static_cast<unsigned>(vni * 2 + restore + 1));
        int wrong = 0;
        for (int round = 0; round < 400; round++)
        {
          std::string keys;
          for (int i = 0; i < 60; i++)
            keys += alphabet[random() % alphabet.size()];

          FakeField plain(Field::Plain, options);
          FakeField suggesting(Field::Suggesting, options);
          FakeField game(Field::Game, options);
          vietime_ctx *ctx = vietime_create();
          vietime_set_method(ctx, options.vni ? VIETIME_METHOD_VNI : VIETIME_METHOD_TELEX);
          vietime_set_auto_restore(ctx, options.auto_restore);
          std::string want;

          for (char key : keys)
          {
            plain.type(std::string(1, key));
            suggesting.type(std::string(1, key));
            game.type(std::string(1, key));

            const VietimeKeyResult r = key == '\b' ? vietime_backspace(ctx)
                                                   : vietime_process_key(ctx, static_cast<unsigned char>(key));
            for (std::size_t i = 0; i < r.backspace_count; i++)
              want = pop_char(want);
            want.append(r.text, r.text_length);
            if (!r.key_consumed)
              want = key == '\b' ? pop_char(want) : want + key;
            if (key == '\b' && want != plain.text)
              wrong++;
            suggesting.suggestion.clear();
          }
          wrong += plain.text != want;
          wrong += suggesting.text != want;
          wrong += game.text != want;
          wrong += game.lost_keys;
          vietime_destroy(ctx);
        }
        check_eq(wrong, 0, "phim ngau nhien khop voi engine");
      }
    }
  }
}

void test_typist()
{
  types_to("tieengs vieetj ", "tiếng việt ");
  types_to("dduowcj khong ", "được khong ");
  types_to("data code window ", "data code window ");
  types_to("data\n", "data\n");
  types_to("cux", "cũ");
  types_to("vieetj\b\bn", "vịn");
  types_to("nhw ", "như ", {false, true, true, false});
  types_to("hoaf", "hoà", {false, true, false, true});
  types_to("tie6ng1 vie6t5 ", "tiếng việt ", {true, true, false, false});
  types_to(std::string(40, 'b'), std::string(40, 'b'));
  test_plain_keys_pass_through();
  test_forget_keeps_text();
  test_random_keys();
}
