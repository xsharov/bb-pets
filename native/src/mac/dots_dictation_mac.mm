#include "dots_dictation.h"

#include "log.h"
#include "mac/mac_util.h"

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>

namespace cp {

namespace {

id Attribute(id element, CFStringRef key) {
    if (!element) return nil;
    CFTypeRef value = nullptr;
    AXUIElementCopyAttributeValue((__bridge AXUIElementRef)element, key, &value);
    return CFBridgingRelease(value);
}

bool HasClass(id element, NSString* name) {
    id classes = Attribute(element, CFSTR("AXDOMClassList"));
    return [classes isKindOfClass:NSArray.class] && [classes containsObject:name];
}

id DotsFooter(pid_t pid) {
    id app = CFBridgingRelease(AXUIElementCreateApplication(pid));
    AXUIElementSetMessagingTimeout((__bridge AXUIElementRef)app, 0.3f);
    id node = Attribute(app, kAXFocusedUIElementAttribute);
    NSString* role = Attribute(node, kAXRoleAttribute);
    if (![role isEqualToString:NSAccessibilityTextAreaRole] && ![role isEqualToString:NSAccessibilityTextFieldRole]) return nil;
    id footer = nil;
    for (int i = 0; i < 20 && node; ++i) {
        if (HasClass(node, @"conversation-footer")) footer = node;
        if (footer && HasClass(node, @"messaging-root") && HasClass(node, @"messaging-embedded")) return footer;
        node = Attribute(node, kAXParentAttribute);
    }
    return nil;
}

bool IsStartButton(id element) {
    if (![Attribute(element, kAXRoleAttribute) isEqual:NSAccessibilityButtonRole] ||
        ![Attribute(element, kAXEnabledAttribute) boolValue]) return false;
    NSString* label = Attribute(element, kAXDescriptionAttribute) ?: Attribute(element, kAXTitleAttribute);
    return [label isKindOfClass:NSString.class] && IsDictateButton(FromNSString(label));
}

id StartButton(id element, int& remaining) {
    if (--remaining < 0) return nil;
    if (IsStartButton(element)) return element;
    for (id child in Attribute(element, kAXChildrenAttribute)) {
        if (remaining <= 0) break;
        id button = StartButton(child, remaining);
        if (button) return button;
    }
    return nil;
}

}

void DotsDictation::Run() {
    @autoreleasepool {
        if (!AXIsProcessTrusted()) return;
        NSWorkspace* workspace = NSWorkspace.sharedWorkspace;
        NSURL* handler = [workspace URLForApplicationToOpenURL:[NSURL URLWithString:@"codex://dots"]];
        pid_t target = 0;
        while (Pending()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
            NSRunningApplication* front = workspace.frontmostApplication;
            if (target && front.processIdentifier != target) return;
            if (![front.bundleURL isEqual:handler]) continue;
            target = front.processIdentifier;
            id footer = DotsFooter(target);
            if (!footer) continue;
            int remaining = 100;
            id button = StartButton(footer, remaining);
            if (button && IsStartButton(button) && Pending() && workspace.frontmostApplication.processIdentifier == target) {
                AXError result = AXUIElementPerformAction((__bridge AXUIElementRef)button, kAXPressAction);
                LogLine(result == kAXErrorSuccess ? "Dots dictation requested" : "Dots dictation unavailable");
            }
            return;
        }
    }
}

}
