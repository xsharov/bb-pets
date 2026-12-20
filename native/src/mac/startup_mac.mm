#include "startup.h"

#include "edition.h"
#include "mac/mac_util.h"

#import <AppKit/AppKit.h>

namespace cp {

namespace {

NSString* StartupLabel() {
    return kStandalone ? @"io.github.xsharov.codex-pets.login" : @"io.github.xsharov.bb-pets.login";
}

NSString* LoginTarget() {
    if constexpr (kStandalone) return NSBundle.mainBundle.bundlePath;
    for (NSString* identifier in @[@"dev.bb.desktop", @"dev.bb.desktop.nightly"]) {
        NSURL* url = [NSRunningApplication runningApplicationsWithBundleIdentifier:identifier].firstObject.bundleURL;
        if (url) return url.path;
    }
    return nil;
}

NSDictionary* Agent(NSString* target) {
    return @{@"Label": StartupLabel(), @"ProgramArguments": @[@"/usr/bin/open", @"-g", target], @"RunAtLoad": @YES};
}

NSDictionary* ReadAgent(NSString* path) {
    NSDictionary* item = [NSDictionary dictionaryWithContentsOfURL:[NSURL fileURLWithPath:path] error:nullptr];
    return [StartupLabel() isEqual:item[@"Label"]] ? item : nil;
}

}

StartupEntry LoginItem() {
    NSString* folder = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/LaunchAgents"];
    NSString* file = [StartupLabel() stringByAppendingPathExtension:@"plist"];
    return {FromNSString([folder stringByAppendingPathComponent:file]), FromNSString(LoginTarget())};
}

bool StartupEntry::Enabled() const {
    NSDictionary* item = ReadAgent(ToNSString(path));
    return item && (target.empty() || [item isEqualToDictionary:Agent(ToNSString(target))]);
}

bool StartupEntry::SetEnabled(bool enabled) const {
    if (path.empty()) return false;
    NSFileManager* files = NSFileManager.defaultManager;
    NSString* file = ToNSString(path);
    const bool exists = [files fileExistsAtPath:file];
    if (exists && !ReadAgent(file)) return false;
    if (!enabled) return !exists || [files removeItemAtPath:file error:nullptr];
    if (target.empty() || ![files fileExistsAtPath:ToNSString(target)]) return false;
    if (![files createDirectoryAtPath:file.stringByDeletingLastPathComponent
          withIntermediateDirectories:YES attributes:nil error:nullptr]) return false;
    return [Agent(ToNSString(target)) writeToURL:[NSURL fileURLWithPath:file] error:nullptr] && Enabled();
}

}
