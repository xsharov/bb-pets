#pragma once

#include <cstdint>
#include <string>

namespace cp {

enum class SessionStatus : uint8_t { Idle, Running, Waiting, Failed, Review };

struct SessionView {
    std::string sessionId;
    std::string title;
    SessionStatus status = SessionStatus::Idle;
    std::string activity;
    std::string turnKey;
    std::string resumeKey;
    int64_t updatedAtMs = 0;
    bool operator==(const SessionView&) const = default;
};

}
