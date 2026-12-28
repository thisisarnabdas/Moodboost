pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: page

    color: Theme.base

    property string selectedMoodKey: ""
    property string selectedMoodEmoji: ""
    property string selectedMoodLabel: ""
    property bool justSaved: false
    property bool showMoreMoods: false
    property double editingEntryId: 0
    property double deletingEntryId: 0

    readonly property string badgeText: page.selectedMoodKey.length > 0
                                        ? qsTranslate("MoodJournalWidget", "Selected: %1").arg(page.selectedMoodEmoji + " " + page.selectedMoodLabel)
                                        : (page.justSaved
                                           ? qsTranslate("MoodJournalWidget", "Entry saved!")
                                           : qsTranslate("MoodJournalWidget", "Select a mood"))
    readonly property bool badgeActive: page.selectedMoodKey.length > 0 || page.justSaved
    readonly property string reflectionDisplayText: MainBridge.journalBridge.reflectionLoading
                                                    ? qsTranslate("MoodJournalWidget", "Generating gentle reflection locally...")
                                                    : (MainBridge.journalBridge.reflectionError.length > 0
                                                       ? qsTranslate("MoodJournalWidget", "Could not generate reflection: %1").arg(MainBridge.journalBridge.reflectionError)
                                                       : MainBridge.journalBridge.reflectionText)

    function selectMood(mood) {
        page.selectedMoodKey = mood.key;
        page.selectedMoodEmoji = mood.emoji;
        page.selectedMoodLabel = mood.label;
        page.justSaved = false;
    }

    function resetLocalState() {
        page.selectedMoodKey = "";
        page.selectedMoodEmoji = "";
        page.selectedMoodLabel = "";
        page.justSaved = false;
        page.showMoreMoods = false;
        toggleMoreButton.checked = false;
        noteArea.text = "";
        page.editingEntryId = 0;
        page.deletingEntryId = 0;
        selectMoodDialog.close();
        editDialog.close();
        deleteDialog.close();
    }

    function closeDialogs() {
        selectMoodDialog.close();
        editDialog.close();
        deleteDialog.close();
    }

    function openEditDialog(entry) {
        page.editingEntryId = entry.id;
        const moods = MainBridge.journalBridge.allMoods;
        let index = 0;
        for (let i = 0; i < moods.length; ++i) {
            if (moods[i].key === entry.moodKey) {
                index = i;
                break;
            }
        }
        editMoodCombo.currentIndex = index;
        editNoteArea.text = entry.note;
        editDialog.open();
    }

    function openDeleteDialog(entry) {
        page.deletingEntryId = entry.id;
        deleteDialog.open();
    }

    Connections {
        target: MainBridge.journalBridge
        function onEntrySaved() {
            noteArea.text = "";
            MainBridge.clearDraft("mood_journal_note");
            page.selectedMoodKey = "";
            page.selectedMoodEmoji = "";
            page.selectedMoodLabel = "";
            page.justSaved = true;
        }
    }

    Connections {
        target: MainBridge
        function onScreenChanged() {
            if (MainBridge.unlocked) {
                MainBridge.journalBridge.refreshView();
            } else {
                page.resetLocalState();
            }
        }
    }

    Component.onCompleted: {
        const restoredDraft = MainBridge.draft("mood_journal_note");
        if (restoredDraft.length > 0) {
            noteArea.text = restoredDraft;
        }
        MainBridge.journalBridge.refreshView();
    }

    PageScroll {
        anchors.fill: parent

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceL

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceS

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("MoodJournalWidget", "Mood Journal")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.titleSize
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("MoodJournalWidget", "Record how you feel, add private reflections, and review your emotional timeline.")
                    color: Theme.subtext
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                }
            }

            // Mood logger
            AppCard {
                id: loggerCard

                Layout.fillWidth: true
                implicitHeight: loggerLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: loggerLayout
                    anchors.fill: parent
                    anchors.margins: loggerCard.padding
                    spacing: Theme.spaceM

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.spaceS

                            Text {
                                Layout.fillWidth: true
                                text: qsTranslate("MoodJournalWidget", "How are you feeling right now?")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.headingSize
                                font.weight: Font.DemiBold
                                wrapMode: Text.WordWrap
                            }

                            AppButton {
                                id: toggleMoreButton
                                checkable: true
                                text: page.showMoreMoods
                                      ? qsTranslate("MoodJournalWidget", "Show fewer emotions")
                                      : qsTranslate("MoodJournalWidget", "Show more emotions")
                                accessibleText: qsTranslate("MoodJournalWidget", "Show more emotions")
                                onToggled: page.showMoreMoods = checked
                            }
                        }

                        Rectangle {
                            Layout.alignment: Qt.AlignLeft
                            implicitWidth: badgeLabel.implicitWidth + Theme.spaceL
                            implicitHeight: badgeLabel.implicitHeight + Theme.spaceM
                            radius: Theme.inputRadius
                            color: page.badgeActive ? Theme.accentSoft : Theme.alpha(Theme.surface1, 0.35)
                            border.width: 1
                            border.color: page.badgeActive ? Theme.accent : Theme.surface1
                            Behavior on color { ColorAnimation { duration: Theme.durationFast } }

                            Text {
                                id: badgeLabel
                                anchors.centerIn: parent
                                text: page.badgeText
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.bodySize
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        GridLayout {
                            Layout.fillWidth: true
                            columns: 5
                            columnSpacing: Theme.spaceS
                            rowSpacing: Theme.spaceS

                            Repeater {
                                model: MainBridge.journalBridge.primaryMoods

                                delegate: AppButton {
                                    required property var modelData

                                    Layout.fillWidth: true
                                    selected: page.selectedMoodKey === modelData.key
                                    moodCell: true
                                    emoji: modelData.emoji
                                    text: modelData.label
                                    accessibleText: qsTranslate("MoodJournalWidget", "Mood: %1").arg(modelData.label)
                                    onClicked: page.selectMood(modelData)
                                }
                            }
                        }

                        GridLayout {
                            visible: page.showMoreMoods
                            Layout.fillWidth: true
                            columns: 5
                            columnSpacing: Theme.spaceS
                            rowSpacing: Theme.spaceS

                            Repeater {
                                model: MainBridge.journalBridge.secondaryMoods

                                delegate: AppButton {
                                    required property var modelData

                                    Layout.fillWidth: true
                                    selected: page.selectedMoodKey === modelData.key
                                    moodCell: true
                                    emoji: modelData.emoji
                                    text: modelData.label
                                    accessibleText: qsTranslate("MoodJournalWidget", "Mood: %1").arg(modelData.label)
                                    onClicked: page.selectMood(modelData)
                                }
                            }
                        }
                    }

                    AppTextArea {
                        id: noteArea

                        Layout.fillWidth: true
                        preferredHeight: 92
                        placeholderText: qsTranslate("MoodJournalWidget", "Write about what's on your mind (optional)...")
                        accessibleText: qsTranslate("MoodJournalWidget", "Journal note")
                        onEdited: MainBridge.setDraft("mood_journal_note", noteArea.text)
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppButton {
                            visible: MainBridge.journalBridge.canReflect
                            enabled: !MainBridge.journalBridge.reflectionLoading
                            text: qsTranslate("MoodJournalWidget", "Reflect with Local AI")
                            accessibleText: qsTranslate("MoodJournalWidget", "Generate optional AI reflection for your last entry")
                            onClicked: MainBridge.journalBridge.reflect()
                        }

                        Item { Layout.fillWidth: true }

                        AppButton {
                            id: saveEntryButton
                            primary: true
                            text: qsTranslate("MoodJournalWidget", "Save Entry")
                            accessibleText: qsTranslate("MoodJournalWidget", "Save mood journal entry")
                            onClicked: {
                                if (page.selectedMoodKey.length === 0) {
                                    selectMoodDialog.open();
                                    return;
                                }
                                MainBridge.journalBridge.saveEntry(page.selectedMoodKey, noteArea.text);
                            }
                        }
                    }
                }
            }

            // Optional AI reflection card
            AppCard {
                id: reflectionCard

                visible: MainBridge.journalBridge.reflectionVisible
                Layout.fillWidth: true
                implicitHeight: reflectionLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: reflectionLayout
                    anchors.fill: parent
                    anchors.margins: reflectionCard.padding
                    spacing: Theme.spaceS

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("MoodJournalWidget", "Private Local Reflection")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.headingSize
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }

                    AppProgressBar {
                        visible: MainBridge.journalBridge.reflectionLoading
                        Layout.fillWidth: true
                        indeterminate: true
                        accessibleText: qsTranslate("MoodJournalWidget", "Generating gentle reflection locally...")
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        text: page.reflectionDisplayText
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppButton {
                            text: MainBridge.journalBridge.reflectionSaved
                                  ? qsTranslate("MoodJournalWidget", "Saved")
                                  : qsTranslate("MoodJournalWidget", "Save reflection")
                            accessibleText: qsTranslate("MoodJournalWidget", "Save reflection to entry")
                            enabled: MainBridge.journalBridge.canSaveReflection
                            onClicked: MainBridge.journalBridge.saveReflection()
                        }

                        AppButton {
                            visible: MainBridge.journalBridge.crisisDetected
                            text: qsTranslate("MoodJournalWidget", "Open Support Resources")
                            accessibleText: qsTranslate("MoodJournalWidget", "Open support resources")
                            onClicked: MainBridge.openSupportDialog()
                        }

                        Item { Layout.fillWidth: true }

                        AppButton {
                            text: qsTranslate("MoodJournalWidget", "Dismiss")
                            accessibleText: qsTranslate("MoodJournalWidget", "Dismiss reflection")
                            onClicked: MainBridge.journalBridge.dismissReflection()
                        }
                    }
                }
            }

            // Journal history
            AppCard {
                id: historyCard

                Layout.fillWidth: true
                implicitHeight: historyLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: historyLayout
                    anchors.fill: parent
                    anchors.margins: historyCard.padding
                    spacing: Theme.spaceM

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            text: qsTranslate("MoodJournalWidget", "Journal History")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.headingSize
                            font.weight: Font.DemiBold
                        }

                        Item { Layout.fillWidth: true }

                        Text {
                            Layout.fillWidth: true
                            Layout.maximumWidth: 320
                            horizontalAlignment: Text.AlignRight
                            text: qsTranslate("MoodJournalWidget", "Right-click an entry to edit or delete")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.smallSize
                            wrapMode: Text.WordWrap
                        }
                    }

                    EmptyState {
                        visible: MainBridge.journalBridge.entries.length === 0
                        Layout.fillWidth: true
                        message: qsTranslate("MoodJournalWidget", "No journal entries yet. Log how you feel above to start your private timeline.")
                        iconSource: "qrc:/icons/journal.svg"
                        actionText: qsTranslate("MoodJournalWidget", "Write an entry")
                        onActionClicked: noteArea.textArea.forceActiveFocus()
                    }

                    ListView {
                        reuseItems: true
                        id: historyList

                        visible: MainBridge.journalBridge.entries.length > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(Math.max(contentHeight, 40), 480)
                        clip: true
                        spacing: Theme.spaceS
                        interactive: contentHeight > height
                        boundsBehavior: Flickable.StopAtBounds
                        model: MainBridge.journalBridge.entries
                        ScrollBar.vertical: ScrollBar {
                            policy: historyList.contentHeight > historyList.height
                                    ? ScrollBar.AsNeeded
                                    : ScrollBar.AlwaysOff
                        }
                        Accessible.role: Accessible.List
                        Accessible.name: qsTranslate("MoodJournalWidget", "Mood journal history")

                        delegate: Rectangle {
                            id: entryRow
                            required property var modelData

                            width: ListView.view ? ListView.view.width : 0
                            height: entryLayout.implicitHeight + Theme.spaceM * 2
                            radius: 10
                            color: Theme.mantle
                            border.width: 1
                            border.color: Theme.alpha(Theme.surface1, 0.55)

                            ColumnLayout {
                                id: entryLayout
                                anchors.fill: parent
                                anchors.margins: Theme.spaceM
                                spacing: Theme.spaceS

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.spaceS

                                    Text {
                                        text: entryRow.modelData.emoji
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.headingSize
                                    }

                                    Text {
                                        text: entryRow.modelData.label
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.bodySize
                                        font.weight: Font.DemiBold
                                    }

                                    Item { Layout.fillWidth: true }

                                    Text {
                                        text: entryRow.modelData.dateTimeText
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.smallSize
                                    }

                                    AppButton {
                                        id: entryMenuButton
                                        text: qsTranslate("MoodJournalWidget", "More actions")
                                        tooltip: qsTranslate("MoodJournalWidget", "More actions")
                                        accessibleText: qsTranslate("MoodJournalWidget", "More actions")
                                        onClicked: entryMenu.popup(entryMenuButton, 0, entryMenuButton.height)
                                    }
                                }

                                Text {
                                    Layout.fillWidth: true
                                    visible: text.length > 0
                                    text: entryRow.modelData.note
                                    color: Theme.text
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.bodySize
                                    wrapMode: Text.WordWrap
                                }

                                Text {
                                    Layout.fillWidth: true
                                    visible: entryRow.modelData.reflection.length > 0
                                    text: qsTranslate("MoodJournalWidget", "Reflection: %1").arg(entryRow.modelData.reflection)
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.bodySize
                                    font.italic: true
                                    wrapMode: Text.WordWrap
                                }
                            }

                            MouseArea {
                                anchors.fill: parent
                                acceptedButtons: Qt.RightButton
                                onClicked: function(mouse) {
                                    entryMenu.popup(entryRow, mouse.x, mouse.y);
                                }
                            }

                            AppMenu {
                                id: entryMenu

                                Action {
                                    text: qsTranslate("MoodJournalWidget", "Edit Entry")
                                    onTriggered: page.openEditDialog(entryRow.modelData)
                                }

                                Action {
                                    text: qsTranslate("MoodJournalWidget", "Delete Entry")
                                    onTriggered: page.openDeleteDialog(entryRow.modelData)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    AppDialog {
        id: selectMoodDialog

        title: qsTranslate("MoodJournalWidget", "Select a Mood")
        preferredWidth: 420

        Text {
            Layout.fillWidth: true
            text: qsTranslate("MoodJournalWidget", "Please click one of the mood buttons above before saving.")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
        }
    }

    AppDialog {
        id: editDialog

        title: qsTranslate("MoodJournalWidget", "Edit Mood Entry")
        preferredWidth: 480

        Text {
            Layout.fillWidth: true
            text: qsTranslate("MoodJournalWidget", "Mood:")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
        }

        AppComboBox {
            id: editMoodCombo

            Layout.fillWidth: true
            accessibleText: qsTranslate("MoodJournalWidget", "Select mood")
            model: MainBridge.journalBridge.moodChoices
        }

        Text {
            Layout.fillWidth: true
            text: qsTranslate("MoodJournalWidget", "Note:")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
        }

        AppTextArea {
            id: editNoteArea

            Layout.fillWidth: true
            preferredHeight: 120
            accessibleText: qsTranslate("MoodJournalWidget", "Edit mood note")
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Item { Layout.fillWidth: true }

            AppButton {
                text: qsTranslate("MoodJournalWidget", "Cancel")
                onClicked: editDialog.close()
            }

            AppButton {
                primary: true
                text: qsTranslate("MoodJournalWidget", "Save")
                onClicked: {
                    const moods = MainBridge.journalBridge.allMoods;
                    const index = editMoodCombo.currentIndex;
                    if (index >= 0 && index < moods.length) {
                        MainBridge.journalBridge.editEntry(page.editingEntryId, moods[index].key, editNoteArea.text);
                    }
                    editDialog.close();
                }
            }
        }
    }

    AppDialog {
        id: deleteDialog

        title: qsTranslate("MoodJournalWidget", "Delete Mood Entry")
        preferredWidth: 460

        Text {
            Layout.fillWidth: true
            text: qsTranslate("MoodJournalWidget", "Delete this mood entry permanently from your encrypted vault?")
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
                text: qsTranslate("MoodJournalWidget", "Cancel")
                onClicked: deleteDialog.close()
            }

            AppButton {
                danger: true
                text: qsTranslate("MoodJournalWidget", "Delete")
                onClicked: {
                    MainBridge.journalBridge.deleteEntry(page.deletingEntryId);
                    deleteDialog.close();
                }
            }
        }
    }
}
