#include "settings_panel.h"

#include "edition.h"
#include "mac/mac_util.h"
#include "overlay_window.h"

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include <algorithm>
#include <cmath>

namespace {

using cp::ToNSString;
using Kind = cp::PanelRow::Kind;
constexpr int kWidth = 504;
constexpr int kBody = 124;

NSTextField* Label(NSView* parent, NSString* text, NSRect frame, CGFloat size, bool secondary = false) {
    auto* label = [NSTextField labelWithString:text];
    label.font = [NSFont systemFontOfSize:size weight:secondary ? NSFontWeightRegular : NSFontWeightSemibold];
    label.textColor = secondary ? [NSColor.labelColor colorWithAlphaComponent:.83] : NSColor.labelColor;
    label.frame = frame;
    if (secondary) {
        label.lineBreakMode = NSLineBreakByWordWrapping;
        label.maximumNumberOfLines = 2;
    }
    [parent addSubview:label];
    return label;
}

void Round(NSView* view, CGFloat radius, CGFloat opacity) {
    view.wantsLayer = YES;
    view.layer.cornerRadius = radius;
    view.layer.cornerCurve = kCACornerCurveContinuous;
    view.layer.masksToBounds = YES;
    view.layer.borderWidth = 1;
    view.layer.borderColor = [NSColor colorWithWhite:1 alpha:opacity].CGColor;
}

NSView* PanelSurface(NSPanel* panel, NSRect frame, bool dark) {
    auto* content = [[NSView alloc] initWithFrame:frame];
    content.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    content.wantsLayer = YES;
    const bool reduced = NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency;
    if (reduced) {
        Round(content, 26, dark ? .24 : .75);
        content.layer.backgroundColor = [NSColor colorWithWhite:dark ? .13 : .94 alpha:1].CGColor;
        panel.contentView = content;
        return content;
    }
#if __has_include(<AppKit/NSGlassEffectView.h>)
    if (@available(macOS 26.0, *)) {
        auto* glass = [[NSGlassEffectView alloc] initWithFrame:frame];
        glass.style = NSGlassEffectViewStyleClear;
        glass.cornerRadius = 26;
        Round(content, 26, 0);
        content.layer.backgroundColor = [NSColor colorWithWhite:dark ? .035 : 1 alpha:dark ? .54 : .50].CGColor;
        glass.contentView = content;
        panel.contentView = glass;
        return content;
    }
#endif
    auto* blur = [[NSVisualEffectView alloc] initWithFrame:frame];
    blur.blendingMode = NSVisualEffectBlendingModeBehindWindow;
    blur.material = NSVisualEffectMaterialSidebar;
    blur.state = NSVisualEffectStateActive;
    Round(blur, 26, dark ? .28 : .70);
    if (dark) content.layer.backgroundColor = [NSColor colorWithWhite:0 alpha:.12].CGColor;
    [blur addSubview:content];
    panel.contentView = blur;
    return content;
}

}

@interface CPPetSettingsPanel : NSPanel {
@public
    cp::SettingsPanel::Command command;
    cp::SettingsPanel::Scale scale;
    cp::PanelModel model;
    int page;
}
- (void)renderAt:(cp::PointI)origin;
- (void)refresh;
@end

@implementation CPPetSettingsPanel

- (BOOL)canBecomeKeyWindow { return YES; }

- (void)cancelOperation:(id)sender {
    [self orderOut:nil];
}

- (void)chooseTab:(NSSegmentedControl*)sender {
    if (sender.selectedSegment < 0) return;
    page = static_cast<int>(sender.selectedSegment);
    [self refresh];
}

- (void)chooseItem:(NSPopUpButton*)sender {
    command(static_cast<uint32_t>(sender.selectedItem.tag));
}

- (void)performSetting:(NSControl*)sender {
    command(static_cast<uint32_t>(sender.tag));
}

- (void)resizeItem:(NSSlider*)sender {
    const int value = static_cast<int>(std::lround(sender.doubleValue));
    auto& rows = model.pages[page].rows;
    for (auto& row : rows) {
        if (row.command != sender.tag || row.kind != Kind::Scale) continue;
        if (row.percent == value) return;
        row.percent = value;
        NSTextField* percent = (NSTextField*)[sender.superview viewWithTag:-sender.tag];
        percent.stringValue = ToNSString(std::to_wstring(value) + L"%");
        scale(row.command, value);
        return;
    }
}

- (void)refresh {
    const auto rect = cp::FromCocoaRect(self.frame);
    const cp::PointI origin{rect.left, rect.top};
    [self renderAt:origin];
}

- (void)renderAt:(cp::PointI)origin {
    const auto& current = model.pages[page];
    const int height = kBody + current.Height() + 22;
    const auto work = cp::DisplayFromPoint(origin).work;
    const int x = std::clamp(origin.x, work.left, std::max(work.left, work.right - kWidth));
    const int y = std::clamp(origin.y, work.top, std::max(work.top, work.bottom - height));
    const cp::RectI bounds{x, y, x + kWidth, y + height};
    [self setFrame:cp::ToCocoaRect(bounds) display:NO];
    self.appearance = [NSAppearance appearanceNamed:model.dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
    self.title = ToNSString(model.title);
    auto* glass = PanelSurface(self, NSMakeRect(0, 0, kWidth, height), model.dark);

    NSImage* paw = [NSImage imageWithSystemSymbolName:@"pawprint.fill" accessibilityDescription:nil];
    NSImageView* badge = [NSImageView imageViewWithImage:paw];
    badge.frame = NSMakeRect(24, height - 58, 40, 40);
    badge.symbolConfiguration = [NSImageSymbolConfiguration configurationWithPointSize:26 weight:NSFontWeightRegular];
    badge.contentTintColor = NSColor.whiteColor;
    Round(badge, 14, .45);
    badge.layer.backgroundColor = NSColor.systemBlueColor.CGColor;
    [glass addSubview:badge];
    Label(glass, self.title, NSMakeRect(76, height - 42, 320, 27), 21);
    Label(glass, ToNSString(cp::kAppName), NSMakeRect(77, height - 60, 320, 18), 12, true);
    auto* close = [NSButton buttonWithImage:[NSImage imageWithSystemSymbolName:@"xmark.circle.fill" accessibilityDescription:nil]
                                     target:self action:@selector(cancelOperation:)];
    close.accessibilityLabel = [NSWindow standardWindowButton:NSWindowCloseButton forStyleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable].accessibilityLabel;
    close.bordered = NO;
    close.frame = NSMakeRect(445, height - 55, 36, 36);
    close.imageScaling = NSImageScaleProportionallyUpOrDown;
    [glass addSubview:close];

    auto* labels = [NSMutableArray<NSString*> array];
    for (const auto& tab : model.pages) [labels addObject:ToNSString(tab.label)];
    auto* tabs = [NSSegmentedControl segmentedControlWithLabels:labels
                                                trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(chooseTab:)];
    tabs.controlSize = NSControlSizeLarge;
    tabs.frame = NSMakeRect(20, height - 110, 464, 36);
    tabs.selectedSegment = page;
    tabs.segmentDistribution = NSSegmentDistributionFillEqually;
    [glass addSubview:tabs];
    auto* card = [[NSView alloc] initWithFrame:NSMakeRect(20, 22, 464, current.Height())];
    Round(card, 22, model.dark ? .20 : .55);
    card.layer.backgroundColor = [NSColor colorWithWhite:model.dark ? .04 : 1 alpha:.26].CGColor;
    [glass addSubview:card];
    int top = current.Height();
    for (const auto& row : current.rows) {
        if (top < current.Height()) {
            auto* line = [[NSBox alloc] initWithFrame:NSMakeRect(18, top, 428, 1)];
            line.boxType = NSBoxSeparator;
            [card addSubview:line];
        }
        const int width = row.kind == Kind::Choice ? 226 : 362;
        Label(card, ToNSString(row.title), NSMakeRect(18, top - 30, width, 20), 14);
        Label(card, ToNSString(row.description), NSMakeRect(18, top - 64, width, 34), 12, true);
        NSControl* control = nil;
        if (row.kind == Kind::Toggle) {
            auto* toggle = [[NSSwitch alloc] initWithFrame:NSMakeRect(394, top - 48, 48, 28)];
            toggle.state = row.checked ? NSControlStateValueOn : NSControlStateValueOff;
            toggle.target = self;
            toggle.action = @selector(performSetting:);
            control = toggle;
        } else if (row.kind == Kind::Choice) {
            auto* popup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(256, top - 49, 190, 30) pullsDown:NO];
            popup.target = self;
            popup.action = @selector(chooseItem:);
            for (const auto& choice : row.choices) {
                auto* item = [[NSMenuItem alloc] initWithTitle:ToNSString(choice.MenuLabel()) action:nil keyEquivalent:@""];
                item.tag = choice.command;
                [popup.menu addItem:item];
                if (choice.selected) [popup selectItem:item];
            }
            control = popup;
        } else if (row.kind == Kind::Scale) {
            auto* percent = Label(card, ToNSString(std::to_wstring(row.percent) + L"%"), NSMakeRect(380, top - 43, 66, 24), 15);
            percent.tag = -static_cast<NSInteger>(row.command);
            percent.alignment = NSTextAlignmentCenter;
            percent.textColor = NSColor.systemBlueColor;
            Label(card, ToNSString(std::to_wstring(row.minimum) + L"%"), NSMakeRect(18, top - 81, 40, 18), 12, true);
            Label(card, @"200%", NSMakeRect(412, top - 81, 46, 18), 12, true);
            auto* slider = [NSSlider sliderWithValue:row.percent minValue:row.minimum maxValue:cp::metrics::kMaxScale
                                            target:self action:@selector(resizeItem:)];
            slider.frame = NSMakeRect(63, top - 85, 338, 26);
            slider.continuous = YES;
            control = slider;
        } else {
            auto* button = [NSButton buttonWithImage:[NSImage imageWithSystemSymbolName:@"arrow.right" accessibilityDescription:nil]
                                              target:self action:@selector(performSetting:)];
            button.frame = NSMakeRect(400, top - 51, 46, 34);
            control = button;
        }
        control.tag = row.command;
        control.enabled = row.enabled;
        control.accessibilityLabel = ToNSString(row.title);
        control.accessibilityHelp = ToNSString(row.description);
        [card addSubview:control];
        top -= row.Height();
    }
    [self invalidateShadow];
}

@end

namespace cp {

struct SettingsPanel::State {
    CPPetSettingsPanel* window = nil;
};

SettingsPanel::SettingsPanel(Command command, Scale scale) : state_(std::make_unique<State>()) {
    auto* window = [[CPPetSettingsPanel alloc] initWithContentRect:NSMakeRect(0, 0, kWidth, 400)
        styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:YES];
    window.releasedWhenClosed = NO;
    window.opaque = NO;
    window.backgroundColor = NSColor.clearColor;
    window.hasShadow = YES;
    window.movableByWindowBackground = YES;
    window.hidesOnDeactivate = NO;
    window.level = NSStatusWindowLevel;
    window->command = std::move(command);
    window->scale = std::move(scale);
    state_->window = window;
}

SettingsPanel::~SettingsPanel() {
    [state_->window close];
}

bool SettingsPanel::IsOpen() const {
    return state_->window.visible;
}

void SettingsPanel::Close() {
    [state_->window orderOut:nil];
}

void SettingsPanel::Show(PointI screen, PanelModel model) {
    auto* window = state_->window;
    if (!IsOpen()) {
        window->page = 0;
        window->model = std::move(model);
        const auto work = DisplayFromPoint(screen).work;
        const int x = screen.x + 72 + kWidth <= work.right ? screen.x + 72 : screen.x - kWidth - 72;
        const PointI origin{std::max(work.left, x), std::max(work.top, screen.y - 140)};
        [window renderAt:origin];
    } else {
        Update(std::move(model));
    }
    [window makeKeyAndOrderFront:nil];
}

void SettingsPanel::Update(PanelModel model) {
    auto* window = state_->window;
    window->model = std::move(model);
    [window refresh];
}

}
