#pragma once

#include <string>

namespace cp {

std::wstring CodexResources();

class SessionChannel {
public:
    SessionChannel();
    ~SessionChannel();
    SessionChannel(const SessionChannel&) = delete;
    SessionChannel& operator=(const SessionChannel&) = delete;
    bool StartCodex();

#if defined(_WIN32)
    void* input;
    void* output;

private:
    void* process_ = nullptr;
#else
    int input = 0;
    int output = 1;

private:
    int process_ = -1;
#endif
};

}
