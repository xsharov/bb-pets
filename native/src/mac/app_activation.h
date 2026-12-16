#pragma once

#import <AppKit/AppKit.h>

namespace cp {

inline void ReopenApplication(NSRunningApplication* app) {
    if (app.terminated) return;
    [app unhide];
    NSURL* bundle = app.bundleURL;
    if (bundle == nil || ![[NSWorkspace sharedWorkspace] openURL:bundle]) {
        [app activateWithOptions:NSApplicationActivateAllWindows];
    }
}

inline bool OpenAppLink(NSURL* url) {
    if (url == nil) return false;
    NSWorkspace* workspace = [NSWorkspace sharedWorkspace];
    NSString* handlerPath = [workspace URLForApplicationToOpenURL:url].path;
    if (handlerPath != nil) {
        for (NSRunningApplication* app in workspace.runningApplications) {
            if ([app.bundleURL.path isEqualToString:handlerPath]) {
                ReopenApplication(app);
                break;
            }
        }
    }
    return [workspace openURL:url];
}

}
