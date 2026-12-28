pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root

    spacing: Theme.spaceM
    readonly property var gratitude: MainBridge.gamesBridge.gratitude

    function clockText(seconds) {
        var s = Math.max(0, seconds)
        var mm = Math.floor(s / 60)
        var ss = s % 60
        return (mm < 10 ? "0" + mm : String(mm)) + ":" + (ss < 10 ? "0" + ss : String(ss))
    }

    Connections {
        target: root.gratitude

        function onDraftTextChanged() {
            if (editor.text !== root.gratitude.draftText) {
                editor.text = root.gratitude.draftText
            }
        }
    }

    Component.onCompleted: {
        const restoredDraft = MainBridge.draft("gratitude_draft");
        if (restoredDraft.length > 0 && root.gratitude.draftText.length === 0) {
            root.gratitude.draftText = restoredDraft;
        }
        editor.text = root.gratitude.draftText;
    }

    AppCard {
        id: promptCard
        Layout.fillWidth: true
        implicitHeight: promptColumn.implicitHeight + promptCard.padding * 2

        ColumnLayout {
            id: promptColumn
            anchors.fill: parent
            anchors.margins: promptCard.padding
            spacing: Theme.spaceM

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceM

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("GratitudeJournalWidget", "Today's Gratitude Prompt")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.headingSize
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }

                Text {
                    text: {
                        var parts = root.clockText(root.gratitude.sessionSeconds).split(":")
                        return qsTranslate("GratitudeJournalWidget", "Session: %1:%2").arg(parts[0]).arg(parts[1])
                    }
                    color: Theme.subtext
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                }

                AppButton {
                    text: qsTranslate("GratitudeJournalWidget", "Next Prompt")
                    onClicked: root.gratitude.nextPrompt()
                }
            }

            Text {
                Layout.fillWidth: true
                text: root.gratitude.promptText
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }
        }
    }

    AppTextArea {
        id: editor
        Layout.fillWidth: true
        preferredHeight: 120
        placeholderText: qsTranslate("GratitudeJournalWidget", "Write freely about what you appreciate right now...")
        accessibleText: qsTranslate("GratitudeJournalWidget", "Gratitude entry")
        textFormat: TextEdit.PlainText
        onTextChanged: {
            if (text !== root.gratitude.draftText) {
                root.gratitude.draftText = text
            }
        }
        onEdited: MainBridge.setDraft("gratitude_draft", editor.text)
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        AppButton {
            text: qsTranslate("GratitudeJournalWidget", "Save Entry")
            primary: true
            onClicked: {
                MainBridge.clearDraft("gratitude_draft");
                root.gratitude.saveEntry();
            }
        }

        AppButton {
            visible: root.gratitude.aiEnabled
            text: root.gratitude.reflecting
                  ? qsTranslate("GratitudeJournalWidget", "Reflecting...")
                  : qsTranslate("GratitudeJournalWidget", "Reflect")
            iconSource: "qrc:/icons/ui/sparkle.svg"
            tooltip: qsTranslate("GratitudeJournalWidget", "Ask your local AI companion for a gentle reflection on this entry")
            enabled: !root.gratitude.reflecting
            onClicked: root.gratitude.requestReflection()
        }

        Item {
            Layout.fillWidth: true
        }
    }

    AppCard {
        id: reflectionCard
        visible: root.gratitude.reflectionVisible
        Layout.fillWidth: true
        implicitHeight: reflectionColumn.implicitHeight + reflectionCard.padding * 2

        ColumnLayout {
            id: reflectionColumn
            anchors.fill: parent
            anchors.margins: reflectionCard.padding
            spacing: Theme.spaceM

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceM

                AppIcon {
                    visible: root.gratitude.crisisDetected
                    source: "qrc:/icons/help.svg"
                    color: Theme.peach
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                    Layout.alignment: Qt.AlignTop
                    Accessible.ignored: true
                }

                Text {
                    Layout.fillWidth: true
                    text: root.gratitude.reflectionText
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceS

                AppButton {
                    visible: root.gratitude.reflectionSaveVisible
                    text: root.gratitude.reflectionSaved
                          ? qsTranslate("GratitudeJournalWidget", "Saved")
                          : qsTranslate("GratitudeJournalWidget", "Save reflection")
                    enabled: root.gratitude.reflectionSaveEnabled
                    onClicked: root.gratitude.saveReflection()
                }

                AppButton {
                    text: qsTranslate("GratitudeJournalWidget", "Dismiss")
                    onClicked: root.gratitude.dismissReflection()
                }

                Item {
                    Layout.fillWidth: true
                }

                AppButton {
                    visible: root.gratitude.crisisDetected
                    text: qsTranslate("GratitudeJournalWidget", "Open Support Resources")
                    iconSource: "qrc:/icons/help.svg"
                    onClicked: MainBridge.openSupportDialog()
                }
            }
        }
    }

    Text {
        Layout.fillWidth: true
        text: qsTranslate("GratitudeJournalWidget", "Recent Gratitude Entries")
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.headingSize
        font.weight: Font.DemiBold
        wrapMode: Text.WordWrap
    }

    EmptyState {
        visible: root.gratitude.history.length === 0
        Layout.fillWidth: true
        Layout.topMargin: Theme.spaceM
        message: qsTranslate("GratitudeJournalWidget", "No gratitude entries yet. A small note is a gentle place to start.")
        iconSource: "qrc:/icons/ui/gratitude.svg"
        actionText: qsTranslate("GratitudeJournalWidget", "Write an entry")
        onActionClicked: editor.textArea.forceActiveFocus()
    }

    ColumnLayout {
        visible: root.gratitude.history.length > 0
        Layout.fillWidth: true
        spacing: Theme.spaceM

        Repeater {
            model: root.gratitude.history
            delegate: AppCard {
                id: historyCard
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: historyText.implicitHeight + historyCard.padding * 2

                Text {
                    id: historyText
                    anchors.fill: parent
                    anchors.margins: historyCard.padding
                    text: historyCard.modelData.summary
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                    Accessible.name: text
                }
            }
        }
    }
}
