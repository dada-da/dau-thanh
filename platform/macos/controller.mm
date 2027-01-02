// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#import "controller.h"

#include <memory>

#import "session.h"

namespace
{
  NSString *const kVni = @"vni";
  NSString *const kModernTone = @"modern_tone";
  NSString *const kAutoRestore = @"auto_restore";
  NSString *const kStandaloneW = @"standalone_w";
  NSString *const kAlwaysMarked = @"always_marked";

  vietime_mac::Options saved_options()
  {
    NSUserDefaults *saved = NSUserDefaults.standardUserDefaults;
    vietime_mac::Options options;
    options.engine.vni = [saved boolForKey:kVni];
    options.engine.modern_tone = [saved boolForKey:kModernTone];
    options.engine.auto_restore = [saved boolForKey:kAutoRestore];
    options.engine.standalone_w = [saved boolForKey:kStandaloneW];
    options.always_marked = [saved boolForKey:kAlwaysMarked];
    return options;
  }

  void flip(NSString *key)
  {
    NSUserDefaults *saved = NSUserDefaults.standardUserDefaults;
    [saved setBool:![saved boolForKey:key] forKey:key];
  }
}

@implementation DauThanhController
{
  vietime_mac::Session _session;
}

+ (void)initialize
{
  if (self == [DauThanhController class])
    [NSUserDefaults.standardUserDefaults registerDefaults:@{kAutoRestore : @YES}];
}

- (BOOL)handleEvent:(NSEvent *)event client:(id)sender
{
  return _session.handle(event, sender, saved_options());
}

- (void)commitComposition:(id)sender
{
  _session.finish(sender);
}

- (void)deactivateServer:(id)sender
{
  _session.finish(sender);
  [super deactivateServer:sender];
}

- (NSMenu *)menu
{
  NSUserDefaults *saved = NSUserDefaults.standardUserDefaults;
  NSMenu *menu = [[NSMenu alloc] init];
  const auto add = [&](NSString *title, SEL action, bool on)
  {
    NSMenuItem *item = [menu addItemWithTitle:title action:action keyEquivalent:@""];
    item.target = self;
    item.state = on ? NSControlStateValueOn : NSControlStateValueOff;
  };

  add(@"Telex", @selector(chooseTelex:), ![saved boolForKey:kVni]);
  add(@"VNI", @selector(chooseVni:), [saved boolForKey:kVni]);
  [menu addItem:[NSMenuItem separatorItem]];
  add(@"Đặt dấu kiểu mới (oà, uý)", @selector(flipModernTone:), [saved boolForKey:kModernTone]);
  add(@"Khôi phục phím với từ sai", @selector(flipAutoRestore:), [saved boolForKey:kAutoRestore]);
  add(@"Gõ w thành ư", @selector(flipStandaloneW:), [saved boolForKey:kStandaloneW]);
  add(@"Gạch chân chữ đang gõ", @selector(flipAlwaysMarked:), [saved boolForKey:kAlwaysMarked]);
  return menu;
}

- (void)chooseTelex:(id)sender
{
  [NSUserDefaults.standardUserDefaults setBool:NO forKey:kVni];
}

- (void)chooseVni:(id)sender
{
  [NSUserDefaults.standardUserDefaults setBool:YES forKey:kVni];
}

- (void)flipModernTone:(id)sender
{
  flip(kModernTone);
}

- (void)flipAutoRestore:(id)sender
{
  flip(kAutoRestore);
}

- (void)flipStandaloneW:(id)sender
{
  flip(kStandaloneW);
}

- (void)flipAlwaysMarked:(id)sender
{
  flip(kAlwaysMarked);
}

@end
