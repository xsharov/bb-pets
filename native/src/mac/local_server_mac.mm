#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {

bool RemoteSelected() {
    NSString* path = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/bb/server-target.json"];
    NSData* data = [NSData dataWithContentsOfFile:path];
    id config = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:nil] : nil;
    if (![config isKindOfClass:NSDictionary.class]) return false;
    return [@"connect" isEqual:config[@"target"]] || [@"custom" isEqual:config[@"target"]];
}

bool PortAvailable(uint16_t port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;
    sockaddr_in address{};
    address.sin_len = sizeof(address);
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);
    int reuse = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    bool available = bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0;
    close(fd);
    return available;
}

}

@interface BBPetsLocalServer : NSObject <NSApplicationDelegate>
@property(nonatomic, strong) NSTask* server;
@property(nonatomic, strong) dispatch_source_t desktopExit;
@end

@implementation BBPetsLocalServer
- (void)application:(NSApplication*)app openURLs:(NSArray<NSURL*>*)urls {
    if (self.server || urls.count != 1 || ![urls.firstObject.absoluteString isEqual:@"bb-pets://start-local"]) return;
    NSAppleEventDescriptor* event = NSAppleEventManager.sharedAppleEventManager.currentAppleEvent;
    pid_t pid = [event attributeDescriptorForKeyword:keySenderPIDAttr].int32Value;
    if (pid <= 0) return;
    NSRunningApplication* desktop = [NSRunningApplication runningApplicationWithProcessIdentifier:pid];
    if (!([desktop.bundleIdentifier isEqual:@"dev.bb.desktop"] ||
          [desktop.bundleIdentifier isEqual:@"dev.bb.desktop.nightly"])) return;
    if (!RemoteSelected() || !PortAvailable(38886) || !PortAvailable(47386)) return;
    NSURL* entry = [desktop.bundleURL URLByAppendingPathComponent:@"Contents/Resources/app.asar.unpacked/node_modules/bb-app/dist/bb-app.js"];
    if (!desktop.executableURL || ![entry checkResourceIsReachableAndReturnError:nil]) return;

    NSTask* task = [NSTask new];
    task.executableURL = desktop.executableURL;
    task.arguments = @[entry.path, @"--server-bind-host", @"127.0.0.1"];
    task.currentDirectoryURL = [NSURL fileURLWithPath:NSHomeDirectory()];
    NSMutableDictionary* env = NSProcessInfo.processInfo.environment.mutableCopy;
    env[@"ELECTRON_RUN_AS_NODE"] = @"1";
    env[@"BB_APP_SURFACE"] = @"desktop";
    task.environment = env;
    task.standardInput = NSFileHandle.fileHandleWithNullDevice;
    task.standardOutput = NSFileHandle.fileHandleWithNullDevice;
    task.standardError = NSFileHandle.fileHandleWithNullDevice;
    task.terminationHandler = ^(NSTask*) {
        dispatch_async(dispatch_get_main_queue(), ^{ [NSApp terminate:nil]; });
    };
    self.desktopExit = dispatch_source_create(DISPATCH_SOURCE_TYPE_PROC, pid, DISPATCH_PROC_EXIT, dispatch_get_main_queue());
    if (!self.desktopExit) return;
    dispatch_source_set_event_handler(self.desktopExit, ^{
        if (task.running) [task terminate];
    });
    dispatch_activate(self.desktopExit);
    if ([task launchAndReturnError:nil]) self.server = task;
    else dispatch_source_cancel(self.desktopExit);
}

- (void)applicationWillTerminate:(NSNotification*)notification {
    if (self.server.running) [self.server terminate];
}
@end

int RunLocalServerLauncher() {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    __attribute__((objc_precise_lifetime)) BBPetsLocalServer* launcher = [BBPetsLocalServer new];
    NSApp.delegate = launcher;
    [NSTimer scheduledTimerWithTimeInterval:3 repeats:NO block:^(NSTimer*) {
        if (!launcher.server) [NSApp terminate:nil];
    }];
    [NSApp run];
    return 0;
}
