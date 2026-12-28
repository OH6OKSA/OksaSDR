import QtQuick
import QtQuick.Controls
import AetherMobile

// A SmartLink radio presented a different TLS certificate than the one
// pinned for it on first use. The connect waits for the operator.
AppDialog {
    id: certDialog
    property string host
    property string expected
    property string presented
    modal: true
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(520, (parent ? parent.width : 520) - 24)
    // Fixed size: a wrapped label inside an auto-sized dialog loops.
    height: Math.min(340, (parent ? parent.height : 340) - 24)
    title: qsTr("Radio certificate changed")
    standardButtons: Dialog.Cancel | Dialog.Ok
    Label {
        // From the dialog's fixed width, not availableWidth, which would
        // feed the wrapped height back into the dialog's own size.
        width: certDialog.width - certDialog.leftPadding - certDialog.rightPadding
        wrapMode: Text.Wrap
        text: qsTr("The radio at %1 now presents a different security certificate than before. This is normal after a firmware update or reset, but it can also mean someone is intercepting the connection.\n\nTrust the new certificate and connect?").arg(certDialog.host)
    }
    onAccepted: Engine.answerCertificate(true)
    onRejected: Engine.answerCertificate(false)
    Connections {
        target: Engine
        function onCertificateChanged(host, expected, presented) {
            certDialog.host = host
            certDialog.expected = expected
            certDialog.presented = presented
            certDialog.open()
        }
    }
}
