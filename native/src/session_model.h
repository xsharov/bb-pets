#pragma once

#include <cstdint>
#include <string>

namespace cp {

enum class SessionStatus : uint8_t { Idle, Running, Waiting, Failed, Review };
enum class Harness : uint8_t { None, BB, Codex };

struct Harnesses {
    bool bb = true;
    bool codex = false;
    constexpr bool Multiple() const { return bb && codex; }
    bool operator==(const Harnesses&) const = default;
};

inline const wchar_t* HarnessName(Harness harness) {
    return harness == Harness::Codex ? L"Codex" : L"BB";
}

struct SessionView {
    std::string sessionId;
    Harness harness = Harness::BB;
    std::string title;
    SessionStatus status = SessionStatus::Idle;
    std::string activity;
    std::string turnKey;
    std::string resumeKey;
    int64_t updatedAtMs = 0;
    std::string Key() const { return harness == Harness::Codex ? "codex:" + sessionId : sessionId; }
    bool operator==(const SessionView&) const = default;
};

}
