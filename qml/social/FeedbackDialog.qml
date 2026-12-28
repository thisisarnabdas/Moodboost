pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs

AppDialog {
    id: root

    readonly property FeedbackBridge bridge: MainBridge.feedbackBridge
    property int rating: 5

    component StarButton: AppButton {
        id: starButton
        property int stars: 1

        iconSource: starButton.stars <= root.rating
                    ? "qrc:/icons/ui/star_filled.svg"
                    : "qrc:/icons/ui/star_empty.svg"
        tooltip: qsTranslate("FeedbackDialog", "Rate %1 out of 5 stars").arg(starButton.stars)
        accessibleText: qsTranslate("FeedbackDialog", "Rate %1 out of 5 stars").arg(starButton.stars)
        selected: starButton.stars <= root.rating
        onClicked: root.rating = starButton.stars
    }

    title: qsTranslate("FeedbackDialog", "Share Your Feedback")
    subtitle: qsTranslate("FeedbackDialog", "Feedback is stored locally inside your encrypted vault unless you choose to export or email it.")
    preferredWidth: 560

    onAboutToShow: {
        root.bridge.reset();
        categoryCombo.currentIndex = 0;
        root.rating = 5;
        messageArea.text = "";
        plaintextWarning.close();
        exportFileDialog.close();
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        Text {
            Layout.preferredWidth: 96
            text: qsTranslate("FeedbackDialog", "Category:")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
        }

        AppComboBox {
            id: categoryCombo
            Layout.fillWidth: true
            model: [
                qsTranslate("FeedbackDialog", "General"),
                qsTranslate("FeedbackDialog", "Bug"),
                qsTranslate("FeedbackDialog", "Suggestion")
            ]
            accessibleText: qsTranslate("FeedbackDialog", "Feedback category")
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceS

        Text {
            Layout.preferredWidth: 96
            text: qsTranslate("FeedbackDialog", "Rating:")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
        }

        StarButton { stars: 1 }
        StarButton { stars: 2 }
        StarButton { stars: 3 }
        StarButton { stars: 4 }
        StarButton { stars: 5 }

        Item { Layout.fillWidth: true }

        Text {
            text: qsTranslate("FeedbackDialog", "%1 / 5").arg(root.rating)
            color: Theme.alpha(Theme.text, 0.8)
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceS

        Text {
            Layout.fillWidth: true
            text: qsTranslate("FeedbackDialog", "Message:")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
        }

        AppTextArea {
            id: messageArea
            Layout.fillWidth: true
            preferredHeight: 140
            placeholderText: qsTranslate("FeedbackDialog", "Tell us what works well or what could be improved...")
            accessibleText: qsTranslate("FeedbackDialog", "Feedback message")
        }
    }

    AppCard {
        id: statusCard
        visible: root.bridge.statusMessage.length > 0
        Layout.fillWidth: true
        implicitHeight: statusRow.implicitHeight + statusCard.padding * 2
        color: root.bridge.statusIsError ? Theme.redSoft : Theme.accentSoft

        RowLayout {
            id: statusRow
            anchors.fill: parent
            anchors.margins: statusCard.padding
            spacing: Theme.spaceS

            AppIcon {
                source: root.bridge.statusIsError ? "qrc:/icons/help.svg" : "qrc:/icons/ui/sparkle.svg"
                color: root.bridge.statusIsError ? Theme.red : Theme.accent
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
                Layout.alignment: Qt.AlignTop
                Accessible.ignored: true
            }

            Text {
                Layout.fillWidth: true
                text: root.bridge.statusMessage
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
                Accessible.role: Accessible.StaticText
                Accessible.name: root.bridge.statusMessage
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceS

        AppButton {
            text: qsTranslate("FeedbackDialog", "Export as text…")
            accessibleText: qsTranslate("FeedbackDialog", "Export feedback as plain text")
            onClicked: plaintextWarning.open()
        }

        AppButton {
            text: qsTranslate("FeedbackDialog", "Send by email…")
            accessibleText: qsTranslate("FeedbackDialog", "Send feedback by email")
            onClicked: root.bridge.sendByEmail(categoryCombo.currentText, root.rating, messageArea.text)
        }

        Item { Layout.fillWidth: true }

        AppButton {
            text: qsTranslate("FeedbackDialog", "Close")
            quiet: true
            accessibleText: qsTranslate("FeedbackDialog", "Close feedback dialog")
            onClicked: root.close()
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceS

        Item { Layout.fillWidth: true }

        AppButton {
            text: qsTranslate("FeedbackDialog", "Save to Vault")
            primary: true
            accessibleText: qsTranslate("FeedbackDialog", "Save feedback to encrypted vault")
            onClicked: {
                if (root.bridge.saveFeedback(categoryCombo.currentText, root.rating, messageArea.text)) {
                    messageArea.text = "";
                } else {
                    messageArea.textArea.forceActiveFocus();
                }
            }
        }
    }

    AppDialog {
        id: plaintextWarning
        title: qsTranslate("FeedbackDialog", "Plaintext Export Warning")
        preferredWidth: 460

        Text {
            Layout.fillWidth: true
            text: qsTranslate("FeedbackDialog", "Exported feedback will be written as an unencrypted plain-text file on disk. Do you want to continue?")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Item { Layout.fillWidth: true }

            AppButton {
                text: qsTranslate("FeedbackDialog", "Cancel")
                quiet: true
                onClicked: plaintextWarning.close()
            }

            AppButton {
                text: qsTranslate("FeedbackDialog", "Export as Text")
                primary: true
                onClicked: {
                    plaintextWarning.close();
                    exportFileDialog.open();
                }
            }
        }
    }

    FileDialog {
        id: exportFileDialog
        title: qsTranslate("FeedbackDialog", "Export Feedback as Text")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "txt"
        nameFilters: [
            qsTranslate("FeedbackDialog", "Text Files (*.txt)"),
            qsTranslate("FeedbackDialog", "All Files (*)")
        ]
        onAccepted: {
            const path = MainBridge.localPath(exportFileDialog.selectedFile);
            root.bridge.exportPlaintext(path, categoryCombo.currentText, root.rating, messageArea.text);
        }
    }
}
