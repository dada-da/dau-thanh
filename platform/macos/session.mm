// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#import "session.h"

namespace vietime_mac
{
  using vietime_win::KeyKind;
  using vietime_win::KeyPress;

  namespace
  {
    constexpr unsigned short kReturn = 36;
    constexpr unsigned short kTab = 48;
    constexpr unsigned short kDelete = 51;
    constexpr unsigned short kEnter = 76;

    const NSRange kNoRange = {NSNotFound, NSNotFound};

    NSString *to_string(const std::string &text)
    {
      return [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
    }

    KeyPress key_press(NSEvent *event)
    {
      const NSEventModifierFlags shortcut =
          NSEventModifierFlagCommand | NSEventModifierFlagControl | NSEventModifierFlagOption;
      if (event.modifierFlags & shortcut)
        return {KeyKind::Other, 0};

      switch (event.keyCode)
      {
      case kReturn:
      case kEnter:
      case kTab:
        return {KeyKind::Submit, 0};
      case kDelete:
        return {KeyKind::Backspace, 0};
      default:
        break;
      }

      NSString *text = event.characters;
      if (text.length != 1)
        return {KeyKind::Other, 0};

      const unichar c = [text characterAtIndex:0];
      if (c < 0x20 || c > 0x7E)
        return {KeyKind::Other, 0};
      return {KeyKind::Char, c};
    }

    bool needs_marked(id<IMKTextInput> client)
    {
      static NSSet<NSString *> *apps = [NSSet setWithArray:@[
        @"com.apple.Terminal", @"com.googlecode.iterm2", @"net.kovidgoyal.kitty", @"org.alacritty",
        @"com.mitchellh.ghostty", @"com.github.wez.wezterm", @"dev.warp.Warp-Stable"
      ]];
      NSString *app = [client bundleIdentifier];
      return (app != nil && [apps containsObject:app]) || [client selectedRange].location == NSNotFound;
    }

    bool still_there(const std::string &shown, id<IMKTextInput> client)
    {
      NSString *wanted = to_string(shown);
      const NSRange caret = [client selectedRange];
      if (caret.location == NSNotFound || caret.location < wanted.length)
        return false;

      NSAttributedString *text =
          [client attributedSubstringFromRange:NSMakeRange(caret.location - wanted.length, wanted.length)];
      return text == nil || [text.string.precomposedStringWithCanonicalMapping isEqualToString:wanted];
    }
  }

  bool Session::handle(NSEvent *event, id<IMKTextInput> client, const Options &options)
  {
    if (event.type != NSEventTypeKeyDown)
      return false;

    if (composer_.composing() && composer_.style() == Style::Inline && !still_there(composer_.shown(), client))
      composer_.forget();

    if (!composer_.composing())
    {
      composer_.configure(options.engine);
      composer_.set_style(options.always_marked || needs_marked(client) ? Style::Marked : Style::Inline);
    }

    const Output output = composer_.press(key_press(event));
    apply(output, client);
    return output.swallow;
  }

  void Session::finish(id<IMKTextInput> client)
  {
    apply(composer_.finish(), client);
  }

  void Session::apply(const Output &output, id<IMKTextInput> client)
  {
    if (output.update_marked)
    {
      NSString *text = to_string(output.marked);
      NSDictionary *look = @{NSUnderlineStyleAttributeName : @(NSUnderlineStyleSingle)};
      [client setMarkedText:[[NSAttributedString alloc] initWithString:text attributes:look]
             selectionRange:NSMakeRange(text.length, 0)
           replacementRange:kNoRange];
      return;
    }

    if (output.backspaces == 0 && output.insert.empty())
      return;

    NSRange place = kNoRange;
    if (output.backspaces > 0)
    {
      const NSRange caret = [client selectedRange];
      place = NSMakeRange(caret.location - output.backspaces, output.backspaces + caret.length);
    }
    [client insertText:to_string(output.insert) replacementRange:place];
  }
}
