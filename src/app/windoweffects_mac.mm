// Frosted glass on macOS: the system's own blur, in a view behind RB-Term's.
// Part of RB-Term (MIT), https://github.com/Edx-X11/-RB-Term
#include "windoweffects.h"

#include <QWidget>
#include <QWindow>

#import <AppKit/AppKit.h>

@interface RBTermGlass : NSVisualEffectView
@end
@implementation RBTermGlass
@end

namespace rbterm::WindowEffects {

void apply(QWidget *window, bool blur, bool dark)
{
    if (!window || !window->windowHandle()) return;
    NSView *view = reinterpret_cast<NSView *>(window->winId());
    NSWindow *w = view.window;
    if (!w) return;
    // the title bar follows RB-Term's own theme, which can differ from the system's
    w.appearance = [NSAppearance appearanceNamed:dark ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
    NSView *frame = view.superview;
    if (!frame) return;
    RBTermGlass *glass = nil;
    for (NSView *v in frame.subviews)
        if ([v isKindOfClass:[RBTermGlass class]]) glass = static_cast<RBTermGlass *>(v);
    if (!blur) {
        [glass removeFromSuperview];
        return;
    }
    if (!glass) {
        glass = [[RBTermGlass alloc] initWithFrame:view.frame];
        glass.material = NSVisualEffectMaterialUnderWindowBackground;
        glass.blendingMode = NSVisualEffectBlendingModeBehindWindow;
        glass.state = NSVisualEffectStateActive;
        glass.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        [frame addSubview:glass positioned:NSWindowBelow relativeTo:view];
        [glass release];
    }
    // macOS can leave the title where it was before the window had its size, on top of the buttons: lay it out again
    dispatch_async(dispatch_get_main_queue(), ^{
        NSString *title = [w.title copy];
        w.title = @"";
        w.title = title;
        [title release];
        frame.needsLayout = YES;
    });
}

} // namespace rbterm::WindowEffects
