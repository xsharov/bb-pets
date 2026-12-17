#include "monitor.h"

#include "edition.h"
#include "json.h"
#include "log.h"
#include "util.h"

#include <algorithm>
#include <utility>
#if defined(_WIN32)
#include <windows.h>
#else
#include <cerrno>
#include <poll.h>
#include <unistd.h>
#endif

namespace cp {

namespace {

SessionStatus Status(std::string_view value) {
    if (value == "running") return SessionStatus::Running;
    if (value == "waiting") return SessionStatus::Waiting;
    if (value == "failed") return SessionStatus::Failed;
    if (value == "review") return SessionStatus::Review;
    return SessionStatus::Idle;
}

std::vector<SessionView> DecodeThreads(const Json& threads) {
    std::vector<SessionView> result;
    result.reserve(threads.size());
    for (const auto& item : threads.items()) {
        SessionView view;
        view.status = Status(item["status"].str());
        view.sessionId = item["id"].str();
        const auto& harness = item["harness"].str();
        if (harness == "codex") {
            if (view.sessionId.size() != 36 || view.sessionId.find_first_not_of("0123456789abcdefABCDEF-") != std::string::npos) continue;
            if (const auto* host = item.find("hostId")) {
                const auto& id = host->str();
                if (id.empty() || id.size() > 512 || std::any_of(id.begin(), id.end(), [](unsigned char c) { return c < 32 || c == 127; })) continue;
                view.hostId = id;
            }
            view.harness = Harness::Codex;
        } else if (!harness.empty() && harness != "bb") {
            continue;
        }
        view.turnKey = item["turnKey"].str();
        view.resumeKey = item["resumeKey"].isString() ? item["resumeKey"].str() : view.turnKey;
        if (view.status == SessionStatus::Idle || view.sessionId.empty() || view.turnKey.empty()) {
            continue;
        }
        view.title = item["title"].str();
        view.activity = item["activity"].str();
        view.updatedAtMs = item["updatedAtMs"].integer();
        result.push_back(std::move(view));
    }
    return result;
}

ReleaseUpdate DecodeUpdate(const Json& value) {
    using Status = ReleaseUpdate::Status;
    const auto& status = value["status"].str();
    if (status == "current") return {Status::Current, {}};
    if (status == "updated") return {Status::Updated, {}};
    if (status == "incompatible") return {Status::Incompatible, {}};
    const auto& version = value["version"].str();
    if (!version.empty() && version.size() <= 23 && version.find_first_not_of("0123456789.") == std::string::npos) {
        if (status == "available") return {Status::Available, version};
        if (status == "download") return {Status::Download, version};
    }
    return {Status::Failed, {}};
}

void Send(const SessionChannel& channel, const Json& message) {
    const std::string line = SerializeJson(message, false) + '\n';
#if defined(_WIN32)
    DWORD written = 0;
    WriteFile(channel.output, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
#else
    size_t sent = 0;
    while (sent < line.size()) {
        const auto written = write(channel.output, line.data() + sent, line.size() - sent);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) break;
        sent += static_cast<size_t>(written);
    }
#endif
}

}

SessionMonitor::~SessionMonitor() {
    Stop();
}

bool SessionMonitor::Start(std::function<void()> changed) {
    if constexpr (kStandalone) {
        if (!channel_.StartCodex()) return false;
    }
#if defined(__APPLE__)
    if (pipe(wake_) != 0) return false;
#endif
    changed_ = std::move(changed);
    reader_ = std::thread([this] { Read(); });
    return true;
}

void SessionMonitor::Stop() {
    if (!reader_.joinable()) return;
    stopping_ = true;
#if defined(_WIN32)
    const HANDLE reader = reader_.native_handle();
    do {
        CancelSynchronousIo(reader);
    } while (WaitForSingleObject(reader, 10) == WAIT_TIMEOUT);
#else
    close(wake_[1]);
#endif
    reader_.join();
#if defined(__APPLE__)
    close(wake_[0]);
#endif
}

void SessionMonitor::Read() {
    std::string buffer;
    char chunk[16384];
    while (!stopping_) {
#if defined(_WIN32)
        DWORD n = 0;
        if (!ReadFile(channel_.input, chunk, sizeof(chunk), &n, nullptr) || n == 0) break;
#else
        pollfd fds[] = {{channel_.input, POLLIN, 0}, {wake_[0], POLLIN, 0}};
        const int ready = poll(fds, 2, -1);
        if (ready < 0 && errno == EINTR) continue;
        if (ready <= 0 || fds[1].revents) break;
        const auto n = read(channel_.input, chunk, sizeof(chunk));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
#endif
        buffer.append(chunk, static_cast<size_t>(n));
        size_t start = 0;
        for (;;) {
            const size_t end = buffer.find('\n', start);
            if (end == std::string::npos) break;
            Receive(std::string_view(buffer).substr(start, end - start));
            start = end + 1;
        }
        buffer.erase(0, start);
        if (buffer.size() > (8u << 20)) break;
    }
    if (!stopping_) {
        {
            std::lock_guard lock(mutex_);
            pending_.closed = true;
        }
        changed_();
    }
}

void SessionMonitor::Receive(std::string_view line) {
    Json message;
    if (!ParseJson(line, message) || !message.isObject()) return;
    const auto& theme = message["theme"].str();
    {
        std::lock_guard lock(mutex_);
        if (message["petUpdate"].isObject()) pending_.release = DecodeUpdate(message["petUpdate"]);
        if (message["threads"].isArray()) pending_.sessions = DecodeThreads(message["threads"]);
        const auto& sources = message["harnesses"];
        if (sources["bb"].isBool() && sources["codex"].isBool()) {
            const Harnesses value{sources["bb"].boolean(), sources["codex"].boolean()};
            if (value.bb || value.codex) pending_.harnesses = value;
        }
        const auto& visible = message["visible"];
        if (visible.isBool()) {
            pending_.visible = visible.boolean();
            pending_.toggleVisibility = false;
        } else if (visible.str() == "toggle") {
            if (pending_.visible) pending_.visible = !*pending_.visible;
            else pending_.toggleVisibility = !pending_.toggleVisibility;
        }
        if (theme == "auto" || theme == "dark" || theme == "light") pending_.theme = Widen(theme);
    }
    changed_();
}

PetUpdate SessionMonitor::TakeUpdate() {
    std::lock_guard lock(mutex_);
    return std::exchange(pending_, {});
}

void SessionMonitor::ShowTitles(bool show) {
    Json message = Json::MakeObject();
    message.set("showTitles", Json::MakeBool(show));
    Send(channel_, message);
}

void SessionMonitor::RequestUpdate(const std::string& target) {
    Json request = Json::MakeObject();
    request.set("action", Json::MakeString(target.empty() ? "check" : "install"));
    request.set("version", Json::MakeString(target.empty() ? CP_VERSION_TEXT : target));
    Json message = Json::MakeObject();
    message.set("petUpdate", std::move(request));
    Send(channel_, message);
}

void SessionMonitor::NewThread() {
    Json message = Json::MakeObject();
    message.set("newThread", Json::MakeBool(true));
    Send(channel_, message);
}

void SessionMonitor::Follow(Harnesses value) {
    Json sources = Json::MakeObject();
    sources.set("bb", Json::MakeBool(value.bb));
    sources.set("codex", Json::MakeBool(value.codex));
    Json message = Json::MakeObject();
    message.set("follow", std::move(sources));
    Send(channel_, message);
}

void SessionMonitor::Open(const std::string& id) {
    Json message = Json::MakeObject();
    message.set("open", Json::MakeString(id));
    Send(channel_, message);
}

void SessionMonitor::Report(bool visible, size_t count, bool sprite) {
    if constexpr (kStandalone) {
        if (LogEnabled()) LogLine("codex notices=" + std::to_string(count) + " sprite=" + (sprite ? "yes" : "no"));
        return;
    }
    Json message = Json::MakeObject();
    message.set("visible", Json::MakeBool(visible));
    message.set("notices", Json::MakeInteger(static_cast<int64_t>(count)));
    message.set("sprite", Json::MakeBool(sprite));
    Send(channel_, message);
}

}
