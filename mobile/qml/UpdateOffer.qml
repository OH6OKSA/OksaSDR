import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// A newer version is out (roadmap 111; Linux's AppImage since roadmap 280,
// Windows' zip since 401): offered once per build, a few seconds after it is
// found, never while transmitting. Download opens the AppImage or the zip in
// the browser, and the new one starts in this one's place; Android's button
// opens Google Play, which updates the app over this copy (roadmap 525). The
// settings stay. Later: not offered again until the next build (Setup › App ›
// New versions still has the button).
Dialog {
    id: offer
    objectName: "updateOffer"
    // Google Play, Linux's AppImage (roadmap 280) or Windows' zip (401).
    readonly property bool store: String(Engine.updateApkUrl).indexOf("https://play.google.com/") === 0
    readonly property bool linux: Qt.platform.os === "linux"
    readonly property bool windows: Qt.platform.os === "windows"
    readonly property string platform: linux ? "Linux" : windows ? "Windows" : "Android"
    // Named on its item: Accessible on a Popup itself is refused ("must be
    // attached to an object deriving from Item").
    Component.onCompleted: contentItem.parent.Accessible.name = Qt.binding(() => Engine.updateSameBeta ? qsTr("The released %1 build %2 is out").arg(offer.platform).arg(Engine.updateBeta) : qsTr("%1 build %2 is out").arg(offer.platform).arg(Engine.updateBeta))
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(440, parent ? parent.width - 24 : 400)
    modal: true
    padding: Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 2; RealPaint {} }

    Timer {
        interval: 4000
        running: Engine.updateOffered && !Engine.radioTransmitting && !Engine.batteryNotice && !offer.opened
        onTriggered: offer.open()
    }

    contentItem: ColumnLayout {
        spacing: Theme.spacing
        Label {
            Layout.fillWidth: true
            text: Engine.updateSameBeta ? qsTr("The released %1 build %2 is out").arg(offer.platform).arg(Engine.updateBeta)
                                        : qsTr("%1 build %2 is out").arg(offer.platform).arg(Engine.updateBeta)
            Accessible.role: Accessible.Heading
            color: Theme.text
            font.pixelSize: Theme.px(20)
            font.bold: true
            wrapMode: Text.Wrap
        }
        Label {
            Layout.fillWidth: true
            // Linux: the AppImage is a file to start, not to install;
            // Windows: the zip is a folder to unpack.
            text: offer.store
                  ? qsTr("This is build %1. New versions now come from Google Play: open OksaSDR there and tap Update. Your settings stay, and from then on Google Play updates the app by itself. No update there yet? A new build can take some hours to reach Google Play.").arg(Engine.ownBeta)
                  : offer.linux
                  ? qsTr("This is build %1. Download the new AppImage, make it executable (chmod +x, or the file manager's Properties › Permissions) and start it in place of this one; your settings stay.").arg(Engine.ownBeta)
                  : qsTr("This is build %1. Download the new zip, unpack it (right-click › Extract All) and start OksaSDR.exe in the new folder in place of this one; your settings stay.").arg(Engine.ownBeta)
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            AppButton {
                objectName: "updateLater"
                text: qsTr("Later")
                Layout.fillWidth: true
                onClicked: { Engine.dismissUpdate(); offer.close() }
            }
            AppButton {
                objectName: "updateNotes"
                text: qsTr("What's new")
                Layout.fillWidth: true
                onClicked: Qt.openUrlExternally(Engine.updateNotesUrl)
            }
            AppButton {
                objectName: "updateDownloadNow"
                text: offer.store ? qsTr("Google Play") : qsTr("Download")
                Layout.fillWidth: true
                onClicked: {
                    Qt.openUrlExternally(Engine.updateApkUrl)
                    offer.close()
                }
            }
        }
    }
}
