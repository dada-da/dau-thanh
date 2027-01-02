// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_MAC_COMPOSER_H
#define VIETIME_MAC_COMPOSER_H

#include <cstddef>
#include <string>

#include "typist.h"

namespace vietime_mac
{
  enum class Style
  {
    Inline,
    Marked,
  };

  struct Output
  {
    std::size_t backspaces = 0;
    std::string insert;
    bool update_marked = false;
    std::string marked;
    bool swallow = false;
  };

  class Composer
  {
  public:
    void configure(const vietime_win::EngineOptions &options) { typist_.configure(options); }
    void set_style(Style style) { style_ = style; }
    Style style() const { return style_; }
    bool composing() const { return !shown_.empty(); }
    const std::string &shown() const { return shown_; }

    Output press(const vietime_win::KeyPress &key);
    Output finish();
    void forget();

  private:
    vietime_win::Typist typist_;
    Style style_ = Style::Inline;
    std::string shown_;
  };
}

#endif
