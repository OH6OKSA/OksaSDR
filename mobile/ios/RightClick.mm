#include "RightClick.h"

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>

#include <utility>

static std::function<bool(double, double)> s_wants;
static std::function<void(double, double)> s_clicked;

@interface OksaRightClick : NSObject <UIGestureRecognizerDelegate>
@property (nonatomic) CGPoint at;
- (void)clicked:(UITapGestureRecognizer*)recognizer;
@end

@implementation OksaRightClick

// Asked before any touch is given to the gesture: fingers, the Pencil, the
// left button, hovering and scrolling have no secondary button.
- (BOOL)gestureRecognizer:(UIGestureRecognizer*)recognizer shouldReceiveEvent:(UIEvent*)event
{
    (void)recognizer;
    return (event.buttonMask & UIEventButtonMaskSecondary) != 0;
}

- (BOOL)gestureRecognizer:(UIGestureRecognizer*)recognizer shouldReceiveTouch:(UITouch*)touch
{
    (void)recognizer;
    // Only on Qt's own view (as KeyboardGuard.mm): its coordinates are the
    // window's.
    UIView* view = touch.view;
    Class qtView = NSClassFromString(@"QUIView");
    if (!s_wants || !s_clicked || !view || !qtView || ![view isKindOfClass:qtView]) {
        return NO;
    }
    self.at = [touch locationInView:view];
    return s_wants(self.at.x, self.at.y) ? YES : NO;
}

- (void)clicked:(UITapGestureRecognizer*)recognizer
{
    if (recognizer.state == UIGestureRecognizerStateEnded && s_clicked) {
        s_clicked(self.at.x, self.at.y);
    }
}

@end

namespace AetherSDR::mobile {

int watchRightClicks(std::function<bool(double x, double y)> wants, std::function<void(double x, double y)> clicked)
{
    // Kept for the app's life: a gesture retains neither its delegate nor
    // its target.
    static OksaRightClick* handler = [[OksaRightClick alloc] init];
    s_wants = std::move(wants);
    s_clicked = std::move(clicked);
    int watching = 0;
    for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
        if (![scene isKindOfClass:[UIWindowScene class]]) {
            continue;
        }
        for (UIWindow* window in static_cast<UIWindowScene*>(scene).windows) {
            bool has = false;
            for (UIGestureRecognizer* recognizer in window.gestureRecognizers) {
                has = has || recognizer.delegate == handler;
            }
            if (!has) {
                UITapGestureRecognizer* tap = [[UITapGestureRecognizer alloc] initWithTarget:handler
                                                                                      action:@selector(clicked:)];
                tap.buttonMaskRequired = UIEventButtonMaskSecondary;
                // Qt sees the click only if this turns out not to be one.
                tap.delaysTouchesBegan = YES;
                tap.delegate = handler;
                [window addGestureRecognizer:tap];
            }
            ++watching;
        }
    }
    return watching;
}

} // namespace AetherSDR::mobile
