#pragma once

#include <QString>

namespace AetherSDR::mobile {

// Puts text on the system pasteboard (iOS: UIPasteboard, which Qt's
// clipboard did not reliably reach for testers).
void copyText(const QString& text);

// iOS and Android: opens the share sheet (Mail, Messages, …) with the text.
// Elsewhere it copies instead. Returns false if no sheet could be shown.
bool shareText(const QString& subject, const QString& text);

// iOS and Android: opens the share sheet with a file (Mail attachment,
// Files, AirDrop, Drive, …). On Android the file must be in the app's files
// folder (the FileProvider's path). A computer (Windows, Linux) has no share
// sheet: the file is saved in Downloads (roadmap 552, Larry Averbeck W9FLA:
// the path copied to the clipboard looked like a failed export).
bool shareFile(const QString& subject, const QString& path, const QString& mimeType);

// A file the operator asked to save (Save CSV). An iOS app on a Mac opens the
// save panel at once: there the share sheet was a needless step before it
// (roadmap 512, Vesa Laulumaa OH6HPS). Everywhere else the same as shareFile().
#if defined(Q_OS_IOS)
bool saveFile(const QString& subject, const QString& path, const QString& mimeType);
#else
inline bool saveFile(const QString& subject, const QString& path, const QString& mimeType)
{
    return shareFile(subject, path, mimeType);
}
#endif

// What the last shareFile() did on a computer, for the operator: "Saved in
// Downloads: NAME", or that it could not be saved. Empty where the share
// sheet itself shows what happens.
#if defined(Q_OS_IOS) || defined(Q_OS_ANDROID)
inline QString savedCopyNote() { return {}; }
#else
QString savedCopyNote();
#endif

// A mail to the developer with a file attached (Dennis Daniel KM6DF: Share
// left the address to fill in). iOS: Mail's compose sheet with the address,
// subject, body and the file; with no Mail account the share sheet with the
// file, the address copied for pasting. Android: the mail apps (ACTION_SEND
// to the address, the file through the FileProvider), any share target when
// no mail app takes it. Elsewhere the address is copied.
// SavedFile: a desktop without a mail program (Linux, roadmap 379): the
// report saved where the operator finds it, its folder opened.
enum class DeveloperMail { NotShown, Mail, ShareSheet, SavedFile };
DeveloperMail sendToDeveloper(const QString& address, const QString& subject, const QString& body,
                              const QString& path);

// The device's model for a report ("iPhone16,1", "OnePlus CPH2551").
QString deviceModel();

// Linux (roadmap 379): where the last report sent to the developer was
// saved for the operator to attach by hand; empty elsewhere.
QString savedReportPath();

} // namespace AetherSDR::mobile
