#include "channel.h"

#include "mac/mac_util.h"
#include "util.h"

#import <Foundation/Foundation.h>

#include <cerrno>
#include <csignal>
#include <crt_externs.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

namespace cp {

std::wstring CodexResources() {
    return FromNSString(NSBundle.mainBundle.resourcePath);
}

SessionChannel::SessionChannel() = default;

SessionChannel::~SessionChannel() {
    if (process_ <= 0) return;
    close(output);
    close(input);
    for (int attempt = 0; attempt < 100; ++attempt) {
        const auto result = waitpid(process_, nullptr, WNOHANG);
        if (result > 0 || (result < 0 && errno != EINTR)) return;
        usleep(20000);
    }
    kill(process_, SIGKILL);
    while (waitpid(process_, nullptr, 0) < 0 && errno == EINTR) {}
}

bool SessionChannel::StartCodex() {
    const auto resources = CodexResources();
    const auto executable = JoinPath(FromNSString(NSBundle.mainBundle.bundlePath), L"Contents/Helpers/node");
    const auto script = JoinPath(resources, L"service/standalone.ts");
    if (!FileExists(executable) || !FileExists(script)) return false;
    int requests[2], responses[2];
    if (pipe(requests) != 0) return false;
    if (pipe(responses) != 0) {
        close(requests[0]);
        close(requests[1]);
        return false;
    }
    auto node = Narrow(executable);
    auto main = Narrow(script);
    char quiet[] = "--no-warnings";
    char* args[] = {node.data(), quiet, main.data(), nullptr};
    posix_spawn_file_actions_t actions;
    bool started = false;
    if (posix_spawn_file_actions_init(&actions) == 0) {
        started = posix_spawn_file_actions_adddup2(&actions, requests[0], STDIN_FILENO) == 0 &&
                  posix_spawn_file_actions_adddup2(&actions, responses[1], STDOUT_FILENO) == 0 &&
                  posix_spawn_file_actions_addclose(&actions, requests[1]) == 0 &&
                  posix_spawn_file_actions_addclose(&actions, responses[0]) == 0 &&
                  posix_spawn_file_actions_addclose(&actions, requests[0]) == 0 &&
                  posix_spawn_file_actions_addclose(&actions, responses[1]) == 0 &&
                  posix_spawn(&process_, node.c_str(), &actions, nullptr, args, *_NSGetEnviron()) == 0;
        posix_spawn_file_actions_destroy(&actions);
    }
    close(requests[0]);
    close(responses[1]);
    if (!started) {
        process_ = -1;
        close(requests[1]);
        close(responses[0]);
        return false;
    }
    input = responses[0];
    output = requests[1];
    return true;
}

}
