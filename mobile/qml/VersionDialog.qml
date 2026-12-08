import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// A tap on the start page's title (Ian Gilchrist VK1HF): this version and
// its date, the newest release and its date, and Download, which fetches
// the APK itself into Downloads in the background (Android's download
// manager) to install now or later; no browser.
Dialog {
    id: dlg
    objectName: "versionDialog"
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(440, parent ? parent.width - 24 : 400)
    modal: true
    padding: 2 * Theme.spacing
    background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent; border.width: 2 }
    Component.onCompleted: contentItem.parent.Accessible.name = qsTr("Version")
    // Read again on opening when the last read is not here yet.
    onOpened: if (Engine.latestBeta === 0) Engine.checkForUpdate()

    readonly property bool newer: Engine.latestBeta > Engine.ownBeta && Engine.ownBeta > 0

    component Line: RowLayout {
        id: ln
        property string key
        property string value
        property string sub
        Layout.fillWidth: true
        spacing: Theme.spacing
        Label { text: ln.key; color: Theme.textDim; font.pixelSize: Theme.px(15); Layout.preferredWidth: 110 }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label { text: ln.value; color: Theme.text; font.pixelSize: Theme.px(18); font.bold: true; wrapMode: Text.Wrap; Layout.fillWidth: true }
            Label { text: ln.sub; visible: text.length > 0; color: Theme.textDim; font.pixelSize: Theme.px(14); wrapMode: Text.Wrap; Layout.fillWidth: true }
        }
    }

    contentItem: ColumnLayout {
        spacing: 1.5 * Theme.spacing
        Label {
            text: qsTr("OksaSDR")
            color: Theme.text
            font.pixelSize: Theme.px(24)
            font.bold: true
            Accessible.role: Accessible.Heading
        }
        Line {
            key: qsTr("This phone")
            value: Engine.ownBeta > 0 ? qsTr("Beta %1").arg(Engine.ownBeta) : "v" + Engine.appVersion
            sub: [("v" + Engine.appVersion), Engine.buildDate.length > 0 ? qsTr("built %1").arg(Engine.buildDate) : ""].filter(t => t.length > 0).join(" · ")
        }
        Line {
            key: qsTr("Latest")
            value: Engine.latestBeta > 0 ? qsTr("Beta %1").arg(Engine.latestBeta)
                   : Engine.updateCheck ? qsTr("Checking…") : qsTr("Not checked")
            sub: Engine.latestBeta > 0 ? [qsTr("released %1").arg(Engine.latestDate),
                                          dlg.newer ? qsTr("newer than this one") : qsTr("this is the newest")].join(" · ")
                                       : Engine.updateStatus
        }

        // The download: a bar while it runs, then Install now (or later from
        // Downloads, or the download's notification).
        ColumnLayout {
            Layout.fillWidth: true
            visible: Engine.apkDownload.length > 0
            spacing: 6
            ProgressBar {
                Layout.fillWidth: true
                visible: Engine.apkDownload === "running"
                from: 0; to: 100
                value: Engine.apkDownloadPercent
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                font.pixelSize: Theme.px(15)
                color: Engine.apkDownload === "failed" ? Theme.warning : Theme.textDim
                text: Engine.apkDownload === "running" ? qsTr("Downloading… %1 %. You can close this; it carries on.").arg(Engine.apkDownloadPercent)
                      : Engine.apkDownload === "done" ? qsTr("Downloaded to Downloads. Install it now, or later from Downloads or its notification.")
                      : qsTr("The download did not finish. Try again.")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing
            AppButton {
                objectName: "versionDownload"
                visible: Engine.apkDownload !== "done"
                enabled: Engine.latestApkUrl.length > 0 && Engine.apkDownload !== "running"
                text: Engine.latestBeta > 0 ? qsTr("Download beta %1").arg(Engine.latestBeta) : qsTr("Download")
                checked: dlg.newer
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: Engine.downloadLatestApk()
            }
            AppButton {
                objectName: "versionInstall"
                visible: Engine.apkDownload === "done"
                text: qsTr("Install now")
                checked: true
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: Engine.installDownloadedApk()
            }
            AppButton {
                text: qsTr("Close")
                Layout.preferredHeight: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: dlg.close()
            }
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("<a href=\"notes\">What's new</a> · <a href=\"check\">Check again</a> · <a href=\"project\">Project page</a>")
            textFormat: Text.StyledText
            linkColor: Theme.accent
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            onLinkActivated: (link) => link === "check" ? Engine.checkForUpdate()
                                     : link === "project" ? Qt.openUrlExternally("https://github.com/OH6OKSA/OksaSDR#readme")
                                                        : Qt.openUrlExternally(Engine.updateNotesUrl.length > 0 ? Engine.updateNotesUrl
                                                                               : "https://github.com/OH6OKSA/OksaSDR/releases/latest")
        }
    }
}
