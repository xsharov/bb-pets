#pragma once

#include "channel.h"
#include "session_model.h"

#include <atomic>
#include <functional>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>
#include <vector>

namespace cp {

struct PetUpdate {
    std::optional<std::vector<SessionView>> sessions;
    std::optional<Harnesses> harnesses;
    std::optional<bool> visible;
    bool toggleVisibility = false;
    std::optional<std::wstring> theme;
    bool closed = false;
};

class SessionMonitor {
public:
    ~SessionMonitor();
    bool Start(std::function<void()> changed);
    void ShowTitles(bool show);
    void Stop();
    PetUpdate TakeUpdate();
    void NewThread();
    void Follow(Harnesses value);
    void Open(const std::string& id);
    void Report(bool visible, size_t count, bool sprite);

private:
    void Read();
    void Receive(std::string_view line);

    SessionChannel channel_;
    std::function<void()> changed_;
    std::mutex mutex_;
    PetUpdate pending_;
    std::atomic<bool> stopping_{false};
    std::thread reader_;
#if defined(__APPLE__)
    int wake_[2] = {-1, -1};
#endif
};

}
