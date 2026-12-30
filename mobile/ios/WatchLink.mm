// The iPhone's side of the Apple Watch link (roadmap 531).
#include "WatchLink.h"

#import <Foundation/Foundation.h>
#import <WatchConnectivity/WatchConnectivity.h>

#include <QCoreApplication>
#include <QMetaObject>

static std::function<void(const QByteArray&)> s_said;
static std::function<void(bool)> s_there;

@interface OksaWatchLink : NSObject <WCSessionDelegate>
@end

@implementation OksaWatchLink
- (void)session:(WCSession*)session activationDidCompleteWithState:(WCSessionActivationState)state error:(NSError*)error
{
    [self sessionReachabilityDidChange:session];
}
- (void)sessionDidBecomeInactive:(WCSession*)session {}
- (void)sessionDidDeactivate:(WCSession*)session
{
    [session activateSession];   // the user changed to another watch
}
- (void)sessionReachabilityDidChange:(WCSession*)session
{
    const bool there = session.isReachable;
    QMetaObject::invokeMethod(qApp, [there] { if (s_there) { s_there(there); } }, Qt::QueuedConnection);
}
- (void)session:(WCSession*)session didReceiveMessage:(NSDictionary<NSString*, id>*)message
{
    if ([message[@"voice"] isKindOfClass:NSData.class]) {     // as it is over the air, base64 here
        NSMutableDictionary* m = [message mutableCopy];
        m[@"voice"] = [static_cast<NSData*>(message[@"voice"]) base64EncodedStringWithOptions:0];
        message = m;
    }
    if (![NSJSONSerialization isValidJSONObject:message]) {
        return;
    }
    NSData* d = [NSJSONSerialization dataWithJSONObject:message options:0 error:nil];
    const QByteArray line(static_cast<const char*>(d.bytes), qsizetype(d.length));
    QMetaObject::invokeMethod(qApp, [line] { if (s_said) { s_said(line); } }, Qt::QueuedConnection);
}
@end

namespace AetherSDR::mobile {

static OksaWatchLink* s_link;

bool watchLinkAvailable()
{
    return [WCSession isSupported];   // no on an iPad and a Mac
}

int startWatchLink(std::function<void(const QByteArray&)> said, std::function<void(bool)> there)
{
    s_said = std::move(said);
    s_there = std::move(there);
    if (!s_link) {
        s_link = [OksaWatchLink new];
        WCSession.defaultSession.delegate = s_link;
    }
    [WCSession.defaultSession activateSession];
    return WCSession.defaultSession.activationState == WCSessionActivationStateActivated && !WCSession.defaultSession.isWatchAppInstalled ? 3 : 0;
}

void stopWatchLink()
{
    s_said = nullptr;
    s_there = nullptr;
}

void tellWatch(const QByteArray& line)
{
    if (!WCSession.defaultSession.isReachable) {
        return;
    }
    NSDictionary* o = [NSJSONSerialization JSONObjectWithData:line.toNSData() options:0 error:nil];
    if ([o isKindOfClass:NSDictionary.class]) {
        if ([o[@"sound"] isKindOfClass:NSString.class]) {    // as it is over the air
            NSData* piece = [[NSData alloc] initWithBase64EncodedString:static_cast<NSString*>(o[@"sound"]) options:0];
            if (!piece) {
                return;
            }
            o = @{@"k" : o[@"k"], @"sound" : piece};
        }
        [WCSession.defaultSession sendMessage:o replyHandler:nil errorHandler:nil];
    }
}

} // namespace AetherSDR::mobile
