#include "mac/app_activation.h"

#include <cstdlib>

@interface ActivationTest : NSObject <NSApplicationDelegate, NSWindowDelegate>
@property(nonatomic, strong) NSWindow* window;
@property(nonatomic, strong) NSURL* link;
@property(nonatomic) BOOL reopened;
@property(nonatomic) BOOL restored;
@property(nonatomic) BOOL receivedLink;
@end

@implementation ActivationTest

- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    self.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, 320, 180)
                                             styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskMiniaturizable
                                               backing:NSBackingStoreBuffered
                                                 defer:NO];
    self.window.delegate = self;
    [self.window makeKeyAndOrderFront:nil];
    dispatch_async(dispatch_get_main_queue(), ^{
        [self.window miniaturize:nil];
    });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        NSLog(@"Timed out: minimized=%d reopened=%d restored=%d link=%d", self.window.miniaturized, self.reopened, self.restored, self.receivedLink);
        std::exit(1);
    });
}

- (void)windowDidMiniaturize:(NSNotification*)notification {
    dispatch_async(dispatch_get_main_queue(), ^{
        if (!self.window.miniaturized) std::exit(1);
        if (self.link != nil) {
            if (!cp::OpenAppLink(self.link)) std::exit(1);
        } else {
            cp::ReopenApplication([NSRunningApplication currentApplication]);
        }
    });
}

- (BOOL)applicationShouldHandleReopen:(NSApplication*)sender hasVisibleWindows:(BOOL)visible {
    self.reopened = YES;
    return visible;
}

- (void)checkResult {
    if (!self.reopened || !self.restored || (self.link != nil && !self.receivedLink)) return;
    NSLog(@"Restored a minimized window via %@", self.link ?: NSBundle.mainBundle.bundleURL);
    std::exit(0);
}

- (void)windowDidDeminiaturize:(NSNotification*)notification {
    self.restored = YES;
    [self checkResult];
}

- (void)application:(NSApplication*)sender openURLs:(NSArray<NSURL*>*)urls {
    if (self.receivedLink || urls.count != 1 || ![urls.firstObject isEqual:self.link]) std::exit(1);
    self.receivedLink = YES;
    [self checkResult];
}

@end

int main(int argc, char* argv[]) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        __attribute__((objc_precise_lifetime)) ActivationTest* test = [ActivationTest new];
        if (argc > 1) test.link = [NSURL URLWithString:@"bb-pets-test://threads/123"];
        NSApp.delegate = test;
        [NSApp run];
    }
    return 1;
}
