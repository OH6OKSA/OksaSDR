#include "PhotoPicker.h"

#import <PhotosUI/PhotosUI.h>
#import <UIKit/UIKit.h>

#include <QDir>
#include <QStandardPaths>
#include <QUuid>

using AetherSDR::mobile::pickPhoto;

namespace {

UIViewController* topViewController()
{
    UIWindow* window = nil;
    for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
        if (![scene isKindOfClass:[UIWindowScene class]]) {
            continue;
        }
        for (UIWindow* w in static_cast<UIWindowScene*>(scene).windows) {
            if (w.isKeyWindow) {
                window = w;
                break;
            }
        }
        if (window) {
            break;
        }
    }
    UIViewController* top = window.rootViewController;
    while (top.presentedViewController) {
        top = top.presentedViewController;
    }
    return top;
}

// The picture as a JPEG in the app's temporary folder; "" if it cannot be written.
QString writeTemp(UIImage* image)
{
    if (!image) {
        return {};
    }
    NSData* data = UIImageJPEGRepresentation(image, 0.92);
    if (!data) {
        return {};
    }
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QDir().mkpath(dir);
    const QString path = QDir(dir).filePath(QStringLiteral("sstv-pick-%1.jpg").arg(QUuid::createUuid().toString(QUuid::Id128)));
    if (![data writeToFile:path.toNSString() atomically:YES]) {
        return {};
    }
    return path;
}

std::function<void(const QString&, const QString&)> s_done;

void finish(const QString& path)
{
    auto done = std::move(s_done);
    s_done = nullptr;
    if (done) {
        done(path, QString());
    }
}

} // namespace

// The library: PHPicker, one image, no permission asked.
@interface OksaPhotoPickerDelegate : NSObject <PHPickerViewControllerDelegate>
@end

@implementation OksaPhotoPickerDelegate
- (void)picker:(PHPickerViewController*)picker didFinishPicking:(NSArray<PHPickerResult*>*)results
{
    [picker dismissViewControllerAnimated:YES completion:nil];
    NSItemProvider* provider = results.firstObject.itemProvider;
    if (!provider || ![provider canLoadObjectOfClass:[UIImage class]]) {
        finish(QString());
        return;
    }
    [provider loadObjectOfClass:[UIImage class]
              completionHandler:^(__kindof id<NSItemProviderReading> object, NSError* error) {
        (void)error;
        UIImage* image = [object isKindOfClass:[UIImage class]] ? static_cast<UIImage*>(object) : nil;
        const QString path = writeTemp(image);
        dispatch_async(dispatch_get_main_queue(), ^{
            finish(path);
        });
    }];
}
@end

// The camera.
@interface OksaCameraDelegate : NSObject <UIImagePickerControllerDelegate, UINavigationControllerDelegate>
@end

@implementation OksaCameraDelegate
- (void)imagePickerController:(UIImagePickerController*)picker didFinishPickingMediaWithInfo:(NSDictionary<UIImagePickerControllerInfoKey, id>*)info
{
    UIImage* image = info[UIImagePickerControllerOriginalImage];
    [picker dismissViewControllerAnimated:YES completion:nil];
    finish(writeTemp(image));
}
- (void)imagePickerControllerDidCancel:(UIImagePickerController*)picker
{
    [picker dismissViewControllerAnimated:YES completion:nil];
    finish(QString());
}
@end

namespace AetherSDR::mobile {

namespace {
OksaPhotoPickerDelegate* s_libraryDelegate = nil;
OksaCameraDelegate* s_cameraDelegate = nil;
}

bool cameraAvailable()
{
    return [UIImagePickerController isSourceTypeAvailable:UIImagePickerControllerSourceTypeCamera];
}

bool pickPhoto(bool camera, std::function<void(const QString&, const QString&)> done)
{
    UIViewController* top = topViewController();
    if (!top) {
        return false;
    }
    // A picker closed without a word to its delegate (swiped down) leaves
    // its callback waiting: it is told "nothing" and this pick goes on.
    if (s_done) {
        finish(QString());
    }
    if (camera) {
        if (!cameraAvailable()) {
            return false;
        }
        if (!s_cameraDelegate) {
            s_cameraDelegate = [[OksaCameraDelegate alloc] init];
        }
        UIImagePickerController* picker = [[UIImagePickerController alloc] init];
        picker.sourceType = UIImagePickerControllerSourceTypeCamera;
        picker.delegate = s_cameraDelegate;
        s_done = std::move(done);
        [top presentViewController:picker animated:YES completion:nil];
        return true;
    }
    if (!s_libraryDelegate) {
        s_libraryDelegate = [[OksaPhotoPickerDelegate alloc] init];
    }
    PHPickerConfiguration* config = [[PHPickerConfiguration alloc] init];
    config.selectionLimit = 1;
    config.filter = [PHPickerFilter imagesFilter];
    PHPickerViewController* picker = [[PHPickerViewController alloc] initWithConfiguration:config];
    picker.delegate = s_libraryDelegate;
    s_done = std::move(done);
    [top presentViewController:picker animated:YES completion:nil];
    return true;
}

} // namespace AetherSDR::mobile
