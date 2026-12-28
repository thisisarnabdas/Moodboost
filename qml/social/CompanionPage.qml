pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App.Companion

Rectangle {
    id: root
    color: Theme.base
    readonly property CompanionBridge bridge: MainBridge.companionBridge
    property string sessionTimeText: Qt.formatTime(new Date(), "HH:mm")

    component SuggestionChip: Button {
        id: chip

        property string iconSource: ""
        property string accessibleText: ""

        implicitHeight: Math.max(48, Math.max(18, chipLabel.implicitHeight) + 20)
        leftPadding: 16
        rightPadding: 16
        topPadding: 8
        bottomPadding: 8
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus

        background: Rectangle {
            radius: 10
            color: chip.down
                   ? Theme.surface2
                   : (chip.hovered ? Theme.alpha(Theme.surface0, 0.95)
                                   : Theme.alpha(Theme.surface0, 0.72))
            border.width: 1
            border.color: chip.activeFocus || chip.hovered
                          ? Theme.accent
                          : Theme.alpha(Theme.surface1, 0.9)
            Behavior on color { ColorAnimation { duration: Theme.durationFast } }
            Behavior on border.color { ColorAnimation { duration: Theme.durationFast } }
        }

        contentItem: RowLayout {
            spacing: 10

            AppIcon {
                source: chip.iconSource
                color: chip.hovered || chip.activeFocus ? Theme.accent : Theme.subtext
                Layout.preferredWidth: 18
                Layout.preferredHeight: 18
                Layout.alignment: Qt.AlignVCenter
                Accessible.ignored: true
            }

            Text {
                id: chipLabel
                Layout.fillWidth: true
                text: chip.text
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                font.weight: Font.Medium
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
        }

        Accessible.role: Accessible.Button
        Accessible.name: chip.accessibleText.length > 0 ? chip.accessibleText : chip.text

        HoverHandler {
            cursorShape: chip.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        }
    }

    function sendPrompt(promptText) {
        if (!root.bridge.modelReady || root.bridge.busy || promptText.length === 0) {
            return;
        }
        if (chatList.count === 0) {
            root.sessionTimeText = Qt.formatTime(new Date(), "HH:mm");
        }
        inputField.clear();
        root.bridge.sendMessage(promptText);
    }

    function sendDraft() {
        if (!root.bridge.modelReady || root.bridge.busy || inputField.text.trim().length === 0) {
            return;
        }
        if (chatList.count === 0) {
            root.sessionTimeText = Qt.formatTime(new Date(), "HH:mm");
        }
        const draft = inputField.text;
        inputField.clear();
        root.bridge.sendMessage(draft);
    }

    function clearChat() {
        root.bridge.newConversation();
        inputField.clear();
    }

    Connections {
        target: root.bridge
        function onMessagesChanged() {
            Qt.callLater(chatList.positionViewAtEnd)
        }
    }

    // Minimal download gate: only the download prompt / progress and one action
    // are shown until the companion is downloaded, verified, and ready.
    CompanionDownloadGate {
        anchors.fill: parent
        pageColor: Theme.base
        cardColor: Theme.surface0
        borderColor: Theme.alpha(Theme.surface1, 0.55)
        textColor: Theme.text
        accentColor: Theme.accent
        onAccentColor: Theme.onAccent
        fontFamily: Theme.fontFamily
        bodySize: Theme.bodySize
        headingSize: Theme.headingSize
        cardRadius: Theme.cardRadius
        buttonRadius: Theme.buttonRadius
        buttonMinHeight: Theme.buttonMinHeight
        focusRingWidth: Theme.focusRingWidth
        spaceS: Theme.spaceS
        spaceM: Theme.spaceM
        spaceL: Theme.spaceL

        Item {
            anchors.fill: parent

            // Top page bar
            Rectangle {
                id: topBar
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                height: 64
                color: Theme.base

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: Theme.pageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTranslate("CompanionWidget", "AI Companion")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.titleSize
                    font.weight: Font.DemiBold
                }

                AppButton {
                    objectName: "companionClearChatButton"
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.pageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    implicitHeight: 38
                    leftPadding: 14
                    rightPadding: 16
                    topPadding: 0
                    bottomPadding: 0
                    text: qsTranslate("CompanionWidget", "Clear Chat")
                    iconSource: "qrc:/icons/ui/trash.svg"
                    accessibleText: qsTranslate("CompanionWidget", "Clear chat messages")
                    enabled: chatList.count > 0 || root.bridge.busy
                    onClicked: root.clearChat()
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 1
                    color: Theme.alpha(Theme.surface1, 0.8)
                }
            }

            ColumnLayout {
                anchors.top: topBar.bottom
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.topMargin: Theme.spaceM
                anchors.bottomMargin: Theme.spaceM
                width: Math.min(620, parent.width - Theme.pageMargin * 2)
                spacing: Theme.spaceM

                // Safety notice
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: noticeRow.implicitHeight + 24
                    radius: 10
                    color: Theme.alpha(Theme.accent, 0.10)
                    border.width: 1
                    border.color: Theme.alpha(Theme.accent, 0.55)

                    RowLayout {
                        id: noticeRow
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        anchors.topMargin: 12
                        anchors.bottomMargin: 12
                        spacing: 10

                        AppIcon {
                            source: "qrc:/icons/lock.svg"
                            color: Theme.accent
                            Layout.preferredWidth: 18
                            Layout.preferredHeight: 18
                            Layout.alignment: Qt.AlignVCenter
                            Accessible.ignored: true
                        }

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("CompanionWidget", "Private on-device AI companion. Not a therapist or emergency service. Conversations never leave your device.")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Crisis support banner (only after crisis detection)
                Rectangle {
                    visible: root.bridge.crisisSupportVisible
                    Layout.fillWidth: true
                    Layout.preferredHeight: crisisRow.implicitHeight + 24
                    radius: 12
                    color: Theme.surface0
                    border.width: 1
                    border.color: Theme.alpha(Theme.accent, 0.55)

                    RowLayout {
                        id: crisisRow
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: Theme.spaceM

                        AppIcon {
                            source: "qrc:/icons/help.svg"
                            color: Theme.accent
                            Layout.preferredWidth: 24
                            Layout.preferredHeight: 24
                            Layout.alignment: Qt.AlignTop
                            Accessible.ignored: true
                        }

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("CompanionWidget", "It sounds like you may be going through a very difficult time. You deserve real human support right now.")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }

                        AppButton {
                            text: qsTranslate("CompanionWidget", "Support Resources")
                            accessibleText: qsTranslate("CompanionWidget", "Open crisis support resources")
                            onClicked: MainBridge.openSupportDialog()
                        }
                    }
                }

                // Conversation area
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 180

                    ListView {
                        id: chatList
                        reuseItems: true
                        anchors.fill: parent
                        Accessible.name: qsTranslate("CompanionWidget", "Companion chat messages")
                        clip: true
                        spacing: 18
                        boundsBehavior: Flickable.StopAtBounds
                        model: root.bridge.messagesModel
                        ScrollBar.vertical: ScrollBar {
                            policy: chatList.contentHeight > chatList.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                        }

                        onCountChanged: Qt.callLater(chatList.positionViewAtEnd)

                        header: Item {
                            width: chatList.width
                            visible: chatList.count > 0
                            height: chatList.count > 0 ? sessionHeader.implicitHeight + 24 : 0

                            ColumnLayout {
                                id: sessionHeader
                                anchors.top: parent.top
                                anchors.topMargin: 4
                                anchors.horizontalCenter: parent.horizontalCenter
                                spacing: 4

                                Text {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTranslate("CompanionWidget", "Today") + " • " + root.sessionTimeText
                                    color: Theme.subtext
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.smallSize
                                }

                                RowLayout {
                                    Layout.alignment: Qt.AlignHCenter
                                    spacing: 6

                                    AppIcon {
                                        source: "qrc:/icons/lock.svg"
                                        color: Theme.subtext
                                        Layout.preferredWidth: 12
                                        Layout.preferredHeight: 12
                                        Accessible.ignored: true
                                    }

                                    Text {
                                        text: qsTranslate("CompanionWidget", "Private chat")
                                        color: Theme.subtext
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.smallSize
                                    }
                                }
                            }
                        }

                        delegate: Item {
                            id: messageItem
                            required property int index
                            required property string role
                            required property string content
                            required property string timeText

                            readonly property bool isUser: role === "user"
                            readonly property bool isSystem: role === "system"
                            readonly property bool isTyping: !isSystem && !isUser && content.length === 0
                            readonly property real maxBubbleWidth: Math.max(170, chatList.width * 0.72)
                            readonly property real avatarSize: 32
                            readonly property real systemTimeHeight: systemTime.visible
                                                                        ? systemTime.implicitHeight + 4 : 0
                            readonly property real userTimeHeight: userTime.visible
                                                                   ? userTime.implicitHeight + 6 : 0
                            readonly property real assistantHeaderHeight: Math.max(avatarSize, assistantHeader.implicitHeight)

                            width: chatList.width
                            height: isSystem
                                    ? systemText.implicitHeight + systemTimeHeight + 8
                                    : isUser
                                      ? bubble.height + userTimeHeight + 4
                                      : assistantHeaderHeight + 10 + bubble.height + 6

                            // Centered system notices
                            Text {
                                id: systemText
                                visible: messageItem.isSystem
                                width: Math.min(chatList.width, messageItem.maxBubbleWidth + 140)
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: messageItem.content
                                color: Theme.alpha(Theme.text, 0.8)
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.smallSize
                                font.italic: true
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.WordWrap
                                Accessible.role: Accessible.StaticText
                                Accessible.name: messageItem.content
                            }

                            Text {
                                id: systemTime
                                visible: messageItem.isSystem && messageItem.timeText.length > 0
                                anchors.top: systemText.bottom
                                anchors.topMargin: 4
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: messageItem.timeText
                                color: Theme.subtext
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.smallSize
                            }

                            // Assistant avatar + name/time header
                            Rectangle {
                                id: assistantAvatar
                                visible: !messageItem.isSystem && !messageItem.isUser
                                width: messageItem.avatarSize
                                height: messageItem.avatarSize
                                radius: width / 2
                                color: Theme.accentSoft
                                border.width: 1
                                border.color: Theme.alpha(Theme.accent, 0.5)

                                Text {
                                    anchors.centerIn: parent
                                    text: "Mb"
                                    color: Theme.text
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                }
                            }

                            ColumnLayout {
                                id: assistantHeader
                                visible: !messageItem.isSystem && !messageItem.isUser
                                x: messageItem.avatarSize + 10
                                width: messageItem.width - x
                                spacing: 1

                                Text {
                                    Layout.fillWidth: true
                                    text: qsTranslate("CompanionWidget", "AI Companion")
                                    color: Theme.text
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.bodySize
                                    font.weight: Font.Medium
                                }

                                Text {
                                    Layout.fillWidth: true
                                    visible: messageItem.timeText.length > 0
                                    text: messageItem.timeText
                                    color: Theme.subtext
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.smallSize
                                }
                            }

                            TextMetrics {
                                id: bubbleMetrics
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.bodySize
                                text: messageItem.isSystem ? "" : (messageItem.content.length > 0 ? messageItem.content : "....")
                            }

                            // User avatar
                            Rectangle {
                                id: userAvatar
                                visible: messageItem.isUser
                                x: messageItem.width - width
                                y: bubble.y + Math.max(0, (bubble.height - height) / 2)
                                width: messageItem.avatarSize
                                height: messageItem.avatarSize
                                radius: width / 2
                                color: Theme.surface2
                                border.width: 1
                                border.color: Theme.surface1

                                Text {
                                    anchors.centerIn: parent
                                    text: qsTranslate("CompanionWidget", "U")
                                    color: Theme.text
                                    font.family: Theme.fontFamily
                                    font.pixelSize: 12
                                    font.weight: Font.Medium
                                }
                            }

                            Rectangle {
                                id: bubble
                                visible: !messageItem.isSystem
                                x: messageItem.isUser
                                   ? messageItem.width - messageItem.avatarSize - 10 - width
                                   : messageItem.avatarSize + 10
                                y: messageItem.isUser ? 0 : messageItem.assistantHeaderHeight + 10
                                width: Math.min(messageItem.maxBubbleWidth,
                                                Math.max(messageItem.isTyping ? 84 : 64,
                                                         bubbleMetrics.advanceWidth + 32))
                                height: Math.max(40, bubbleContent.implicitHeight + 22)
                                radius: 12
                                color: messageItem.isUser ? Theme.accent : Theme.surface0
                                border.width: 1
                                border.color: messageItem.isUser
                                              ? Theme.accent
                                              : Theme.alpha(Theme.surface1, 0.9)
                                Accessible.role: Accessible.StaticText
                                Accessible.name: messageItem.isTyping
                                                  ? qsTranslate("CompanionWidget", "Companion is typing")
                                                  : ((messageItem.isUser
                                                      ? qsTranslate("CompanionWidget", "You")
                                                      : qsTranslate("CompanionWidget", "Companion"))
                                                     + ": " + messageItem.content)

                                ColumnLayout {
                                    id: bubbleContent
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    anchors.leftMargin: 16
                                    anchors.rightMargin: 16
                                    anchors.topMargin: 11
                                    spacing: 4

                                    RowLayout {
                                        id: typingIndicator
                                        visible: messageItem.isTyping
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 16
                                        spacing: 5

                                        Repeater {
                                            model: 3

                                            delegate: Rectangle {
                                                required property int index

                                                Layout.alignment: Qt.AlignVCenter
                                                width: 7
                                                height: 7
                                                radius: 3.5
                                                color: Theme.subtext
                                                opacity: 0.3

                                                SequentialAnimation on opacity {
                                                    running: messageItem.isTyping
                                                    loops: Animation.Infinite
                                                    PauseAnimation { duration: index * 130 }
                                                    NumberAnimation {
                                                        from: 0.3
                                                        to: 1.0
                                                        duration: 380
                                                        easing.type: Easing.InOutSine
                                                    }
                                                    NumberAnimation {
                                                        from: 1.0
                                                        to: 0.3
                                                        duration: 380
                                                        easing.type: Easing.InOutSine
                                                    }
                                                    PauseAnimation { duration: (2 - index) * 130 }
                                                }
                                            }
                                        }
                                    }

                                    Text {
                                        visible: !messageItem.isTyping
                                        Layout.fillWidth: true
                                        text: messageItem.content
                                        color: messageItem.isUser ? Theme.onAccent : Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.bodySize
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }

                            Text {
                                id: userTime
                                visible: messageItem.isUser && messageItem.timeText.length > 0
                                x: bubble.x
                                y: bubble.y + bubble.height + 6
                                width: bubble.width
                                text: messageItem.timeText
                                color: Theme.subtext
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.smallSize
                                horizontalAlignment: Text.AlignRight
                            }
                        }
                    }

                    Flickable {
                        id: starterView
                        anchors.fill: parent
                        visible: chatList.count === 0
                        clip: true
                        contentWidth: width
                        contentHeight: Math.max(height, starterColumn.implicitHeight + 16)
                        interactive: contentHeight > height
                        boundsBehavior: Flickable.StopAtBounds

                        ScrollBar.vertical: ScrollBar {
                            policy: starterView.contentHeight > starterView.height
                                    ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                        }

                        ColumnLayout {
                            id: starterColumn
                            x: Math.round((starterView.width - width) / 2)
                            y: (starterView.contentHeight - height) / 2
                            width: Math.min(starterView.width, 620)
                            spacing: 14

                            Item {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.preferredWidth: 140
                                Layout.preferredHeight: 132

                                Item {
                                    id: floatingOrb
                                    width: 140
                                    height: 128
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    y: 2

                                    SequentialAnimation on y {
                                        running: starterView.visible
                                        loops: Animation.Infinite
                                        NumberAnimation {
                                            from: 2
                                            to: -8
                                            duration: 2200
                                            easing.type: Easing.InOutSine
                                        }
                                        NumberAnimation {
                                            from: -8
                                            to: 2
                                            duration: 2200
                                            easing.type: Easing.InOutSine
                                        }
                                    }

                                    Rectangle {
                                        id: orbGlow
                                        anchors.centerIn: parent
                                        width: 124
                                        height: 124
                                        radius: 62
                                        color: Theme.alpha(Theme.accent, 0.07)
                                        transformOrigin: Item.Center

                                        SequentialAnimation on scale {
                                            running: starterView.visible
                                            loops: Animation.Infinite
                                            NumberAnimation {
                                                from: 0.9
                                                to: 1.08
                                                duration: 2200
                                                easing.type: Easing.InOutSine
                                            }
                                            NumberAnimation {
                                                from: 1.08
                                                to: 0.9
                                                duration: 2200
                                                easing.type: Easing.InOutSine
                                            }
                                        }

                                        SequentialAnimation on opacity {
                                            running: starterView.visible
                                            loops: Animation.Infinite
                                            NumberAnimation {
                                                from: 0.65
                                                to: 1.0
                                                duration: 2200
                                                easing.type: Easing.InOutSine
                                            }
                                            NumberAnimation {
                                                from: 1.0
                                                to: 0.65
                                                duration: 2200
                                                easing.type: Easing.InOutSine
                                            }
                                        }
                                    }

                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: 96
                                        height: 96
                                        radius: 48
                                        color: Theme.alpha(Theme.accent, 0.13)
                                        border.width: 1
                                        border.color: Theme.alpha(Theme.accent, 0.25)
                                    }

                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: 68
                                        height: 68
                                        radius: 34
                                        color: Theme.accent
                                        border.width: 1
                                        border.color: Theme.alpha(Theme.onAccent, 0.22)

                                        SequentialAnimation on opacity {
                                            running: starterView.visible
                                            loops: Animation.Infinite
                                            NumberAnimation {
                                                from: 0.88
                                                to: 1.0
                                                duration: 1800
                                                easing.type: Easing.InOutSine
                                            }
                                            NumberAnimation {
                                                from: 1.0
                                                to: 0.88
                                                duration: 1800
                                                easing.type: Easing.InOutSine
                                            }
                                        }
                                    }

                                    Rectangle {
                                        anchors.centerIn: parent
                                        anchors.horizontalCenterOffset: -6
                                        anchors.verticalCenterOffset: -8
                                        width: 34
                                        height: 34
                                        radius: 17
                                        color: Qt.lighter(Theme.accent, 1.35)
                                        opacity: 0.55
                                    }

                                    Rectangle {
                                        anchors.centerIn: parent
                                        anchors.horizontalCenterOffset: -11
                                        anchors.verticalCenterOffset: -13
                                        width: 10
                                        height: 10
                                        radius: 5
                                        color: Theme.onAccent
                                        opacity: 0.35
                                    }
                                }
                            }

                            Text {
                                Layout.fillWidth: true
                                Layout.topMargin: 2
                                text: qsTranslate("CompanionWidget", "How can I help you today?")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Math.round(Theme.titleSize * 1.12)
                                font.weight: Font.DemiBold
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.WordWrap
                            }

                            Text {
                                Layout.fillWidth: true
                                text: qsTranslate("CompanionWidget", "A confidential, calm space to chat, reflect, or vent. 100% offline and encrypted.")
                                color: Theme.subtext
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.bodySize
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.WordWrap
                            }

                            GridLayout {
                                Layout.fillWidth: true
                                Layout.topMargin: 12
                                columns: width >= 480 ? 2 : 1
                                columnSpacing: 16
                                rowSpacing: 12

                                SuggestionChip {
                                    Layout.fillWidth: true
                                    iconSource: "qrc:/icons/ui/heart.svg"
                                    text: qsTranslate("CompanionWidget", "Help me process a stressful moment")
                                    onClicked: root.sendPrompt(text)
                                }

                                SuggestionChip {
                                    Layout.fillWidth: true
                                    iconSource: "qrc:/icons/ui/message-circle.svg"
                                    text: qsTranslate("CompanionWidget", "I just need to vent")
                                    onClicked: root.sendPrompt(text)
                                }

                                SuggestionChip {
                                    Layout.fillWidth: true
                                    iconSource: "qrc:/icons/ui/sparkle.svg"
                                    text: qsTranslate("CompanionWidget", "Guide me through a quick reflection")
                                    onClicked: root.sendPrompt(text)
                                }

                                SuggestionChip {
                                    Layout.fillWidth: true
                                    iconSource: "qrc:/icons/ui/lightbulb.svg"
                                    text: qsTranslate("CompanionWidget", "Chat, brainstorm, or explore an idea")
                                    onClicked: root.sendPrompt(text)
                                }
                            }
                        }
                    }
                }

                // Composer + privacy footnote
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Rectangle {
                        Layout.fillWidth: true
                        implicitHeight: 52
                        radius: height / 2
                        color: Theme.surface0
                        border.width: 1
                        border.color: inputField.activeFocus
                                      ? Theme.accent
                                      : Theme.alpha(Theme.surface1, 0.9)

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 20
                            anchors.rightMargin: 6
                            spacing: 8

                            TextField {
                                id: inputField
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignVCenter
                                background: Rectangle { color: "transparent" }
                                color: Theme.text
                                placeholderTextColor: Theme.subtext
                                selectionColor: Theme.accent
                                selectedTextColor: Theme.onAccent
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.bodySize
                                selectByMouse: true
                                verticalAlignment: TextInput.AlignVCenter
                                placeholderText: chatList.count === 0
                                                 ? qsTranslate("CompanionWidget", "Write a message to start a conversation...")
                                                 : qsTranslate("CompanionWidget", "Write a message to your private offline companion...")
                                Accessible.name: qsTranslate("CompanionWidget", "Message input")
                                onAccepted: root.sendDraft()
                            }

                            AppButton {
                                visible: root.bridge.busy
                                implicitHeight: 36
                                leftPadding: 14
                                rightPadding: 14
                                topPadding: 0
                                bottomPadding: 0
                                quiet: true
                                text: qsTranslate("CompanionWidget", "Stop")
                                accessibleText: qsTranslate("CompanionWidget", "Stop AI generation")
                                onClicked: root.bridge.stopGeneration()
                            }

                            AppButton {
                                objectName: "companionSendButton"
                                implicitHeight: 38
                                leftPadding: 14
                                rightPadding: 16
                                topPadding: 0
                                bottomPadding: 0
                                primary: true
                                text: qsTranslate("CompanionWidget", "Send")
                                iconSource: "qrc:/icons/ui/send.svg"
                                accessibleText: qsTranslate("CompanionWidget", "Send message")
                                enabled: root.bridge.modelReady && !root.bridge.busy
                                         && inputField.text.trim().length > 0
                                onClicked: root.sendDraft()
                            }
                        }
                    }

                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 6

                        AppIcon {
                            source: "qrc:/icons/lock.svg"
                            color: Theme.subtext
                            Layout.preferredWidth: 12
                            Layout.preferredHeight: 12
                            Accessible.ignored: true
                        }

                        Text {
                            text: qsTranslate("CompanionWidget", "Conversations are cleared when you lock Moodboost, start a new chat, or quit.")
                            color: Theme.subtext
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.smallSize
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }
                }
            }
        }
    }
}
