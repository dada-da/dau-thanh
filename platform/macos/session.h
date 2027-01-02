// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef VIETIME_MAC_SESSION_H
#define VIETIME_MAC_SESSION_H

#import <Cocoa/Cocoa.h>
#import <InputMethodKit/InputMethodKit.h>

#include "composer.h"

namespace vietime_mac
{
  struct Options
  {
    vietime_win::EngineOptions engine;
    bool always_marked = false;
  };

  class Session
  {
  public:
    bool handle(NSEvent *event, id<IMKTextInput> client, const Options &options);
    void finish(id<IMKTextInput> client);

  private:
    void apply(const Output &output, id<IMKTextInput> client);

    Composer composer_;
  };
}

#endif
