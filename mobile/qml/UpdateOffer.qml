import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// A newer beta is on GitHub (roadmap 111; Linux's AppImage since roadmap
// 280, Windows' zip since 401): offered once per beta, a few seconds after it
// is found, never while transmitting. Download opens the APK (the AppImage,
// the zip) in the browser; Android's installer installs it over this one, a
// new AppImage or the unpacked zip's OksaSDR.exe starts in its place; the
// settings stay. Later: not offered again until the next beta (Setup › App ›
// New versions still has Download).
Dialog {
    id: offer
    objectName: "updateOffer"
    // Android's APK, Linux's AppImage (roadmap 280) or Windows' zip (401).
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
            // Roadmap 133: a preview's APK has the coming release's number.
            // Linux: the AppImage is a file to start, not to install;
            // Windows: the zip is a folder to unpack.
            text: offer.linux
                  ? qsTr("This is build %1. Download the new AppImage, make it executable (chmod +x, or the file manager's Properties › Permissions) and start it in place of this one; your settings stay.").arg(Engine.ownBeta)
                  : offer.windows
                  ? qsTr("This is build %1. Download the new zip, unpack it (right-click › Extract All) and start OksaSDR.exe in the new folder in place of this one; your settings stay.").arg(Engine.ownBeta)
                  : Engine.updateSameBeta
                  ? qsTr("This is a preview of build %1. Download the released APK and open it: Android installs it over this one, and your settings stay.").arg(Engine.ownBeta)
                  : qsTr("This is build %1. Download the new APK and open it: Android installs it over this one, and your settings stay.").arg(Engine.ownBeta)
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
                text: qsTr("Download")
                Layout.fillWidth: true
                onClicked: {
                    Qt.openUrlExternally(Engine.updateApkUrl)
                    offer.close()
                }
            }
        }
    }
}
