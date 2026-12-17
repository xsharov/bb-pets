#pragma once

#include "geometry.h"
#include "overlay_metrics.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace cp {

struct PanelChoice {
    uint32_t command;
    std::wstring label;
    bool selected;
    std::wstring path = {};

    std::wstring MenuLabel() const { return path.empty() ? label : label + L"    " + path; }
};

struct PanelRow {
    enum class Kind { Toggle, Choice, Scale, Action };

    Kind kind;
    std::wstring title;
    std::wstring description;
    uint32_t command = 0;
    bool checked = false;
    bool enabled = true;
    std::vector<PanelChoice> choices = {};

    int Height() const { return kind == Kind::Scale ? 100 : 68; }
};

struct PanelPage {
    std::wstring label;
    std::vector<PanelRow> rows;

    int Height() const {
        int height = 0;
        for (const auto& row : rows) height += row.Height();
        return height;
    }
};

struct PanelModel {
    std::wstring title;
    bool dark;
    int scale;
    std::array<PanelPage, 3> pages;
};

class SettingsPanel {
public:
    using Command = std::function<void(uint32_t)>;
    using Scale = std::function<void(int)>;

    SettingsPanel(Command command, Scale scale);
    ~SettingsPanel();
    bool IsOpen() const;
    void Show(PointI screen, PanelModel model);
    void Update(PanelModel model);
    void Close();

private:
    struct State;
    std::unique_ptr<State> state_;
};

}
