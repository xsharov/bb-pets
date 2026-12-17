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

inline std::string CodexThreadRoute(const std::string& id, const std::string& hostId) {
    std::string route = "threads/" + id;
    if (hostId.empty()) return route;
    route += "?hostId=";
    constexpr char hex[] = "0123456789ABCDEF";
    for (const unsigned char c : hostId) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') {
            route += static_cast<char>(c);
        } else {
            route += '%';
            route += hex[c >> 4];
            route += hex[c & 15];
        }
    }
    return route;
}

struct SessionView {
    std::string sessionId;
    std::string hostId;
    Harness harness = Harness::BB;
    std::string title;
    SessionStatus status = SessionStatus::Idle;
    std::string activity;
    std::string turnKey;
    std::string resumeKey;
    int64_t updatedAtMs = 0;
    std::string Key() const {
        if (harness != Harness::Codex) return sessionId;
        return hostId.empty() ? "codex:" + sessionId : "codex:" + sessionId + ":" + hostId;
    }
    bool operator==(const SessionView&) const = default;
};

}
