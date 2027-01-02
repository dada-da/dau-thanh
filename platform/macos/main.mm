// SPDX-FileCopyrightText: 2026 Cao Duc Anh <anhcd.151635@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#import <Carbon/Carbon.h>
#import <Cocoa/Cocoa.h>
#import <InputMethodKit/InputMethodKit.h>

#include <cstdio>
#include <cstring>

namespace
{
  int enable_input_source()
  {
    NSBundle *bundle = NSBundle.mainBundle;
    if (TISRegisterInputSource((__bridge CFURLRef)bundle.bundleURL) != noErr)
    {
      std::fprintf(stderr, "Không đăng ký được bộ gõ.\n");
      return 1;
    }

    NSDictionary *filter = @{(__bridge NSString *)kTISPropertyBundleID : bundle.bundleIdentifier};
    NSArray *sources = CFBridgingRelease(TISCreateInputSourceList((__bridge CFDictionaryRef)filter, true));
    for (id source in sources)
      TISEnableInputSource((__bridge TISInputSourceRef)source);

    std::printf("Tìm thấy %lu bộ gõ Dấu Thanh.\n", static_cast<unsigned long>(sources.count));
    return sources.count > 0 ? 0 : 1;
  }
}

int main(int argc, char **argv)
{
  @autoreleasepool
  {
    if (argc > 1 && std::strcmp(argv[1], "--enable") == 0)
      return enable_input_source();

    NSBundle *bundle = NSBundle.mainBundle;
    NSString *name = [bundle objectForInfoDictionaryKey:@"InputMethodConnectionName"];
    IMKServer *server = [[IMKServer alloc] initWithName:name bundleIdentifier:bundle.bundleIdentifier];
    if (server == nil)
      return 1;

    [NSApplication.sharedApplication run];
    return 0;
  }
}
