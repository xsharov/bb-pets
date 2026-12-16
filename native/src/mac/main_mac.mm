#include "app.h"
#include "edition.h"

#import <AppKit/AppKit.h>

#include <csignal>
#include <string_view>

int main(int argc, char* argv[]) {
    @autoreleasepool {
        if (cp::kStandalone ? argc != 1 : (argc != 2 || std::string_view(argv[1]) != "--plugin")) {
            return 2;
        }
        std::signal(SIGPIPE, SIG_IGN);
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        int exitCode = 0;
        {
            cp::App app;
            exitCode = app.Run();
        }
        return exitCode;
    }
}
