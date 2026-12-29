#include "PushNotes.h"

#include <QUrlQuery>

#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <UserNotifications/UserNotifications.h>
#import <objc/runtime.h>

// Notifications for spot alerts on the iPhone, iPad and Mac (roadmaps 132
// and 563): the app's own, and the sender's through Apple's push service.
//
// Apple gives the push address to the app's delegate, which is Qt's own
// (QIOSApplicationDelegate) and has no such methods: they are added to its
// class in +load, before UIKit makes it and looks what it can do. The same
// place sets the notification centre's delegate, which has to be there
// before the launch is over.
//
// The tap that starts a closed app does not come to that delegate: Qt's app
// has scenes, and there the tap is in what the new scene is connected with
// (seen on the author's iPad with build 276: the app opened, the station was
// lost). Qt's scene delegate does not look at it, so its method is wrapped.
//
// This file is not built with ARC: what is allocated is released here; the
// blocks copied by dispatch_async retain what they capture.

namespace {
AetherSDR::mobile::PushHandlers s_handlers;
bool s_ready = false;
QUrl s_early;   // tapped before the app was up
NSString* s_lastTap = nil;   // the notification whose tap was used

NSString* const kLinkKey = @"link";
NSString* const kFrontKey = @"front";

// The sender's "spot", or the link of the app's own notification.
QUrl linkOf(NSDictionary* info)
{
    id own = info[kLinkKey];
    if ([own isKindOfClass:[NSString class]]) {
        return QUrl(QString::fromNSString(own));
    }
    id spot = info[@"spot"];
    if (![spot isKindOfClass:[NSDictionary class]]) {
        return {};
    }
    const auto text = [spot](NSString* key) {
        id v = [static_cast<NSDictionary*>(spot) objectForKey:key];
        return [v isKindOfClass:[NSString class]] ? QString::fromNSString(v) : QString();
    };
    const QString mhz = text(@"mhz");
    if (mhz.toDouble() <= 0.0) {
        return {};
    }
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("freq"), mhz);
    q.addQueryItem(QStringLiteral("mode"), text(@"mode"));
    q.addQueryItem(QStringLiteral("call"), text(@"call"));
    QUrl url(QStringLiteral("oksasdr://tune"));
    url.setQuery(q);
    return url;
}

// A tap on a notification; the same one may come both ways.
void tapped(UNNotificationResponse* response)
{
    if (!response || ![response.actionIdentifier isEqualToString:UNNotificationDefaultActionIdentifier]) {
        return;
    }
    UNNotificationRequest* request = response.notification.request;
    if (s_lastTap && [s_lastTap isEqualToString:request.identifier]) {
        return;
    }
    [s_lastTap release];
    s_lastTap = [request.identifier copy];
    const QUrl link = linkOf(request.content.userInfo);
    if (link.isEmpty()) {
        return;
    }
    if (s_ready && s_handlers.tapped) {
        s_handlers.tapped(link);
    } else {
        s_early = link;
    }
}

void registered(id, SEL, UIApplication*, NSData* token)
{
    const QString hex = QString::fromLatin1(QByteArray::fromNSData(token).toHex());
    dispatch_async(dispatch_get_main_queue(), ^{
        if (s_handlers.address) {
            s_handlers.address(QStringLiteral("apple"), hex, QString());
        }
    });
}

void notRegistered(id, SEL, UIApplication*, NSError* error)
{
    const QString why = QString::fromNSString(error.localizedDescription);
    dispatch_async(dispatch_get_main_queue(), ^{
        if (s_handlers.address) {
            s_handlers.address(QStringLiteral("apple"), QString(), why);
        }
    });
}
} // namespace

@interface OksaNotifications : NSObject <UNUserNotificationCenterDelegate>
@end

@implementation OksaNotifications

+ (void)load
{
    Class qt = objc_getClass("QIOSApplicationDelegate");
    if (qt == Nil) {
        NSLog(@"alert push: no QIOSApplicationDelegate");
        return;
    }
    // class_addMethod leaves a method the class already has alone.
    class_addMethod(qt, @selector(application:didRegisterForRemoteNotificationsWithDeviceToken:),
                    reinterpret_cast<IMP>(registered), "v@:@@");
    class_addMethod(qt, @selector(application:didFailToRegisterForRemoteNotificationsWithError:),
                    reinterpret_cast<IMP>(notRegistered), "v@:@@");
    BOOL (^launching)(id, UIApplication*, NSDictionary*) = ^BOOL(id, UIApplication*, NSDictionary*) {
        // Kept for the app's life: the centre does not retain its delegate.
        static OksaNotifications* delegate = [[OksaNotifications alloc] init];
        [UNUserNotificationCenter currentNotificationCenter].delegate = delegate;
        return YES;
    };
    if (!class_addMethod(qt, @selector(application:willFinishLaunchingWithOptions:), imp_implementationWithBlock(launching),
                         "B@:@@")) {
        NSLog(@"alert push: Qt has its own willFinishLaunching");
    }
    const SEL connects = @selector(scene:willConnectToSession:options:);
    Method method = class_getInstanceMethod(objc_getClass("QIOSWindowSceneDelegate"), connects);
    if (!method) {
        NSLog(@"alert push: no scene delegate of Qt's");
        return;
    }
    using Connect = void (*)(id, SEL, UIScene*, UISceneSession*, UISceneConnectionOptions*);
    const Connect original = reinterpret_cast<Connect>(method_getImplementation(method));
    void (^connecting)(id, UIScene*, UISceneSession*, UISceneConnectionOptions*) =
        ^(id receiver, UIScene* scene, UISceneSession* session, UISceneConnectionOptions* options) {
            original(receiver, connects, scene, session, options);
            tapped(options.notificationResponse);
        };
    method_setImplementation(method, imp_implementationWithBlock(connecting));
}

- (void)userNotificationCenter:(UNUserNotificationCenter*)center
       willPresentNotification:(UNNotification*)notification
         withCompletionHandler:(void (^)(UNNotificationPresentationOptions))done
{
    Q_UNUSED(center)
    UNNotificationContent* content = notification.request.content;
    const QUrl link = linkOf(content.userInfo);
    // The app's own, posted to be seen over the app (postNotification).
    id front = content.userInfo[kFrontKey];
    if ([front isKindOfClass:[NSNumber class]] && [front boolValue]) {
        done(UNNotificationPresentationOptionBanner | UNNotificationPresentationOptionList);
        return;
    }
    // A test is shown also over the app: it is asked for to see it.
    if (link.isEmpty()) {
        done(UNNotificationPresentationOptionBanner | UNNotificationPresentationOptionSound);
        return;
    }
    if (s_handlers.arrived) {
        s_handlers.arrived(QString::fromNSString(content.title), QString::fromNSString(content.body), link);
    }
    done(UNNotificationPresentationOptionNone);
}

- (void)userNotificationCenter:(UNUserNotificationCenter*)center
    didReceiveNotificationResponse:(UNNotificationResponse*)response
             withCompletionHandler:(void (^)(void))done
{
    Q_UNUSED(center)
    tapped(response);
    done();
}

@end

namespace AetherSDR::mobile {

void setPushHandlers(PushHandlers handlers)
{
    s_handlers = std::move(handlers);
    s_ready = true;
    if (!s_early.isEmpty() && s_handlers.tapped) {
        const QUrl link = std::exchange(s_early, {});
        s_handlers.tapped(link);
    }
}

void requestNotifications()
{
    dispatch_async(dispatch_get_main_queue(), ^{
        [[UNUserNotificationCenter currentNotificationCenter]
            requestAuthorizationWithOptions:(UNAuthorizationOptionAlert | UNAuthorizationOptionSound)
                          completionHandler:^(BOOL, NSError*) {}];
    });
}

void notificationsAllowed(std::function<void(bool)> then)
{
    [[UNUserNotificationCenter currentNotificationCenter] getNotificationSettingsWithCompletionHandler:^(UNNotificationSettings* settings) {
        const bool on = settings.authorizationStatus == UNAuthorizationStatusAuthorized
            && settings.alertSetting == UNNotificationSettingEnabled;
        dispatch_async(dispatch_get_main_queue(), ^{ then(on); });
    }];
}

void askPushAddress()
{
    dispatch_async(dispatch_get_main_queue(), ^{
        [[UIApplication sharedApplication] registerForRemoteNotifications];
    });
}

void postNotification(const QString& title, const QString& body, const QUrl& link, bool front)
{
    NSString* t = title.toNSString();
    NSString* b = body.toNSString();
    NSString* l = link.toString(QUrl::FullyEncoded).toNSString();
    dispatch_async(dispatch_get_main_queue(), ^{
        UNMutableNotificationContent* content = [[UNMutableNotificationContent alloc] init];
        content.title = t;
        content.body = b;
        content.sound = front ? nil : [UNNotificationSound defaultSound];
        content.threadIdentifier = @"spotalert";
        if (l.length > 0) {
            content.userInfo = @{kLinkKey : l, kFrontKey : @(front)};
        }
        UNNotificationRequest* request = [UNNotificationRequest requestWithIdentifier:[[NSUUID UUID] UUIDString]
                                                                              content:content
                                                                              trigger:nil];
        [[UNUserNotificationCenter currentNotificationCenter] addNotificationRequest:request withCompletionHandler:nil];
        [content release];
    });
}

} // namespace AetherSDR::mobile
