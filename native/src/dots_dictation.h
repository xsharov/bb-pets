#pragma once

#include <atomic>
#include <chrono>
#include <string_view>
#include <thread>

namespace cp {

inline bool IsDictateButton(std::wstring_view name) {
    return name == L"Dictate" || name == L"Start dictation" || name == L"Диктовать" ||
           name == L"Начать диктовку" || name == L"Надиктовать";
}

inline bool HasClassToken(std::wstring_view classes, std::wstring_view token) {
    while (!classes.empty()) {
        const auto end = classes.find(L' ');
        if (classes.substr(0, end) == token) return true;
        if (end == classes.npos) break;
        classes.remove_prefix(end + 1);
    }
    return false;
}

class DotsDictation {
public:
    ~DotsDictation() {
        Cancel();
        if (worker_.joinable()) worker_.join();
    }

    void Start() {
        if (running_) return;
        if (worker_.joinable()) worker_.join();
        cancelled_ = false;
        running_ = true;
        deadline_ = Clock::now() + std::chrono::seconds(5);
        worker_ = std::thread([this] {
            Run();
            running_ = false;
        });
    }

    void Cancel() { cancelled_ = true; }

private:
    using Clock = std::chrono::steady_clock;
    bool Pending() const { return !cancelled_ && Clock::now() < deadline_; }
    void Run();

    Clock::time_point deadline_;
    std::atomic<bool> cancelled_{false};
    std::atomic<bool> running_{false};
    std::thread worker_;
};

}
