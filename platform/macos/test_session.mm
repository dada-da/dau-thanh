// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#import "controller.h"
#import "session.h"

#include <cstdio>

@interface FakeClient : NSObject
@property(strong) NSMutableString *text;
@property(copy) NSString *marked;
@property(copy) NSString *app;
@property NSRange caret;
@property BOOL hidesText;
@end

@implementation FakeClient
- (instancetype)init
{
  if ((self = [super init]))
  {
    _text = [NSMutableString string];
    _marked = @"";
    _app = @"com.apple.TextEdit";
  }
  return self;
}
- (NSString *)bundleIdentifier
{
  return self.app;
}
- (NSRange)selectedRange
{
  return self.caret;
}
- (NSAttributedString *)attributedSubstringFromRange:(NSRange)range
{
  return self.hidesText ? nil : [[NSAttributedString alloc] initWithString:[self.text substringWithRange:range]];
}
- (void)insertText:(id)string replacementRange:(NSRange)range
{
  const NSRange place = range.location == NSNotFound ? self.caret : range;
  [self.text replaceCharactersInRange:place withString:string];
  self.caret = NSMakeRange(place.location + [string length], 0);
  self.marked = @"";
}
- (void)setMarkedText:(id)string selectionRange:(NSRange)selection replacementRange:(NSRange)range
{
  self.marked = [string string];
}
@end

namespace
{
  int g_failures = 0;

  void check(NSString *got, NSString *want, const char *name)
  {
    if ([got isEqualToString:want])
      return;
    g_failures++;
    std::printf("FAIL %s: want [%s] got [%s]\n", name, want.UTF8String, got.UTF8String);
  }

  NSEvent *key_event(NSString *text, unsigned short code, NSEventModifierFlags flags = 0)
  {
    return [NSEvent keyEventWithType:NSEventTypeKeyDown
                            location:NSZeroPoint
                       modifierFlags:flags
                           timestamp:0
                        windowNumber:0
                             context:nil
                          characters:text
         charactersIgnoringModifiers:text
                           isARepeat:NO
                             keyCode:code];
  }

  void type(vietime_mac::Session &session, FakeClient *client, NSString *keys,
            const vietime_mac::Options &options = {})
  {
    for (NSUInteger i = 0; i < keys.length; i++)
    {
      NSString *key = [keys substringWithRange:NSMakeRange(i, 1)];
      const unichar c = [key characterAtIndex:0];
      const unsigned short code = c == '\b' ? 51 : c == '\r' ? 36 : 0;
      if (session.handle(key_event(key, code), (id)client, options))
        continue;
      if (c == '\b')
      {
        const NSUInteger end = client.caret.location;
        if (end > 0)
          [client insertText:@"" replacementRange:NSMakeRange(end - 1, 1)];
      }
      else
        [client insertText:key replacementRange:NSMakeRange(NSNotFound, NSNotFound)];
    }
  }
}

int main()
{
  @autoreleasepool
  {
    {
      vietime_mac::Session session;
      FakeClient *client = [[FakeClient alloc] init];
      type(session, client, @"Tieengs Vieetj data \r");
      check(client.text, @"Tiếng Việt data \r", "thay tai cho");
    }
    {
      vietime_mac::Session session;
      FakeClient *client = [[FakeClient alloc] init];
      client.app = @"com.apple.Terminal";
      type(session, client, @"tieengs");
      check(client.text, @"", "terminal, chua chot");
      check(client.marked, @"tiếng", "terminal, gach chan");
      session.finish((id)client);
      check(client.text, @"tiếng", "terminal, mat focus");
    }
    {
      vietime_mac::Session session;
      FakeClient *client = [[FakeClient alloc] init];
      type(session, client, @"vie");
      client.caret = NSMakeRange(0, 0);
      type(session, client, @"e");
      check(client.text, @"evie", "con tro bi doi cho");
    }
    {
      vietime_mac::Session session;
      FakeClient *client = [[FakeClient alloc] init];
      type(session, client, @"go");
      [client.text setString:@"gogle.com"];
      client.caret = NSMakeRange(2, 7);
      type(session, client, @"o");
      check(client.text, @"gô", "o co goi y");
    }
    {
      vietime_mac::Session session;
      FakeClient *client = [[FakeClient alloc] init];
      client.hidesText = YES;
      type(session, client, @"dduowcj\b\b");
      check(client.text, @"đự", "ung dung khong cho doc chu");
    }
    {
      vietime_mac::Session session;
      FakeClient *client = [[FakeClient alloc] init];
      type(session, client, @"a");
      const bool taken = session.handle(key_event(@"a", 0, NSEventModifierFlagCommand), (id)client, {});
      check(taken ? @"nuot" : @"nhuong", @"nhuong", "phim tat");
      type(session, client, @"a");
      check(client.text, @"aa", "phim tat thi bat dau chu moi");
    }
    {
      vietime_mac::Session session;
      FakeClient *client = [[FakeClient alloc] init];
      vietime_mac::Options options;
      options.engine.vni = true;
      options.always_marked = true;
      type(session, client, @"vie65t ", options);
      check(client.text, @"việt ", "VNI gach chan");
    }
    check(NSStringFromClass([DauThanhController superclass]), @"IMKInputController", "lop dieu khien");

    std::printf(g_failures == 0 ? "TAT CA PASS\n" : "CO LOI\n");
    return g_failures == 0 ? 0 : 1;
  }
}
