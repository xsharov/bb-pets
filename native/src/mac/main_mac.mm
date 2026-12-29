#include "app.h"
#include "edition.h"

#import <AppKit/AppKit.h>
#import <CoreServices/CoreServices.h>

#include <csignal>
#include <cstdio>
#include <string_view>

int RunLocalServerLauncher();

int main(int argc, char* argv[]) {
    @autoreleasepool {
        if constexpr (!cp::kStandalone) {
            if (argc == 1) return RunLocalServerLauncher();
        }
        if (cp::kStandalone ? argc != 1 : (argc != 2 || std::string_view(argv[1]) != "--plugin")) {
            return 2;
        }
        std::signal(SIGPIPE, SIG_IGN);
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        if constexpr (!cp::kStandalone) {
            NSURL* bundle = NSBundle.mainBundle.bundleURL;
            NSURL* link = [NSURL URLWithString:@"bb-pets://start-local"];
            const bool registered = LSRegisterURL((__bridge CFURLRef)bundle, true) == noErr &&
                [[NSWorkspace.sharedWorkspace URLForApplicationToOpenURL:link].path isEqual:bundle.path];
            std::puts(registered ? "{\"localLaunch\":true}" : "{\"localLaunch\":false}");
            std::fflush(stdout);
        }
        int exitCode = 0;
        {
            cp::App app;
            exitCode = app.Run();
        }
        return exitCode;
    }
}
