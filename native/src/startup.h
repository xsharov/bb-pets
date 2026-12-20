#pragma once

#include <string>

namespace cp {

struct StartupEntry {
    std::wstring path;
    std::wstring target;

    bool Enabled() const;
    bool SetEnabled(bool enabled) const;
};

StartupEntry LoginItem();

}
