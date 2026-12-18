#include "settings_panel.h"

#include "edition.h"
#include "log.h"
#include "overlay_window.h"

#include <d2d1.h>
#include <dwmapi.h>
#include <dwrite.h>
#include <windowsx.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>

namespace cp {

namespace {

using Microsoft::WRL::ComPtr;
using Kind = PanelRow::Kind;
using D2D1::ColorF;
using D2D1::Point2F;
constexpr auto Box = [](float l, float t, float r, float b) { return D2D1::RectF(l, t, r, b); };

constexpr int kWidth = 504;
constexpr int kBody = 124;
constexpr int kBottom = 22;
constexpr int kTrackLeft = 92;
constexpr int kTrackRight = kWidth - kTrackLeft;
constexpr int kTabWidth = 456 / PanelModel::kPageCount;
constexpr int kClose = -2;
constexpr int kNone = -1;
constexpr int kFirstRow = PanelModel::kPageCount;

bool EnableBlur(HWND window) {
    struct AccentPolicy { int state, flags, color, animation; };
    struct Attribute { int key; void* data; size_t size; };
    using SetAttribute = BOOL(WINAPI*)(HWND, Attribute*);
    static const auto set = reinterpret_cast<SetAttribute>(reinterpret_cast<void*>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetWindowCompositionAttribute")));
    constexpr int kAccentPolicy = 19;
    constexpr int kBlurBehind = 3;
    AccentPolicy policy{kBlurBehind, 0, 0, 0};
    Attribute attribute{kAccentPolicy, &policy, sizeof(policy)};
    if (set && set(window, &attribute)) return true;
    const int backdrop = 3;
    const MARGINS frame{-1, -1, -1, -1};
    return SUCCEEDED(DwmSetWindowAttribute(window, 38, &backdrop, sizeof(backdrop))) &&
           SUCCEEDED(DwmExtendFrameIntoClientArea(window, &frame));
}

bool AllowTransparency() {
    HIGHCONTRASTW contrast{sizeof(HIGHCONTRASTW)};
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
        (contrast.dwFlags & HCF_HIGHCONTRASTON)) return false;
    DWORD enabled = 1;
    DWORD size = sizeof(enabled);
    return RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                        L"EnableTransparency", RRF_RT_REG_DWORD, nullptr, &enabled, &size) != ERROR_SUCCESS || enabled != 0;
}

struct Painter {
    ID2D1RenderTarget* canvas;
    IDWriteFactory* fonts;
    ID2D1SolidColorBrush* ink;

    void Pill(D2D1_RECT_F rect, float radius, ColorF color, float border = 0) {
        ink->SetColor(color);
        auto shape = D2D1::RoundedRect(rect, radius, radius);
        canvas->FillRoundedRectangle(shape, ink);
        if (border > 0) {
            ink->SetColor(ColorF(0xffffff, border));
            canvas->DrawRoundedRectangle(shape, ink, 1);
        }
    }

    void Glow(float x, float y, float radius, ColorF color) {
        const D2D1_GRADIENT_STOP stops[] = {{0, color}, {1, ColorF(color.r, color.g, color.b, 0)}};
        ComPtr<ID2D1GradientStopCollection> gradient;
        ComPtr<ID2D1RadialGradientBrush> brush;
        if (SUCCEEDED(canvas->CreateGradientStopCollection(stops, 2, &gradient)) &&
            SUCCEEDED(canvas->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(Point2F(x, y), Point2F(), radius, radius), gradient.Get(), &brush))) {
            canvas->FillEllipse(D2D1::Ellipse(Point2F(x, y), radius, radius), brush.Get());
        }
    }

    void Label(const std::wstring& label, D2D1_RECT_F rect, float size, ColorF color, bool bold = false, bool center = false, bool wrap = false) {
        ComPtr<IDWriteTextFormat> format;
        if (FAILED(fonts->CreateTextFormat(L"Segoe UI", nullptr, bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"", &format))) return;
        format->SetParagraphAlignment(wrap ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if (center) format->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        if (!wrap) {
            format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            ComPtr<IDWriteInlineObject> ellipsis;
            const DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            if (SUCCEEDED(fonts->CreateEllipsisTrimmingSign(format.Get(), &ellipsis))) format->SetTrimming(&trim, ellipsis.Get());
        }
        ink->SetColor(color);
        canvas->DrawText(label.c_str(), static_cast<UINT32>(label.size()), format.Get(), rect, ink, D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }

    void Draw(const PanelModel& model, int page, int hover, int focus, bool glass) {
        const bool dark = model.dark;
        const ColorF white(0xffffff, 1);
        const ColorF text(dark ? 0xf6faff : 0x12213c, 1);
        const ColorF muted(dark ? 0xd7e2f1 : 0x32425a, 1);
        const ColorF accent(dark ? 0x3998ff : 0x0878ef, 1);
        const ColorF blue(dark ? 0x93d1ff : 0x005bbc, 1);
        const ColorF control(dark ? 0xffffff : 0x365985, dark ? .10f : .09f);
        const auto& current = model.pages[page];
        const float bottom = static_cast<float>(kBody + current.Height());
        canvas->Clear(ColorF(dark ? 0x070e1b : 0xf1f6fc, glass ? (dark ? .56f : .57f) : 1.f));
        Glow(0, 0, 340, ColorF(0xc0eaff, dark ? .09f : .17f));
        Glow(493, 52, 300, ColorF(0xe4ddff, dark ? .06f : .14f));
        Glow(376, bottom + 64, 250, ColorF(0x8bf5e8, .06f));
        auto ring = [&](int id, D2D1_RECT_F rect, float r) {
            if (focus != id) return;
            ink->SetColor(accent);
            canvas->DrawRoundedRectangle(D2D1::RoundedRect(rect, r, r), ink, 2);
        };

        Pill(Box(24, 18, 64, 58), 14, ColorF(0x287ce8, .91f), .55f);
        Glow(33, 25, 30, ColorF(0x79f3ff, .43f));
        ink->SetColor(white);
        for (auto p : {Point2F(34, 36), Point2F(40.5f, 30.5f), Point2F(47.5f, 30.5f), Point2F(54, 36)}) {
            canvas->FillEllipse(D2D1::Ellipse(p, 2.6f, 3.2f), ink);
        }
        canvas->FillEllipse(D2D1::Ellipse(Point2F(44, 43), 7.7f, 6), ink);
        Label(model.title, Box(76, 11, 419, 43), 21, text, true);
        Label(kAppName, Box(77, 40, 419, 60), 12, muted);
        Pill(Box(448, 21, 480, 53), 16, hover == kClose ? control : ColorF(0xffffff, dark ? .11f : .48f), .28f);
        ink->SetColor(text);
        canvas->DrawLine(Point2F(459, 32), Point2F(469, 42), ink, 1.6f);
        canvas->DrawLine(Point2F(469, 32), Point2F(459, 42), ink, 1.6f);

        Pill(Box(20, 72, 484, 112), 20, ColorF(0x142946, dark ? .35f : .1f), .22f);
        for (int i = 0; i < kFirstRow; ++i) {
            float x = 24.f + i * kTabWidth;
            const auto tab = Box(x, 76, x + kTabWidth, 108);
            if (i == page) {
                Pill(Box(x, 78, x + kTabWidth, 110), 16, ColorF(0x04152c, .1f));
                Pill(tab, 16, ColorF(dark ? 0x576986 : 0xffffff, .65f), dark ? .38f : .8f);
            } else if (hover == i) Pill(tab, 16, ColorF(0xffffff, .17f));
            Label(model.pages[i].label, tab, 14, i == page ? text : muted, true, true);
            ring(i, tab, 16);
        }

        Pill(Box(20, kBody, 484, bottom), 22, ColorF(dark ? 0x0d1523 : 0xffffff, dark ? .26f : .27f), dark ? .24f : .65f);
        float y = kBody;
        int id = kFirstRow;
        for (const auto& row : current.rows) {
            float end = y + row.Height();
            const auto hit = Box(25, y + 4, 479, end - 4);
            if (row.enabled && hover == id) Pill(hit, 17, ColorF(dark ? 0xffffff : 0x2981f5, .065f));
            ring(id, hit, 17);
            if (id > kFirstRow) {
                ink->SetColor(ColorF(dark ? 0xffffff : 0x1e416d, .12f));
                canvas->DrawLine(Point2F(38, y), Point2F(466, y), ink, 1);
            }
            const float edge = row.kind == Kind::Choice ? 264.f : 400.f;
            Label(row.title, Box(38, y + 8, edge, y + 30), 15, text, true);
            Label(row.description, Box(38, y + 29, edge, y + 64), 12.5f, muted, false, false, true);
            if (row.kind == Kind::Toggle) {
                const float knob = row.checked ? 453.f : 433.f;
                const ColorF on(0x087dfa, row.enabled ? 1.f : .43f);
                Pill(Box(420, y + 21, 466, y + 47), 13, row.checked ? on : ColorF(0x8493a9, .65f), .24f);
                Pill(Box(knob - 10, y + 25, knob + 10, y + 45), 10, ColorF(0x0b2548, .25f));
                Pill(Box(knob - 10, y + 24, knob + 10, y + 44), 10, white);
            } else if (row.kind == Kind::Choice) {
                Pill(Box(276, y + 17, 466, y + 51), 17, control, .22f);
                std::wstring value = row.choices.empty() ? L"—" : row.choices.front().label;
                for (const auto& choice : row.choices) if (choice.selected) value = choice.label;
                Label(value, Box(289, y + 17, 435, y + 51), 13, text, true);
                ink->SetColor(muted);
                canvas->DrawLine(Point2F(443, y + 32), Point2F(448, y + 37), ink, 1.6f);
                canvas->DrawLine(Point2F(448, y + 37), Point2F(453, y + 32), ink, 1.6f);
            } else if (row.kind == Kind::Action) {
                Pill(Box(432, y + 17, 466, y + 51), 17, control, .26f);
                Label(row.enabled ? L"→" : L"…", Box(432, y + 15, 466, y + 51), 19, blue, true, true);
            } else {
                Pill(Box(403, y + 12, 466, y + 42), 15, ColorF(0x278fff, .15f), .25f);
                Label(std::to_wstring(row.percent) + L"%", Box(403, y + 12, 466, y + 42), 14, blue, true, true);
                const float pos = kTrackLeft + (row.percent - row.minimum) *
                    float(kTrackRight - kTrackLeft) / (metrics::kMaxScale - row.minimum);
                Label(std::to_wstring(row.minimum) + L"%", Box(38, y + 58, 76, y + 86), 12, muted, true);
                Label(L"200%", Box(432, y + 58, 475, y + 86), 12, muted, true);
                Pill(Box(kTrackLeft, y + 69, kTrackRight, y + 75), 3, ColorF(0x7f91ae, .36f));
                if (pos > kTrackLeft) Pill(Box(kTrackLeft, y + 69, pos, y + 75), 3, accent);
                Pill(Box(pos - 12, y + 61, pos + 12, y + 86), 12, ColorF(0x122654, .15f));
                Pill(Box(pos - 11, y + 61, pos + 11, y + 83), 11, white, .9f);
                Pill(Box(pos - 5, y + 67, pos + 5, y + 77), 5, accent);
            }
            ++id;
            y = end;
        }
    }
};

}

struct SettingsPanel::State {
    HWND window = nullptr;
    Command command;
    Scale scale;
    PanelModel model{};
    int page = 0;
    int hover = kNone;
    int focus = kNone;
    int pressed = kNone;
    bool sliding = false;
    bool glass = false;
    float zoom = 1;
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> fonts;
    ComPtr<ID2D1DCRenderTarget> target;
    ComPtr<ID2D1SolidColorBrush> brush;

    State(Command onCommand, Scale onScale) : command(std::move(onCommand)), scale(std::move(onScale)) {}

    const PanelPage& Current() const { return model.pages[page]; }
    int Count() const { return kFirstRow + static_cast<int>(Current().rows.size()); }
    const PanelRow& Row(int id) const { return Current().rows[id - kFirstRow]; }
    int Px(int dip) const { return static_cast<int>(std::lround(zoom * dip)); }

    void Resize(PointI origin, const DisplayInfo& display) {
        const auto& work = display.work;
        const int height = kBody + Current().Height() + kBottom;
        zoom = std::min({display.scale, work.Width() / float(kWidth), work.Height() / float(height)});
        int x = std::clamp(origin.x, work.left, work.right - Px(kWidth));
        int y = std::clamp(origin.y, work.top, work.bottom - Px(height));
        SetWindowPos(window, HWND_TOPMOST, x, y, Px(kWidth), Px(height), SWP_NOACTIVATE);
        InvalidateRect(window, nullptr, FALSE);
    }

    void Layout() {
        RECT bounds{};
        GetWindowRect(window, &bounds);
        PointI center{(bounds.left + bounds.right) / 2, (bounds.top + bounds.bottom) / 2};
        Resize({bounds.left, bounds.top}, DisplayFromPoint(center));
    }

    void Theme() {
        BOOL dark = model.dark;
        DwmSetWindowAttribute(window, 20, &dark, sizeof(dark));
        const int rounded = 2;
        DwmSetWindowAttribute(window, 33, &rounded, sizeof(rounded));
        glass = AllowTransparency() && EnableBlur(window);
    }

    void Paint(HDC dc) {
        RECT client{};
        GetClientRect(window, &client);
        if (!target) {
            const auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
            if (FAILED(factory->CreateDCRenderTarget(&props, &target)) ||
                FAILED(target->CreateSolidColorBrush(ColorF(0xffffff, 1), &brush))) {
                target.Reset();
                return;
            }
        }
        if (FAILED(target->BindDC(dc, &client))) return;
        target->SetDpi(96 * zoom, 96 * zoom);
        target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        target->BeginDraw();
        Painter{target.Get(), fonts.Get(), brush.Get()}.Draw(model, page, hover, focus, glass);
        if (FAILED(target->EndDraw())) {
            brush.Reset();
            target.Reset();
            InvalidateRect(window, nullptr, FALSE);
        }
    }

    int Top(int id) const {
        int y = kBody;
        for (int i = kFirstRow; i < id; ++i) y += Row(i).Height();
        return y;
    }

    int Hit(int x, int y) const {
        if (y >= 16 && y <= 56 && x >= 444 && x <= 484) return kClose;
        if (x < 24 || x >= 480) return kNone;
        if (y >= 72 && y < 112) return (x - 24) / kTabWidth;
        if (y < kBody) return kNone;
        for (int id = kFirstRow; id < Count(); ++id) {
            if (y < Top(id + 1)) return Row(id).enabled ? id : kNone;
        }
        return kNone;
    }

    void SetScale(int id, int value) {
        auto& row = model.pages[page].rows[id - kFirstRow];
        value = std::clamp(value, row.minimum, metrics::kMaxScale);
        if (value == row.percent) return;
        row.percent = value;
        scale(row.command, value);
        InvalidateRect(window, nullptr, FALSE);
    }

    void Slide(int x) {
        if (pressed < kFirstRow || pressed >= Count() || Row(pressed).kind != Kind::Scale) return;
        const int minimum = Row(pressed).minimum;
        const float fraction = (x - kTrackLeft) / float(kTrackRight - kTrackLeft);
        SetScale(pressed, minimum + static_cast<int>(std::lround(fraction * (metrics::kMaxScale - minimum))));
    }

    void Activate(int id) {
        if (id == kClose) {
            ShowWindow(window, SW_HIDE);
        } else if (id >= 0 && id < kFirstRow) {
            page = id;
            Layout();
        } else if (id >= kFirstRow && id < Count() && Row(id).enabled) {
            const auto& row = Row(id);
            if (row.kind == Kind::Choice) {
                HMENU menu = CreatePopupMenu();
                for (const auto& choice : row.choices) {
                    auto name = choice.MenuLabel();
                    for (size_t pos = 0; (pos = name.find(L'&', pos)) != name.npos; pos += 2) name.insert(pos, L"&");
                    AppendMenuW(menu, MF_STRING | (choice.selected ? MF_CHECKED : 0), choice.command, name.c_str());
                }
                POINT origin{Px(276), Px(Top(id) + 52)};
                ClientToScreen(window, &origin);
                const auto chosen = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_NONOTIFY, origin.x, origin.y, window, nullptr);
                DestroyMenu(menu);
                if (chosen && IsWindowVisible(window)) command(chosen);
            } else if (row.kind != Kind::Scale) {
                command(row.command);
            }
        }
    }

    void Key(WPARAM key) {
        if (key == VK_ESCAPE) {
            ShowWindow(window, SW_HIDE);
        } else if (key == VK_TAB) {
            const int direction = GetKeyState(VK_SHIFT) < 0 ? -1 : 1;
            if (focus < 0) focus = direction > 0 ? -1 : 0;
            do {
                focus = (focus + direction + Count()) % Count();
            } while (focus >= kFirstRow && !Row(focus).enabled);
        } else if (focus >= kFirstRow && Row(focus).kind == Kind::Scale) {
            if (key == VK_LEFT || key == VK_DOWN) SetScale(focus, Row(focus).percent - 1);
            if (key == VK_RIGHT || key == VK_UP) SetScale(focus, Row(focus).percent + 1);
            if (key == VK_HOME) SetScale(focus, Row(focus).minimum);
            if (key == VK_END) SetScale(focus, metrics::kMaxScale);
        } else if (key == VK_SPACE || key == VK_RETURN) {
            Activate(focus);
        } else if (focus < kFirstRow && (key == VK_LEFT || key == VK_RIGHT)) {
            focus = (page + (key == VK_LEFT ? kFirstRow - 1 : 1)) % kFirstRow;
            Activate(focus);
        }
        InvalidateRect(window, nullptr, FALSE);
    }

    LRESULT Handle(UINT msg, WPARAM w, LPARAM l) {
        switch (msg) {
        case WM_SETTINGCHANGE:
            Theme();
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(window, &ps);
            Paint(dc);
            EndPaint(window, &ps);
            return 0;
        }
        case WM_PRINTCLIENT: Paint(reinterpret_cast<HDC>(w)); return 0;
        case WM_DPICHANGED: {
            const RECT& rect = *reinterpret_cast<RECT*>(l);
            Resize({rect.left, rect.top}, DisplayFromPoint({(rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2}));
            return 0;
        }
        case WM_KEYDOWN: Key(w); return 0;
        case WM_CLOSE: ShowWindow(window, SW_HIDE); return 0;
        case WM_MOUSELEAVE:
            hover = kNone;
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        case WM_CAPTURECHANGED:
            sliding = false;
            pressed = kNone;
            return 0;
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP: {
            const int x = static_cast<int>(GET_X_LPARAM(l) / zoom);
            const int y = static_cast<int>(GET_Y_LPARAM(l) / zoom);
            const int id = Hit(x, y);
            if (msg == WM_MOUSEMOVE) {
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, window, 0};
                TrackMouseEvent(&track);
                if (sliding) Slide(x);
                if (hover != id) {
                    hover = id;
                    InvalidateRect(window, nullptr, FALSE);
                }
                if (id != kNone) SetCursor(LoadCursorW(nullptr, IDC_HAND));
            } else if (msg == WM_LBUTTONDOWN) {
                focus = kNone;
                InvalidateRect(window, nullptr, FALSE);
                if (id == kNone && y < 72) {
                    SendMessageW(window, WM_NCLBUTTONDOWN, HTCAPTION, GetMessagePos());
                } else if (id != kNone) {
                    pressed = id;
                    SetCapture(window);
                    sliding = id >= kFirstRow && Row(id).kind == Kind::Scale && y >= Top(id) + 49;
                    if (sliding) Slide(x);
                }
            } else if (GetCapture() == window) {
                const bool activate = !sliding && pressed == id;
                if (sliding) Slide(x);
                ReleaseCapture();
                if (activate) Activate(id);
            }
            return 0;
        }
        }
        return DefWindowProcW(window, msg, w, l);
    }

    static LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
        auto self = reinterpret_cast<State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (msg == WM_NCCREATE) {
            self = static_cast<State*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            self->window = hwnd;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        return self ? self->Handle(msg, w, l) : DefWindowProcW(hwnd, msg, w, l);
    }

    bool Create(PointI screen) {
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, factory.ReleaseAndGetAddressOf())) ||
            FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                reinterpret_cast<IUnknown**>(fonts.ReleaseAndGetAddressOf())))) return false;
        WNDCLASSW cls{};
        cls.lpfnWndProc = Proc;
        cls.hInstance = GetModuleHandleW(nullptr);
        cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        cls.lpszClassName = L"BBPetsSettings";
        RegisterClassW(&cls);
        return CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, cls.lpszClassName, model.title.c_str(),
            WS_POPUP, screen.x, screen.y, 1, 1, nullptr, nullptr, cls.hInstance, this) != nullptr;
    }
};

SettingsPanel::SettingsPanel(Command command, Scale scale) : state_(std::make_unique<State>(std::move(command), std::move(scale))) {}

SettingsPanel::~SettingsPanel() {
    if (state_->window) DestroyWindow(state_->window);
}

bool SettingsPanel::IsOpen() const {
    return state_->window && IsWindowVisible(state_->window);
}

void SettingsPanel::Close() {
    if (IsOpen()) ShowWindow(state_->window, SW_HIDE);
}

void SettingsPanel::Show(PointI screen, PanelModel model) {
    auto& s = *state_;
    if (!IsOpen()) {
        s.page = 0;
        s.focus = s.hover = kNone;
        s.model = std::move(model);
        if (!s.window && !s.Create(screen)) {
            LogLine("could not create settings window " + std::to_string(GetLastError()));
            return;
        }
        SetWindowTextW(s.window, s.model.title.c_str());
        s.Theme();
        const auto display = DisplayFromPoint(screen);
        const int width = static_cast<int>(display.scale * kWidth);
        const int gap = static_cast<int>(display.scale * 72);
        int x = screen.x + gap + width <= display.work.right ? screen.x + gap : screen.x - width - gap;
        s.Resize({x, screen.y - static_cast<int>(display.scale * 140)}, display);
        ShowWindow(s.window, SW_SHOW);
    } else {
        Update(std::move(model));
    }
    SetForegroundWindow(s.window);
}

void SettingsPanel::Update(PanelModel model) {
    auto& s = *state_;
    const bool themeChanged = model.dark != s.model.dark;
    s.model = std::move(model);
    if (s.focus >= s.Count()) s.focus = kNone;
    if (themeChanged) s.Theme();
    SetWindowTextW(s.window, s.model.title.c_str());
    s.Layout();
}

}
