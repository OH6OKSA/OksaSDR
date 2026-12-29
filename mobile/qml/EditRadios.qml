import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import AetherMobile

// Edit my radios (the simple start page's ⋯, Ian Gilchrist VK1HF): the
// favourites in their order, ≡ dragged to move one, a tap on a name to give
// it a name of its own on this device ("A2518299010057" becomes "ALAMO"),
// the bin to take it off the list, and the start's own choice of
// connecting straight to the radio used last (Setup › App's "At start").
// Roadmap 385 (the user's B, 2026-12-14): the radios saved by address are
// here too, their own names and removal (the Connect page's ✎ does the
// same); the names show in the top row while connected (383). ✎ opens a
// radio's own editor, where its station buttons are made (roadmap 413).
Popup {
    id: edit
    signal editFavourite(int index, var radio)
    signal editSaved(int index, var radio)
    parent: Overlay.overlay
    width: parent ? parent.width : 400
    height: parent ? parent.height : 800
    modal: true
    padding: 0
    background: Rectangle { color: Theme.background; RealPaint { plate: false } }

    // The card being dragged by its ≡, and where it would land.
    property int dragFrom: -1
    property int dragTo: -1
    readonly property real rowStep: 64 + 10

    contentItem: ColumnLayout {
        spacing: 18
        anchors.fill: parent
        anchors.margins: 2 * Theme.spacing

        RowLayout {
            Layout.fillWidth: true
            AppButton {
                text: "‹"
                flat: true
                font.pixelSize: Theme.px(26)
                Accessible.name: qsTr("Back")
                Layout.preferredWidth: Theme.touchTarget
                focusPolicy: Qt.NoFocus
                onClicked: edit.close()
            }
            Label {
                text: qsTr("My radios")
                color: Theme.text
                font.pixelSize: Theme.px(24)
                font.bold: true
                Accessible.role: Accessible.Heading
                Layout.fillWidth: true
            }
            AppButton {
                text: qsTr("Done")
                flat: true
                focusPolicy: Qt.NoFocus
                onClicked: edit.close()
            }
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("Drag ≡ to reorder. Tap a name to change it; the new name is kept on this device only.")
            color: Theme.textDim
            font.pixelSize: Theme.px(15)
            wrapMode: Text.Wrap
        }

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(0, Engine.smartLinkFavourites.length * edit.rowStep)
            Repeater {
                model: Engine.smartLinkFavourites
                delegate: Rectangle {
                    id: row
                    required property int index
                    required property var modelData
                    readonly property bool dragging: edit.dragFrom === index
                    readonly property string radioName: {
                        const n = modelData.name || ""
                        const cut = n.indexOf(" — ")
                        return cut > 0 ? n.slice(0, cut) : n
                    }
                    // Where it sits: its place, moved down or up a row while
                    // another is dragged past it.
                    readonly property int shown: dragging || edit.dragFrom < 0 ? index
                                                : (index > edit.dragFrom && index <= edit.dragTo) ? index - 1
                                                : (index < edit.dragFrom && index >= edit.dragTo) ? index + 1 : index
                    width: parent.width
                    height: 64
                    property real dragY: 0
                    y: dragging ? dragY : shown * edit.rowStep
                    z: dragging ? 2 : 1
                    radius: 14
                    color: dragging ? Theme.surfaceRaised : Theme.surface
                    border.width: nameField.activeFocus ? 2 : 0
                    border.color: Theme.accent
                    Behavior on y { enabled: !row.dragging; NumberAnimation { duration: 120 } }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 4
                        anchors.rightMargin: 4
                        spacing: 6
                        // ≡: hold and drag.
                        Item {
                            Layout.preferredWidth: Theme.touchTarget
                            Layout.fillHeight: true
                            Accessible.role: Accessible.Button
                            Accessible.name: qsTr("Move %1").arg(row.modelData.alias || row.radioName)
                            Label { anchors.centerIn: parent; text: "≡"; color: row.dragging ? Theme.accent : Theme.textDim; font.pixelSize: Theme.px(24) }
                            DragHandler {
                                target: null
                                yAxis.enabled: true
                                xAxis.enabled: false
                                onActiveChanged: {
                                    if (active) {
                                        row.dragY = row.index * edit.rowStep
                                        edit.dragFrom = row.index
                                        edit.dragTo = row.index
                                    } else {
                                        const from = edit.dragFrom, to = edit.dragTo
                                        edit.dragFrom = -1
                                        edit.dragTo = -1
                                        if (from >= 0 && to >= 0 && from !== to)
                                            Engine.moveSmartLinkFavourite(from, to)
                                    }
                                }
                                onTranslationChanged: {
                                    if (!active) return
                                    const y = row.index * edit.rowStep + translation.y
                                    row.dragY = Math.max(0, Math.min(y, (Engine.smartLinkFavourites.length - 1) * edit.rowStep))
                                    edit.dragTo = Math.max(0, Math.min(Engine.smartLinkFavourites.length - 1, Math.round(row.dragY / edit.rowStep)))
                                }
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            AppTextField {
                                id: nameField
                                Layout.fillWidth: true
                                text: row.modelData.alias || row.radioName
                                color: Theme.text
                                font.pixelSize: Theme.px(19)
                                maximumLength: 24
                                inputMethodHints: Qt.ImhNoPredictiveText
                                background: Rectangle { color: nameField.activeFocus ? Theme.background : "transparent"; radius: 8 }
                                Accessible.name: qsTr("Name of %1").arg(row.radioName)
                                onEditingFinished: {
                                    const t = text.trim()
                                    Engine.renameSmartLinkFavourite(row.index, t === row.radioName ? "" : t)
                                }
                            }
                            Label {
                                Layout.leftMargin: 8
                                Layout.fillWidth: true
                                text: {
                                    const n = row.modelData.name || ""
                                    const cut = n.indexOf(" — ")
                                    const model = cut > 0 ? n.slice(cut + 3) : ""
                                    const was = row.modelData.alias ? qsTr("Was “%1”").arg(row.radioName) : ""
                                    return [was, model, row.modelData.account].filter(t => t && t.length > 0).join(" · ")
                                }
                                color: Theme.textDim
                                font.pixelSize: Theme.px(13)
                                elide: Text.ElideRight
                            }
                        }
                        AppButton {
                            objectName: "editFavourite" + row.index
                            text: "✎"
                            flat: true
                            font.pixelSize: Theme.px(20)
                            Accessible.name: qsTr("Edit %1").arg(row.modelData.alias || row.radioName)
                            Layout.preferredWidth: Theme.touchTarget
                            focusPolicy: Qt.NoFocus
                            onClicked: edit.editFavourite(row.index, row.modelData)
                        }
                        AppButton {
                            text: "✕"
                            flat: true
                            palette.buttonText: Theme.transmitText
                            Accessible.name: qsTr("Remove %1").arg(row.modelData.alias || row.radioName)
                            Layout.preferredWidth: Theme.touchTarget
                            focusPolicy: Qt.NoFocus
                            onClicked: Engine.removeSmartLinkFavourite(row.index)
                        }
                    }
                }
            }
        }

        // The radios saved by address: a name of one's own, and ✕.
        Repeater {
            model: Engine.savedRadios
            delegate: Rectangle {
                id: srow
                required property int index
                required property var modelData
                readonly property string learned: {
                    const n = modelData.radio || ""
                    const cut = n.indexOf(" — ")
                    return cut > 0 ? n.slice(0, cut) : n
                }
                Layout.fillWidth: true
                implicitHeight: 64
                radius: 14
                color: Theme.surface
                border.width: snameField.activeFocus ? 2 : 0
                border.color: Theme.accent
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 4 + Theme.touchTarget + 6
                    anchors.rightMargin: 4
                    spacing: 6
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        AppTextField {
                            id: snameField
                            objectName: "editSavedName" + srow.index
                            Layout.fillWidth: true
                            text: srow.modelData.name || srow.learned || srow.modelData.address
                            color: Theme.text
                            font.pixelSize: Theme.px(19)
                            maximumLength: 24
                            inputMethodHints: Qt.ImhNoPredictiveText
                            background: Rectangle { color: snameField.activeFocus ? Theme.background : "transparent"; radius: 8 }
                            Accessible.name: qsTr("Name of %1").arg(srow.modelData.address)
                            onEditingFinished: {
                                const t = text.trim()
                                const own = (t === srow.learned || t === srow.modelData.address) ? "" : t
                                if (own !== (srow.modelData.name || ""))
                                    Engine.editSavedRadio(srow.index, srow.modelData.address, own)
                            }
                        }
                        Label {
                            Layout.leftMargin: 8
                            Layout.fillWidth: true
                            text: [srow.modelData.name && srow.learned ? qsTr("Was “%1”").arg(srow.learned) : "",
                                   srow.modelData.address].filter(t => t && t.length > 0).join(" · ")
                            color: Theme.textDim
                            font.pixelSize: Theme.px(13)
                            elide: Text.ElideRight
                        }
                    }
                    AppButton {
                        objectName: "editSaved" + srow.index
                        text: "✎"
                        flat: true
                        font.pixelSize: Theme.px(20)
                        Accessible.name: qsTr("Edit %1").arg(srow.modelData.name || srow.modelData.address)
                        Layout.preferredWidth: Theme.touchTarget
                        focusPolicy: Qt.NoFocus
                        onClicked: edit.editSaved(srow.index, srow.modelData)
                    }
                    AppButton {
                        text: "✕"
                        flat: true
                        palette.buttonText: Theme.transmitText
                        Accessible.name: qsTr("Remove %1").arg(srow.modelData.name || srow.modelData.address)
                        Layout.preferredWidth: Theme.touchTarget
                        focusPolicy: Qt.NoFocus
                        onClicked: Engine.removeSavedRadio(srow.index)
                    }
                }
            }
        }
        Item { Layout.fillHeight: true }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: startRow.implicitHeight + 2 * Theme.spacing
            radius: 14
            color: Theme.surface
            RowLayout {
                id: startRow
                anchors.fill: parent
                anchors.margins: Theme.spacing
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 3
                    Label { text: qsTr("Connect straight away"); color: Theme.text; font.pixelSize: Theme.px(17) }
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("On opening, connect to the last radio used.")
                        color: Theme.textDim
                        font.pixelSize: Theme.px(13)
                        wrapMode: Text.Wrap
                    }
                }
                Switch {
                    objectName: "editConnectAtStart"
                    checked: Engine.connectAtStart
                    Accessible.name: qsTr("Connect straight away")
                    onToggled: Engine.connectAtStart = checked
                }
            }
        }
    }
}
