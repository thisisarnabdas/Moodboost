pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppDialog {
    id: root

    required property LibraryBridge libraryBridge

    readonly property var item: root.libraryBridge.activeItem
    property string pendingUrl: ""

    preferredWidth: 680
    title: (root.item && root.item.title) ? root.item.title : ""

    function askOpenUrl(url) {
        if (!url || url.length === 0)
            return
        root.pendingUrl = url
        linkConfirm.message = qsTranslate("LibraryWidget", "Open this link in your web browser?\n\n%1").arg(url)
        linkConfirm.open()
    }

    onClosed: {
        if (root.libraryBridge.detailOpen)
            root.libraryBridge.closeDetail()
    }

    component MetaBadge: Rectangle {
        id: badge

        property string label: ""

        visible: label.length > 0
        implicitWidth: badgeText.implicitWidth + Theme.spaceS * 2
        implicitHeight: badgeText.implicitHeight + 4
        radius: 8
        color: Theme.base

        Text {
            id: badgeText
            anchors.centerIn: parent
            text: badge.label
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.smallSize
            font.weight: Font.Medium
        }
    }

    ScrollView {
        id: bodyScroll
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(detailColumn.implicitHeight, 520)
        contentWidth: availableWidth
        clip: true
        Accessible.role: Accessible.Pane
        Accessible.name: qsTranslate("LibraryWidget", "Internet Archive book reader and item details")
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: detailColumn.implicitHeight > height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff

        ColumnLayout {
            id: detailColumn
            width: bodyScroll.availableWidth
            spacing: Theme.spaceM

            Flow {
                Layout.fillWidth: true
                spacing: Theme.spaceS

                MetaBadge {
                    label: root.item && root.item.type ? root.item.type : ""
                }

                MetaBadge {
                    label: root.item && root.item.category ? root.item.category : ""
                }

                MetaBadge {
                    label: root.item && root.item.durationText ? root.item.durationText : ""
                }
            }

            Text {
                Layout.fillWidth: true
                visible: !!(root.item && root.item.summary && root.item.summary.length > 0)
                text: root.item && root.item.summary ? root.item.summary : ""
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
            }

            Text {
                Layout.fillWidth: true
                visible: !root.libraryBridge.activeIsText && root.libraryBridge.statusMessage.length > 0
                text: root.libraryBridge.statusMessage
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            Flow {
                Layout.fillWidth: true
                spacing: Theme.spaceS

                AppButton {
                    text: qsTranslate("LibraryWidget", "Open on Internet Archive (%1)").arg(root.item && root.item.id ? root.item.id : "")
                    onClicked: root.askOpenUrl(root.item && root.item.archiveUrl ? root.item.archiveUrl : "")
                }

                AppButton {
                    visible: !!(root.item && root.item.licenseUrl && root.item.licenseUrl.length > 0)
                    text: qsTranslate("LibraryWidget", "License")
                    onClicked: root.askOpenUrl(root.item && root.item.licenseUrl ? root.item.licenseUrl : "")
                }

                AppButton {
                    iconSource: root.item && root.item.isFavorite
                                ? "qrc:/icons/ui/star_filled.svg"
                                : "qrc:/icons/ui/star_empty.svg"
                    text: qsTranslate("LibraryWidget", "Toggle Favorite")
                    accessibleText: qsTranslate("LibraryWidget", "Toggle favorite on %1").arg(root.item && root.item.title ? root.item.title : "")
                    onClicked: root.libraryBridge.toggleFavoriteForActive()
                }
            }

            Text {
                Layout.fillWidth: true
                visible: root.libraryBridge.activeIsText && !root.libraryBridge.onlineEnabled
                text: qsTranslate("LibraryWidget", "Enable Internet Archive to load book text from archive.org.")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                font.italic: true
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceS
                visible: root.libraryBridge.activeIsText && root.libraryBridge.onlineEnabled
                         && root.libraryBridge.detailTextLoading

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("LibraryWidget", "Loading readable book/text excerpt from archive.org…")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    font.italic: true
                    wrapMode: Text.WordWrap
                }

                AppProgressBar {
                    Layout.preferredWidth: 96
                    indeterminate: true
                    accessibleText: qsTranslate("LibraryWidget", "Loading readable book/text excerpt from archive.org…")
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceS
                visible: root.libraryBridge.activeIsText && root.libraryBridge.onlineEnabled
                         && !root.libraryBridge.detailTextLoading
                         && root.libraryBridge.detailTextError.length > 0

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spaceS

                    AppIcon {
                        source: "qrc:/icons/help.svg"
                        color: Theme.red
                        Layout.preferredWidth: 18
                        Layout.preferredHeight: 18
                        Layout.alignment: Qt.AlignTop
                        Accessible.ignored: true
                    }

                    Text {
                        Layout.fillWidth: true
                        text: root.libraryBridge.detailTextError
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }
                }

                AppButton {
                    text: qsTranslate("LibraryWidget", "Try again")
                    onClicked: root.libraryBridge.retryReadableText()
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceS
                visible: root.libraryBridge.activeIsText && root.libraryBridge.onlineEnabled
                         && !root.libraryBridge.detailTextLoading
                         && root.libraryBridge.detailTextError.length === 0

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spaceS

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("LibraryWidget", "Text Excerpt from Internet Archive")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }

                    AppButton {
                        visible: root.libraryBridge.detailSourceUrl.length > 0
                        text: qsTranslate("LibraryWidget", "Open raw text")
                        onClicked: root.askOpenUrl(root.libraryBridge.detailSourceUrl)
                    }
                }

                TextEdit {
                    id: excerptEdit
                    Layout.fillWidth: true
                    Layout.preferredHeight: contentHeight
                    Layout.minimumHeight: 40
                    readOnly: true
                    selectByMouse: true
                    persistentSelection: true
                    text: root.libraryBridge.detailText
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    color: Theme.text
                    selectionColor: Theme.accent
                    selectedTextColor: Theme.onAccent
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    activeFocusOnPress: true
                    activeFocusOnTab: true
                    Accessible.role: Accessible.StaticText
                    Accessible.name: qsTranslate("LibraryWidget", "Text Excerpt from Internet Archive")
                }
            }

            PlayerView {
                visible: !root.libraryBridge.activeIsText
                Layout.fillWidth: true
                playerBridge: root.libraryBridge.player
            }
        }
    }

    ConfirmDialog {
        id: linkConfirm

        title: qsTranslate("LibraryWidget", "Open External Link")
        confirmText: qsTranslate("LibraryWidget", "Yes")
        cancelText: qsTranslate("LibraryWidget", "No")
        onConfirmed: root.libraryBridge.openExternalUrl(root.pendingUrl)
    }
}
