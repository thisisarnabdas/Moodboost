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
    property Item quickNoteItem: null
    property Item toggleMoreButtonItem: null

    readonly property string greetingText: MainBridge.homeBridge.displayName.length > 0
                                           ? qsTranslate("HomeWidget", "Welcome, %1").arg(MainBridge.homeBridge.displayName)
                                           : qsTranslate("HomeWidget", "Welcome")
    readonly property string badgeText: page.selectedMoodKey.length > 0
                                        ? qsTranslate("HomeWidget", "Selected: %1").arg(page.selectedMoodEmoji + " " + page.selectedMoodLabel)
                                        : (page.justSaved
                                           ? qsTranslate("HomeWidget", "Mood saved!")
                                           : qsTranslate("HomeWidget", "Select a mood"))
    readonly property bool badgeActive: page.selectedMoodKey.length > 0 || page.justSaved
    readonly property string suggestionsBadgeText: MainBridge.homeBridge.suggestionsMoodEmoji.length > 0
                                                   ? qsTranslate("HomeWidget", "Based on: %1 %2").arg(MainBridge.homeBridge.suggestionsMoodEmoji).arg(MainBridge.homeBridge.suggestionsMoodLabel)
                                                   : qsTranslate("HomeWidget", "General wellness")
    readonly property string suggestionsStatusText: {
        switch (MainBridge.homeBridge.suggestionsState) {
        case "disabled":
            return qsTranslate("HomeWidget", "Internet Archive suggestions are turned off in Settings. Enable Internet Archive in Profile & Settings for automatic mood-based picks.");
        case "loading":
            return qsTranslate("HomeWidget", "Loading books, songs, speeches & videos for your mood from archive.org…");
        case "failed":
            return qsTranslate("HomeWidget", "You appear to be offline. Connect to the internet for live mood-based books, songs, and videos (%1).").arg(MainBridge.homeBridge.suggestionsError);
        case "empty":
            return qsTranslate("HomeWidget", "No suggestions returned right now. Click Refresh or open the Wellness Library to search archive.org.");
        case "ready":
            return qsTranslate("HomeWidget", "Click any book, song, speech, or video below to read or play it directly in the Wellness Library.");
        default:
            return qsTranslate("HomeWidget", "Books, quotes, songs, motivational speeches, and calming videos tailored to your latest mood from archive.org.");
        }
    }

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
        if (page.toggleMoreButtonItem) {
            page.toggleMoreButtonItem.checked = false;
        }
        if (page.quickNoteItem) {
            page.quickNoteItem.text = "";
        }
        selectMoodDialog.close();
    }

    function closeDialogs() {
        selectMoodDialog.close();
    }

    component StreakStatTile: Rectangle {
        id: statTile

        required property string labelText
        required property string valueText
        required property string emoji

        Layout.fillWidth: true
        implicitHeight: statRow.implicitHeight + Theme.spaceM
        radius: 12
        color: Theme.alpha(Theme.surface1, 0.32)
        border.width: 1
        border.color: Theme.alpha(Theme.surface1, 0.72)

        RowLayout {
            id: statRow
            anchors.fill: parent
            anchors.leftMargin: Theme.spaceM
            anchors.rightMargin: Theme.spaceM
            anchors.topMargin: Theme.spaceS
            anchors.bottomMargin: Theme.spaceS
            spacing: Theme.spaceS

            Text {
                text: statTile.emoji
                font.pixelSize: 20
                Layout.alignment: Qt.AlignVCenter
                Accessible.ignored: true
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0

                Text {
                    Layout.fillWidth: true
                    text: statTile.labelText
                    color: Theme.subtext
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.smallSize
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    text: statTile.valueText
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.headingSize
                    font.weight: Font.DemiBold
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                }
            }
        }
    }

    component QuickAccessCard: AppCard {
        id: quickCard

        required property string titleText
        required property string subtitleText
        required property string actionText
        signal activated()

        Layout.fillWidth: true
        Layout.fillHeight: true
        implicitHeight: quickLayout.implicitHeight + padding * 2
        padding: Theme.spaceM

        ColumnLayout {
            id: quickLayout
            anchors.fill: parent
            anchors.margins: quickCard.padding
            spacing: Theme.spaceS

            Text {
                Layout.fillWidth: true
                text: quickCard.titleText
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.headingSize
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }

            Text {
                Layout.fillWidth: true
                Layout.fillHeight: true
                text: quickCard.subtitleText
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            AppButton {
                Layout.alignment: Qt.AlignLeft
                text: quickCard.actionText
                accessibleText: quickCard.titleText
                onClicked: quickCard.activated()
            }
        }
    }

    Connections {
        target: MainBridge.homeBridge
        function onMoodSaved() {
            if (page.quickNoteItem) {
                page.quickNoteItem.text = "";
            }
            MainBridge.clearDraft("home_quick_note");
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
                MainBridge.homeBridge.refreshDashboard();
            } else {
                page.resetLocalState();
            }
        }
    }

    Component.onCompleted: {
        MainBridge.homeBridge.refreshDashboard();
    }


    SectionListView {
        anchors.fill: parent
        sections: [
            greetingSection,
            affirmationSection,
            supportBannerSection,
            moodSection,
            suggestionsSection,
            streakSection,
            quickAccessSection
        ]

        Component {
            id: greetingSection
            ColumnLayout {
                spacing: Theme.spaceS

                Text {
                    Layout.fillWidth: true
                    text: page.greetingText
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.titleSize
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    text: MainBridge.homeBridge.dateText
                    color: Theme.subtext
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                }
            }
        }

        Component {
            id: affirmationSection
            AppCard {
                id: affirmationCard

                implicitHeight: affirmationLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: affirmationLayout
                    anchors.fill: parent
                    anchors.margins: affirmationCard.padding
                    spacing: Theme.spaceM

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("HomeWidget", "Daily Affirmation")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.headingSize
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        AppButton {
                            text: qsTranslate("HomeWidget", "Refresh")
                            accessibleText: qsTranslate("HomeWidget", "Refresh daily affirmation")
                            enabled: !MainBridge.homeBridge.affirmationBusy
                            onClicked: MainBridge.homeBridge.refreshAffirmation()
                        }
                    }

                    AppProgressBar {
                        visible: MainBridge.homeBridge.affirmationBusy
                        Layout.fillWidth: true
                        indeterminate: true
                        accessibleText: qsTranslate("HomeWidget", "Refreshing affirmation")
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: text.length > 0
                        text: MainBridge.homeBridge.affirmationText
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.headingSize
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        Layout.fillWidth: true
                        text: MainBridge.homeBridge.affirmationFromAi
                              ? qsTranslate("HomeWidget", "Generated locally on your device")
                              : qsTranslate("HomeWidget", "Curated daily affirmation")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }

        Component {
            id: supportBannerSection
            AppCard {
                id: supportBanner

                visible: MainBridge.homeBridge.supportBannerVisible
                implicitHeight: supportBannerLayout.implicitHeight + padding * 2
                padding: Theme.spaceM
                color: Theme.alpha(Theme.accent, 0.10)

                RowLayout {
                    id: supportBannerLayout
                    anchors.fill: parent
                    anchors.margins: supportBanner.padding
                    spacing: Theme.spaceM

                    AppIcon {
                        source: "qrc:/icons/help.svg"
                        color: Theme.accent
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                        Layout.alignment: Qt.AlignTop
                        Accessible.ignored: true
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("HomeWidget", "We noticed things have felt heavy over the last few days. Gentle support resources and calming exercises are available whenever you need them.")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.spaceS

                            AppButton {
                                text: qsTranslate("HomeWidget", "Support Resources")
                                accessibleText: qsTranslate("HomeWidget", "Open support resources")
                                onClicked: MainBridge.openSupportDialog()
                            }

                            AppButton {
                                text: qsTranslate("HomeWidget", "Breathing Exercise")
                                accessibleText: qsTranslate("HomeWidget", "Open breathing exercise")
                                onClicked: MainBridge.requestBreathingTool()
                            }

                            Item { Layout.fillWidth: true }

                            AppButton {
                                text: qsTranslate("HomeWidget", "Dismiss")
                                accessibleText: qsTranslate("HomeWidget", "Dismiss support check-in banner")
                                onClicked: MainBridge.homeBridge.dismissSupportBanner()
                            }
                        }
                    }
                }
            }
        }

        Component {
            id: moodSection
            AppCard {
                id: moodCard

                implicitHeight: moodLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: moodLayout
                    anchors.fill: parent
                    anchors.margins: moodCard.padding
                    spacing: Theme.spaceM

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.spaceS

                            Text {
                                Layout.fillWidth: true
                                text: qsTranslate("HomeWidget", "Quick Mood Check-In")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.headingSize
                                font.weight: Font.DemiBold
                                wrapMode: Text.WordWrap
                            }

                            AppButton {
                                id: toggleMoreButton
                                Component.onCompleted: page.toggleMoreButtonItem = toggleMoreButton
                                Component.onDestruction: {
                                    if (page.toggleMoreButtonItem === toggleMoreButton) {
                                        page.toggleMoreButtonItem = null
                                    }
                                }
                                checkable: true
                                text: page.showMoreMoods
                                      ? qsTranslate("HomeWidget", "Show fewer emotions")
                                      : qsTranslate("HomeWidget", "Show more emotions")
                                accessibleText: qsTranslate("HomeWidget", "Toggle additional emotions")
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
                                model: MainBridge.homeBridge.primaryMoods

                                delegate: AppButton {
                                    id: primaryMoodButton
                                    required property var modelData

                                    Layout.fillWidth: true
                                    selected: page.selectedMoodKey === modelData.key
                                    moodCell: true
                                    emoji: modelData.emoji
                                    text: modelData.label
                                    accessibleText: qsTranslate("HomeWidget", "Mood: %1").arg(modelData.label)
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
                                model: MainBridge.homeBridge.secondaryMoods

                                delegate: AppButton {
                                    id: secondaryMoodButton
                                    required property var modelData

                                    Layout.fillWidth: true
                                    selected: page.selectedMoodKey === modelData.key
                                    moodCell: true
                                    emoji: modelData.emoji
                                    text: modelData.label
                                    accessibleText: qsTranslate("HomeWidget", "Mood: %1").arg(modelData.label)
                                    onClicked: page.selectMood(modelData)
                                }
                            }
                        }
                    }

                    AppTextArea {
                        id: quickNote
                        objectName: "moodboostQuickNote"

                        Layout.fillWidth: true
                        preferredHeight: 74
                        placeholderText: qsTranslate("HomeWidget", "Add an optional quick note...")
                        accessibleText: qsTranslate("HomeWidget", "Quick mood note")
                        onEdited: MainBridge.setDraft("home_quick_note", quickNote.text)
                        Component.onCompleted: {
                            page.quickNoteItem = quickNote
                            const restoredDraft = MainBridge.draft("home_quick_note")
                            if (restoredDraft.length > 0) {
                                quickNote.text = restoredDraft
                            }
                        }
                        Component.onDestruction: {
                            if (page.quickNoteItem === quickNote) {
                                page.quickNoteItem = null
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true

                        Item { Layout.fillWidth: true }

                        AppButton {
                            id: saveMoodButton
                            primary: true
                            text: qsTranslate("HomeWidget", "Save Mood")
                            accessibleText: qsTranslate("HomeWidget", "Save quick mood entry")
                            onClicked: {
                                if (page.selectedMoodKey.length === 0) {
                                    selectMoodDialog.open();
                                    return;
                                }
                                MainBridge.homeBridge.logQuickMood(page.selectedMoodKey, quickNote.text);
                            }
                        }
                    }
                }
            }
        }

        Component {
            id: suggestionsSection
            AppCard {
                id: suggestionsCard

                implicitHeight: suggestionsLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: suggestionsLayout
                    anchors.fill: parent
                    anchors.margins: suggestionsCard.padding
                    spacing: Theme.spaceM

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("HomeWidget", "Suggested for Your Mood (Internet Archive)")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.headingSize
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        AppButton {
                            text: qsTranslate("HomeWidget", "Refresh")
                            accessibleText: qsTranslate("HomeWidget", "Refresh mood-based suggestions from archive.org")
                            enabled: !MainBridge.homeBridge.suggestionsBusy
                            onClicked: MainBridge.homeBridge.refreshSuggestions()
                        }

                        AppButton {
                            text: qsTranslate("HomeWidget", "Browse Library")
                            accessibleText: qsTranslate("HomeWidget", "Open Internet Archive Wellness Library")
                            onClicked: MainBridge.navigateTo(3)
                        }
                    }

                    Rectangle {
                        implicitWidth: suggestionsBadgeLabel.implicitWidth + Theme.spaceM
                        implicitHeight: suggestionsBadgeLabel.implicitHeight + Theme.spaceS
                        radius: Theme.inputRadius
                        color: Theme.alpha(Theme.surface1, 0.35)
                        border.width: 1
                        border.color: Theme.surface1

                        Text {
                            id: suggestionsBadgeLabel
                            anchors.centerIn: parent
                            text: page.suggestionsBadgeText
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: page.suggestionsStatusText
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }

                    ColumnLayout {
                        id: suggestionsList

                        visible: MainBridge.homeBridge.suggestionsState === "ready"
                        Layout.fillWidth: true
                        spacing: Theme.spaceS
                        Accessible.role: Accessible.List
                        Accessible.name: qsTranslate("HomeWidget", "Automatic mood-based Internet Archive suggestions")

                        Repeater {
                            model: MainBridge.homeBridge.suggestions

                            delegate: Rectangle {
                                id: suggestionRow
                                required property int index
                                required property string badge
                                required property string title
                                required property string description
                                required property string thumbEmoji
                                required property string thumbnail

                                Layout.fillWidth: true
                                implicitHeight: Math.max(Theme.buttonMinHeight, suggestionLayout.implicitHeight + Theme.spaceS * 2)
                                radius: Theme.buttonRadius
                                color: suggestionMouse.pressed
                                       ? Theme.surface2
                                       : (suggestionMouse.containsMouse ? Theme.surface1 : Theme.alpha(Theme.surface1, 0.35))
                                border.width: 1
                                border.color: suggestionRow.activeFocus ? Theme.accent : Theme.alpha(Theme.surface1, 0.55)
                                activeFocusOnTab: true
                                Accessible.role: Accessible.Button
                                Accessible.name: suggestionRow.badge + " " + suggestionRow.title
                                Accessible.description: suggestionRow.description.length > 0 ? suggestionRow.description : ""
                                ToolTip.visible: suggestionMouse.containsMouse && suggestionRow.description.length > 0
                                ToolTip.text: suggestionRow.description
                                ToolTip.delay: 500

                                Behavior on color { ColorAnimation { duration: Theme.durationFast } }

                                Keys.onPressed: function(event) {
                                    if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) {
                                        MainBridge.homeBridge.openSuggestion(suggestionRow.index);
                                        event.accepted = true;
                                    }
                                }

                                RowLayout {
                                    id: suggestionLayout
                                    anchors.fill: parent
                                    anchors.leftMargin: Theme.spaceM
                                    anchors.rightMargin: Theme.spaceM
                                    anchors.topMargin: Theme.spaceS
                                    anchors.bottomMargin: Theme.spaceS
                                    spacing: 10

                                    Rectangle {
                                        Layout.preferredWidth: 56
                                        Layout.preferredHeight: 56
                                        Layout.alignment: Qt.AlignVCenter
                                        radius: 10
                                        color: Theme.surface2
                                        border.color: Theme.surface1
                                        border.width: 1
                                        Accessible.ignored: true

                                        Text {
                                            anchors.centerIn: parent
                                            text: suggestionRow.thumbEmoji
                                            font.pixelSize: 24
                                        }

                                        Image {
                                            anchors.fill: parent
                                            anchors.margins: 1
                                            source: suggestionRow.thumbnail
                                            fillMode: Image.PreserveAspectCrop
                                            sourceSize: Qt.size(54, 54)
                                            asynchronous: true
                                            cache: true
                                            visible: status === Image.Ready
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.alignment: Qt.AlignVCenter
                                        spacing: 2

                                        Text {
                                            text: suggestionRow.badge
                                            color: Theme.accent
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 11
                                            font.bold: true
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: suggestionRow.title
                                            color: Theme.text
                                            font.family: Theme.fontFamily
                                            font.pixelSize: 14
                                            wrapMode: Text.WordWrap
                                            maximumLineCount: 2
                                            elide: Text.ElideRight
                                        }
                                    }

                                    Text {
                                        text: "›"
                                        color: Theme.accent
                                        font.pixelSize: 16
                                        Layout.alignment: Qt.AlignVCenter
                                        Accessible.ignored: true
                                    }
                                }

                                Rectangle {
                                    visible: suggestionRow.activeFocus
                                    anchors.fill: parent
                                    anchors.margins: -3
                                    radius: Theme.buttonRadius + 3
                                    color: "transparent"
                                    border.width: Theme.focusRingWidth
                                    border.color: Theme.accent
                                    z: 2
                                }

                                MouseArea {
                                    id: suggestionMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onPressed: suggestionRow.forceActiveFocus()
                                    onClicked: MainBridge.homeBridge.openSuggestion(suggestionRow.index)
                                }
                            }
                        }
                    }
                }
            }
        }

        Component {
            id: streakSection
            AppCard {
                id: streakCard

                implicitHeight: streakLayout.implicitHeight + padding * 2
                padding: Theme.spaceM

                ColumnLayout {
                    id: streakLayout
                    anchors.fill: parent
                    anchors.margins: streakCard.padding
                    spacing: Theme.spaceM

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("HomeWidget", "Streak & Milestones")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.headingSize
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        Rectangle {
                            visible: MainBridge.homeBridge.currentStreak > 0
                            implicitWidth: activeChipRow.implicitWidth + Theme.spaceM
                            implicitHeight: activeChipRow.implicitHeight + Theme.spaceS
                            radius: height / 2
                            color: Theme.peachSoft
                            border.width: 1
                            border.color: Theme.alpha(Theme.peach, 0.45)

                            RowLayout {
                                id: activeChipRow
                                anchors.centerIn: parent
                                spacing: 4

                                Text {
                                    text: "🔥"
                                    font.pixelSize: Theme.smallSize + 2
                                    Accessible.ignored: true
                                }

                                Text {
                                    text: qsTranslate("HomeWidget", "On a roll")
                                    color: Theme.peach
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.smallSize
                                    font.weight: Font.DemiBold
                                }
                            }
                        }
                    }

                    Rectangle {
                        id: streakHero
                        Layout.fillWidth: true
                        implicitHeight: streakHeroRow.implicitHeight + Theme.spaceM * 2
                        radius: Theme.cardRadius
                        color: Theme.peachSoft
                        border.width: 1
                        border.color: Theme.alpha(Theme.peach, 0.35)

                        RowLayout {
                            id: streakHeroRow
                            anchors.fill: parent
                            anchors.margins: Theme.spaceM
                            spacing: Theme.spaceM

                            Rectangle {
                                Layout.preferredWidth: 82
                                Layout.preferredHeight: 82
                                Layout.alignment: Qt.AlignVCenter
                                radius: 26
                                color: Theme.alpha(Theme.peach, 0.22)
                                border.width: 1
                                border.color: Theme.alpha(Theme.peach, 0.5)

                                Text {
                                    id: streakFlame
                                    anchors.centerIn: parent
                                    text: MainBridge.homeBridge.currentStreak > 0 ? "🔥" : "✨"
                                    font.pixelSize: 40
                                    Accessible.ignored: true
                                }

                                SequentialAnimation {
                                    running: !Theme.reduceMotion && MainBridge.unlocked
                                             && MainBridge.currentPage === 0 && streakCard.visible
                                    loops: Animation.Infinite

                                    ScaleAnimator {
                                        target: streakFlame
                                        from: 1.0
                                        to: 1.12
                                        duration: 900
                                        easing.type: Easing.InOutSine
                                    }

                                    ScaleAnimator {
                                        target: streakFlame
                                        from: 1.12
                                        to: 1.0
                                        duration: 900
                                        easing.type: Easing.InOutSine
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: qsTranslate("HomeWidget", "%1-day streak").arg(MainBridge.homeBridge.currentStreak)
                                    color: Theme.peach
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.displaySize
                                    font.weight: Font.Bold
                                    wrapMode: Text.WordWrap
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: MainBridge.homeBridge.currentStreak > 0
                                          ? qsTranslate("HomeWidget", "Keep the glow going — every check-in counts.")
                                          : qsTranslate("HomeWidget", "Check in today to spark your streak.")
                                    color: Theme.text
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.bodySize
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        StreakStatTile {
                            labelText: qsTranslate("HomeWidget", "Longest streak")
                            valueText: MainBridge.homeBridge.longestStreak === 1
                                       ? qsTranslate("HomeWidget", "1 day")
                                       : qsTranslate("HomeWidget", "%1 days").arg(MainBridge.homeBridge.longestStreak)
                            emoji: "🏆"
                        }

                        StreakStatTile {
                            labelText: qsTranslate("HomeWidget", "Total entries")
                            valueText: String(MainBridge.homeBridge.totalEntries)
                            emoji: "📖"
                        }
                    }

                    Rectangle {
                        id: nextMilestoneCard
                        visible: (MainBridge.homeBridge.nextMilestone.target || 0) > 0
                        Layout.fillWidth: true
                        implicitHeight: nextMilestoneLayout.implicitHeight + Theme.spaceM * 2
                        radius: 14
                        color: Theme.accentSoft
                        border.width: 1
                        border.color: Theme.alpha(Theme.accent, 0.4)

                        ColumnLayout {
                            id: nextMilestoneLayout
                            anchors.fill: parent
                            anchors.margins: Theme.spaceM
                            spacing: Theme.spaceS

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.spaceS

                                Rectangle {
                                    Layout.preferredWidth: 42
                                    Layout.preferredHeight: 42
                                    radius: 14
                                    color: Theme.alpha(Theme.surface0, 0.7)
                                    border.width: 1
                                    border.color: Theme.alpha(Theme.accent, 0.35)

                                    Text {
                                        anchors.centerIn: parent
                                        text: MainBridge.homeBridge.nextMilestone.emoji || "🎯"
                                        font.pixelSize: 22
                                        Accessible.ignored: true
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 1

                                    Text {
                                        Layout.fillWidth: true
                                        text: qsTranslate("HomeWidget", "Next milestone")
                                        color: Theme.subtext
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.smallSize
                                        font.weight: Font.DemiBold
                                        wrapMode: Text.WordWrap
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: MainBridge.homeBridge.nextMilestone.title || ""
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.bodySize
                                        font.weight: Font.DemiBold
                                        wrapMode: Text.WordWrap
                                    }
                                }

                                Text {
                                    Layout.alignment: Qt.AlignVCenter
                                    text: MainBridge.homeBridge.nextMilestone.remaining === 1
                                          ? qsTranslate("HomeWidget", "1 day to go")
                                          : qsTranslate("HomeWidget", "%1 days to go").arg(MainBridge.homeBridge.nextMilestone.remaining || 0)
                                    color: Theme.accent
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.smallSize
                                    font.weight: Font.Bold
                                    wrapMode: Text.NoWrap
                                }
                            }

                            Rectangle {
                                id: milestoneProgressTrack
                                Layout.fillWidth: true
                                Layout.preferredHeight: 10
                                radius: 5
                                color: Theme.alpha(Theme.surface0, 0.55)

                                Rectangle {
                                    id: milestoneProgressFill
                                    height: parent.height
                                    width: parent.width * Math.max(0, Math.min(1, Number(MainBridge.homeBridge.nextMilestone.progress) || 0))
                                    radius: height / 2
                                    gradient: Gradient {
                                        orientation: Gradient.Horizontal
                                        GradientStop { position: 0.0; color: Theme.accent }
                                        GradientStop { position: 1.0; color: Theme.green }
                                    }
                                    Behavior on width {
                                        NumberAnimation {
                                            duration: Theme.reduceMotion ? 0 : 500
                                            easing.type: Easing.OutCubic
                                        }
                                    }
                                }
                            }
                        }
                    }

                    ColumnLayout {
                        visible: MainBridge.homeBridge.milestones.length > 0
                        Layout.fillWidth: true
                        spacing: Theme.spaceS
                        Accessible.role: Accessible.List
                        Accessible.name: qsTranslate("HomeWidget", "Recent unlocked achievements")

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("HomeWidget", "Unlocked milestones")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        Repeater {
                            model: MainBridge.homeBridge.milestones

                            delegate: Rectangle {
                                id: milestoneCard
                                required property var modelData

                                Layout.fillWidth: true
                                implicitHeight: milestoneRow.implicitHeight + Theme.spaceM
                                radius: 14
                                color: Theme.alpha(Theme.surface1, 0.32)
                                border.width: 1
                                border.color: Theme.alpha(Theme.yellow, 0.35)
                                opacity: 0
                                scale: 0.94

                                RowLayout {
                                    id: milestoneRow
                                    anchors.fill: parent
                                    anchors.leftMargin: Theme.spaceM
                                    anchors.rightMargin: Theme.spaceM
                                    anchors.topMargin: Theme.spaceS
                                    anchors.bottomMargin: Theme.spaceS
                                    spacing: Theme.spaceS

                                    Rectangle {
                                        Layout.preferredWidth: 44
                                        Layout.preferredHeight: 44
                                        radius: 15
                                        color: Theme.peachSoft
                                        border.width: 1
                                        border.color: Theme.alpha(Theme.yellow, 0.5)

                                        Text {
                                            anchors.centerIn: parent
                                            text: milestoneCard.modelData.emoji || "🏅"
                                            font.pixelSize: 22
                                            Accessible.ignored: true
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 1

                                        Text {
                                            Layout.fillWidth: true
                                            text: milestoneCard.modelData.title || ""
                                            color: Theme.text
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.bodySize
                                            font.weight: Font.DemiBold
                                            wrapMode: Text.WordWrap
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            visible: text.length > 0
                                            text: milestoneCard.modelData.description || ""
                                            color: Theme.subtext
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.smallSize
                                            wrapMode: Text.WordWrap
                                        }
                                    }

                                    Text {
                                        text: "✨"
                                        font.pixelSize: Theme.headingSize
                                        Layout.alignment: Qt.AlignTop
                                        Accessible.ignored: true
                                    }
                                }

                                ParallelAnimation {
                                    running: true

                                    OpacityAnimator {
                                        target: milestoneCard
                                        from: 0
                                        to: 1
                                        duration: Theme.reduceMotion ? 0 : 240
                                        easing.type: Easing.OutCubic
                                    }

                                    ScaleAnimator {
                                        target: milestoneCard
                                        from: 0.94
                                        to: 1
                                        duration: Theme.reduceMotion ? 0 : 320
                                        easing.type: Easing.OutBack
                                    }
                                }
                            }
                        }
                    }

                    Rectangle {
                        visible: MainBridge.homeBridge.milestones.length === 0
                        Layout.fillWidth: true
                        implicitHeight: emptyMilestoneRow.implicitHeight + Theme.spaceM * 2
                        radius: Theme.cardRadius
                        color: Theme.alpha(Theme.accent, 0.08)
                        border.width: 1
                        border.color: Theme.alpha(Theme.accent, 0.25)

                        RowLayout {
                            id: emptyMilestoneRow
                            anchors.fill: parent
                            anchors.margins: Theme.spaceM
                            spacing: Theme.spaceM

                            Text {
                                text: "🌱"
                                font.pixelSize: 28
                                Accessible.ignored: true
                            }

                            Text {
                                Layout.fillWidth: true
                                text: qsTranslate("HomeWidget", "Log moods and play activities to unlock milestones.")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.bodySize
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
            }
        }

        Component {
            id: quickAccessSection
            GridLayout {
                columns: 2
                columnSpacing: Theme.spaceM
                rowSpacing: Theme.spaceM

                QuickAccessCard {
                    titleText: qsTranslate("HomeWidget", "To-Do List")
                    subtitleText: qsTranslate("HomeWidget", "Organize daily tasks and start a calm Pomodoro focus timer.")
                    actionText: qsTranslate("HomeWidget", "Open Tasks")
                    onActivated: MainBridge.navigateTo(4)
                }

                QuickAccessCard {
                    titleText: qsTranslate("HomeWidget", "Calming Audio & Songs")
                    subtitleText: qsTranslate("HomeWidget", "Stream relaxing music, songs, and motivational talks from archive.org.")
                    actionText: qsTranslate("HomeWidget", "Listen Now")
                    onActivated: MainBridge.requestCalmingAudio()
                }

                QuickAccessCard {
                    titleText: qsTranslate("HomeWidget", "Mood-Boosting Games")
                    subtitleText: qsTranslate("HomeWidget", "Play relaxing, offline mini-games gently tuned to your mood.")
                    actionText: qsTranslate("HomeWidget", "Play Games")
                    onActivated: MainBridge.navigateTo(5)
                }

                QuickAccessCard {
                    titleText: qsTranslate("HomeWidget", "Breathing Exercise")
                    subtitleText: qsTranslate("HomeWidget", "Follow guided 4-7-8 or box breathing for instant grounding.")
                    actionText: qsTranslate("HomeWidget", "Start Breathing")
                    onActivated: MainBridge.requestBreathingTool()
                }
            }
        }

    }

    AppDialog {
        id: selectMoodDialog

        title: qsTranslate("HomeWidget", "Select a Mood")
        preferredWidth: 420

        Text {
            Layout.fillWidth: true
            text: qsTranslate("HomeWidget", "Please click one of the mood buttons above before saving.")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
        }
    }
}
