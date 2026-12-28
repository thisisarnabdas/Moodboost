pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: Theme.base
    readonly property TorChatBridge bridge: MainBridge.torChatBridge
    property bool disconnecting: false
    readonly property bool connecting: !root.disconnecting
                                        && !root.bridge.joined
                                        && (root.bridge.busy || root.bridge.progressVisible)
    readonly property int connectPercent: (root.bridge.progressVisible
                                           && !root.bridge.progressIndeterminate)
                                          ? root.bridge.progressValue : -1
    property real connectProgress: 0
    property real disconnectProgress: 0

    // While connecting, fill the button once from left to right. Real Tor setup progress
    // pulls the fill forward when available; otherwise it creeps gradually and caps at 95%
    // until the connection actually completes.
    onConnectingChanged: {
        if (connecting) {
            progressResetTimer.stop();
        } else {
            progressResetTimer.restart();
        }
    }

    // Keeps the fill continuous across quick hand-offs (Tor setup -> probing -> connecting).
    Timer {
        id: progressResetTimer
        interval: 150
        repeat: false
        onTriggered: {
            if (!root.connecting) {
                root.connectProgress = 0;
            }
        }
    }

    Timer {
        id: connectProgressTimer
        interval: 50
        repeat: true
        running: root.connecting
        onTriggered: {
            let next = root.connectProgress + 0.0022;
            if (root.connectPercent > 0) {
                const realTarget = 0.05 + 0.90 * Math.min(100, root.connectPercent) / 100;
                if (realTarget > next) {
                    next = Math.min(realTarget,
                                    root.connectProgress
                                    + Math.max(0.0022, (realTarget - root.connectProgress) * 0.1));
                }
            }
            root.connectProgress = Math.min(0.95, next);
        }
    }

    // Disconnecting fills the red button once, gradually, before it returns to Connect.
    NumberAnimation {
        id: disconnectFillAnimation
        target: root
        property: "disconnectProgress"
        from: 0
        to: 1
        duration: 650
        easing.type: Easing.InOutQuad
    }

    Timer {
        id: disconnectFeedbackTimer
        interval: 700
        repeat: false
        onTriggered: {
            root.disconnecting = false;
            root.disconnectProgress = 0;
        }
    }

    component TorHeaderButton: Button {
        id: btn

        property string iconSource: ""
        property string accessibleText: ""
        property bool danger: false
        property bool primaryAction: false
        property bool progressing: false
        property real progress: 0
        property real minWidth: 0

        readonly property bool fillBehindText: progressing && progress >= 0.55
        readonly property color contentColor: danger
                                              ? (progressing
                                                 ? (fillBehindText ? Theme.onAccent : Theme.red)
                                                 : Theme.red)
                                              : (primaryAction
                                                 ? (progressing
                                                    ? (fillBehindText ? Theme.onAccent : Theme.accent)
                                                    : Theme.onAccent)
                                                 : Theme.text)

        implicitWidth: Math.max(minWidth, btnRow.implicitWidth + leftPadding + rightPadding)
        implicitHeight: 32
        leftPadding: 8
        rightPadding: 10
        topPadding: 0
        bottomPadding: 0
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus

        background: Rectangle {
            id: bg
            radius: height / 2
            clip: true
            color: btn.danger
                   ? (btn.progressing
                      ? Theme.alpha(Theme.red, 0.25)
                      : (btn.down ? Theme.alpha(Theme.red, 0.28)
                                  : (btn.hovered ? Theme.alpha(Theme.red, 0.22)
                                                 : Theme.alpha(Theme.red, 0.12))))
                   : btn.primaryAction
                     ? (btn.progressing
                        ? Theme.alpha(Theme.accent, 0.35)
                        : (btn.down ? Qt.darker(Theme.accent, 1.1)
                                    : (btn.hovered ? Theme.accentHover : Theme.accent)))
                     : (btn.down ? Theme.surface2
                                 : (btn.hovered ? Theme.surface1
                                                : Theme.alpha(Theme.surface0, 0.65)))
            border.width: 1
            border.color: btn.danger
                          ? Theme.alpha(Theme.red, 0.55)
                          : btn.primaryAction
                            ? Theme.accent
                            : Theme.alpha(Theme.surface1, btn.hovered ? 1.0 : 0.75)
            Behavior on color { ColorAnimation { duration: Theme.durationFast } }
            Behavior on border.color { ColorAnimation { duration: Theme.durationFast } }

            // Reveal a full pill-shaped fill through a growing rectangular clip so the
            // filled area always follows the button's rounded outline exactly.
            Item {
                visible: btn.progressing && btn.progress > 0
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: bg.width * Math.max(0, Math.min(1, btn.progress))
                clip: true

                Rectangle {
                    width: bg.width
                    height: bg.height
                    radius: bg.radius
                    color: btn.danger ? Theme.red : Theme.accent
                }
            }
        }

        contentItem: RowLayout {
            id: btnRow
            spacing: 5

            AppIcon {
                visible: btn.iconSource.length > 0
                source: btn.iconSource
                color: btn.contentColor
                Layout.preferredWidth: 14
                Layout.preferredHeight: 14
                Layout.alignment: Qt.AlignVCenter
                Accessible.ignored: true
            }

            Text {
                text: btn.text
                color: btn.contentColor
                font.family: Theme.fontFamily
                font.pixelSize: Theme.smallSize
                font.weight: Font.Medium
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
        }

        Accessible.role: Accessible.Button
        Accessible.name: btn.accessibleText.length > 0 ? btn.accessibleText : btn.text

        HoverHandler {
            cursorShape: btn.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        }
    }

    function lockReasonText(key) {
        switch (key) {
        case "abuse": return qsTranslate("TorChatWidget", "abuse or harassment")
        case "sexual": return qsTranslate("TorChatWidget", "sexual content")
        case "threat": return qsTranslate("TorChatWidget", "threats or violence")
        case "spam": return qsTranslate("TorChatWidget", "spam")
        default: return qsTranslate("TorChatWidget", "messages that break the group chat rules")
        }
    }

    function senderListHas(list, sender) {
        const clean = String(sender).toLowerCase();
        for (let i = 0; i < list.length; ++i) {
            if (String(list[i]).toLowerCase() === clean) {
                return true;
            }
        }
        return false;
    }

    function toggleConnectionFromHeader() {
        if (root.disconnecting) {
            return;
        }
        if (root.bridge.joined) {
            root.disconnecting = true;
            root.disconnectProgress = 0;
            disconnectFillAnimation.restart();
            disconnectFeedbackTimer.restart();
        } else {
            root.disconnecting = false;
            root.connectProgress = 0;
            disconnectFillAnimation.stop();
            disconnectFeedbackTimer.stop();
        }
        root.bridge.toggleConnection();
    }

    function sendDraft() {
        if (!root.bridge.joined || root.bridge.chatLocked || root.bridge.moderationBusy) {
            return;
        }
        const draft = inputField.text;
        if (draft.trim().length === 0) {
            return;
        }
        if (root.bridge.sendMessage(draft)) {
            inputField.clear();
        }
    }

    Component.onCompleted: {
        root.bridge.onViewActivated();
    }

    Connections {
        target: root.bridge
        function onMessagesChanged() {
            Qt.callLater(chatList.positionViewAtEnd)
        }
    }

    Connections {
        target: MainBridge.chatModerator
        function onReadyChanged() {
            if (MainBridge.chatModerator.ready) {
                root.bridge.onViewActivated();
            }
        }
    }

    // Disabled / not yet available introduction.
    PageScroll {
        anchors.fill: parent
        visible: (!root.bridge.torChatEnabled || !root.bridge.moderationModelReady)
                 && !root.bridge.chatLocked

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceM

            Text {
                Layout.fillWidth: true
                text: qsTranslate("TorChatWidget", "Anonymous Group Chat (Tor)")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.titleSize
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }

            AppCard {
                id: disabledCard
                Layout.fillWidth: true
                implicitHeight: disabledColumn.implicitHeight + disabledCard.padding * 2

                ColumnLayout {
                    id: disabledColumn
                    anchors.fill: parent
                    anchors.margins: disabledCard.padding
                    spacing: Theme.spaceM

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        AppIcon {
                            source: "qrc:/icons/tor.svg"
                            color: Theme.accent
                            Layout.preferredWidth: 24
                            Layout.preferredHeight: 24
                            Layout.alignment: Qt.AlignTop
                            Accessible.ignored: true
                        }

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("TorChatWidget", "Anonymous community chat over Tor. Never share personal details. Messages are never saved and disappear when you disconnect or lock your journal.")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("TorChatWidget", "The room isn't centrally moderated, so some messages may get through. Moodboost checks messages on this device before they are sent or shown, and some harmful messages are hidden.")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        Layout.fillWidth: true
                        text: !root.bridge.moderationModelReady
                              ? qsTranslate("TorChatWidget", "Group chat is waiting for the built-in safety check to finish loading.")
                              : qsTranslate("TorChatWidget", "Group chat is off. You can turn it on in Settings after reviewing how local safety checks work.")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }

                    AppButton {
                        Layout.alignment: Qt.AlignRight
                        text: qsTranslate("TorChatWidget", "Open Tor Settings")
                        primary: true
                        accessibleText: qsTranslate("TorChatWidget", "Open Tor Settings")
                        onClicked: MainBridge.navigateTo(8)
                    }
                }
            }
        }
    }

    // Seven-day persistent moderation lock.
    PageScroll {
        anchors.fill: parent
        visible: root.bridge.chatLocked

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceM

            Text {
                Layout.fillWidth: true
                text: qsTranslate("TorChatWidget", "Anonymous Group Chat (Tor)")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.titleSize
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }

            AppCard {
                id: lockedCard
                objectName: "torChatLockedCard"
                Layout.fillWidth: true
                implicitHeight: lockedColumn.implicitHeight + lockedCard.padding * 2

                ColumnLayout {
                    id: lockedColumn
                    anchors.fill: parent
                    anchors.margins: lockedCard.padding
                    spacing: Theme.spaceM

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        AppIcon {
                            source: "qrc:/icons/lock.svg"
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
                                text: qsTranslate("TorChatWidget", "Group chat is locked")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.headingSize
                                font.weight: Font.DemiBold
                                wrapMode: Text.WordWrap
                            }

                            Text {
                                objectName: "torChatLockedText"
                                Layout.fillWidth: true
                                text: qsTranslate("TorChatWidget", "Group chat is locked until %1 because of %2.").arg(root.bridge.chatLockedUntilText, root.lockReasonText(root.bridge.chatLockedCategory))
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.bodySize
                                wrapMode: Text.WordWrap
                            }
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("TorChatWidget", "Messages with abuse, sexual content, threats or spam aren't sent, and sending one locks group chat for 7 days. You can still use everything else in Moodboost. This lock stays even after restarting Moodboost or deleting this journal.")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }

                    AppButton {
                        Layout.alignment: Qt.AlignLeft
                        text: qsTranslate("TorChatWidget", "Open Tor Settings")
                        accessibleText: qsTranslate("TorChatWidget", "Open Tor Settings")
                        onClicked: MainBridge.navigateTo(8)
                    }
                }
            }
        }
    }


    // Active chat room.
    Item {
        anchors.fill: parent
        visible: root.bridge.torChatEnabled && root.bridge.moderationModelReady
                 && !root.bridge.chatLocked

        // Top header bar
        Rectangle {
            id: torHeader
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 78
            color: Theme.base

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                anchors.topMargin: 10
                anchors.bottomMargin: 10
                spacing: 10

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("TorChatWidget", "Anonymous Group Chat (Tor)")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.headingSize + 2
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 7

                        Rectangle {
                            Layout.preferredWidth: 8
                            Layout.preferredHeight: 8
                            Layout.alignment: Qt.AlignVCenter
                            radius: 4
                            color: root.bridge.joined
                                   ? Theme.green
                                   : (root.bridge.busy
                                      ? Theme.peach
                                      : (root.bridge.errorVisible ? Theme.red : Theme.subtext))
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.bridge.statusText.length > 0
                                  ? root.bridge.statusText
                                  : qsTranslate("TorChatWidget", "Disconnected")
                            color: Theme.subtext
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.smallSize
                            elide: Text.ElideRight
                        }
                    }
                }

                RowLayout {
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 6

                    Text {
                        Layout.maximumWidth: 130
                        text: qsTranslate("TorChatWidget", "Alias: %1").arg(root.bridge.nickname)
                        color: Theme.subtext
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.smallSize
                        elide: Text.ElideRight
                        verticalAlignment: Text.AlignVCenter
                    }

                    TorHeaderButton {
                        iconSource: "qrc:/icons/ui/refresh.svg"
                        text: qsTranslate("TorChatWidget", "New Alias")
                        accessibleText: qsTranslate("TorChatWidget", "Generate a new random anonymous alias")
                        onClicked: root.bridge.rotateAlias()
                    }

                    TorHeaderButton {
                        iconSource: "qrc:/icons/ui/settings.svg"
                        text: qsTranslate("TorChatWidget", "Settings")
                        accessibleText: qsTranslate("TorChatWidget", "Open Tor chat settings")
                        onClicked: MainBridge.navigateTo(8)
                    }

                    TorHeaderButton {
                        iconSource: "qrc:/icons/ui/trash.svg"
                        text: qsTranslate("TorChatWidget", "Clear")
                        accessibleText: qsTranslate("TorChatWidget", "Clear in-memory chat messages")
                        onClicked: root.bridge.clearMessages()
                    }

                    TorHeaderButton {
                        iconSource: "qrc:/icons/ui/power.svg"
                        minWidth: 148
                        text: root.disconnecting
                              ? qsTranslate("TorChatWidget", "Disconnecting...")
                              : (root.connecting
                                 ? (root.connectPercent > 0
                                    ? qsTranslate("TorChatWidget", "Connecting %1%").arg(root.connectPercent)
                                    : qsTranslate("TorChatWidget", "Connecting..."))
                                 : (root.bridge.joined
                                    ? qsTranslate("TorChatWidget", "Disconnect")
                                    : (root.bridge.connectButtonText.length > 0
                                       ? root.bridge.connectButtonText
                                       : qsTranslate("TorChatWidget", "Connect via Tor"))))
                        accessibleText: qsTranslate("TorChatWidget", "Connect or disconnect Tor anonymous group chat")
                        danger: root.bridge.joined || root.disconnecting
                        primaryAction: !root.bridge.joined && !root.disconnecting
                        progressing: root.connecting || root.disconnecting
                        progress: root.disconnecting ? root.disconnectProgress : root.connectProgress
                        enabled: !root.disconnecting
                        onClicked: root.toggleConnectionFromHeader()
                    }
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Theme.alpha(Theme.surface1, 0.8)
            }
        }

        // Content column
        ColumnLayout {
            anchors.top: torHeader.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: Theme.pageMargin
            anchors.rightMargin: Theme.pageMargin
            anchors.topMargin: 12
            anchors.bottomMargin: 12
            spacing: 10

            // Safety notice
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: noticeRow.implicitHeight + 24
                radius: 8
                color: Theme.alpha(Theme.accent, 0.10)
                border.width: 1
                border.color: Theme.alpha(Theme.accent, 0.55)

                RowLayout {
                    id: noticeRow
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    anchors.topMargin: 12
                    anchors.bottomMargin: 12
                    spacing: 10

                    AppIcon {
                        source: "qrc:/icons/ui/shield.svg"
                        color: Theme.accent
                        Layout.preferredWidth: 16
                        Layout.preferredHeight: 16
                        Layout.alignment: Qt.AlignVCenter
                        Accessible.ignored: true
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("TorChatWidget", "Anonymous community chat over Tor. Never share personal details.")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }
                }
            }

            // Crisis support banner (only after crisis detection)
            AppCard {
                visible: root.bridge.crisisSupportVisible
                Layout.fillWidth: true
                implicitHeight: crisisRow.implicitHeight + padding * 2

                RowLayout {
                    id: crisisRow
                    anchors.fill: parent
                    anchors.margins: parent.padding
                    spacing: Theme.spaceM

                    AppIcon {
                        source: "qrc:/icons/help.svg"
                        color: Theme.accent
                        Layout.preferredWidth: 24
                        Layout.preferredHeight: 24
                        Layout.alignment: Qt.AlignVCenter
                        Accessible.ignored: true
                    }

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("TorChatWidget", "You don't have to face this alone. If you are in distress or crisis, real human support is available right now.")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                    }

                    AppButton {
                        objectName: "torCrisisHelpButton"
                        text: qsTranslate("TorChatWidget", "Need help now?")
                        accessibleText: qsTranslate("TorChatWidget", "Need help now? Open crisis and support resources")
                        onClicked: MainBridge.openSupportDialog()
                    }
                }
            }

            ModerationBanner {
                objectName: "torModerationNoticeCard"
                Layout.fillWidth: true
                message: root.bridge.moderationNoticeText
                onDismissRequested: root.bridge.dismissModerationNotice()
            }

            AppCard {
                id: errorCard
                visible: root.bridge.errorVisible
                Layout.fillWidth: true
                implicitHeight: errorColumn.implicitHeight + padding * 2

                ColumnLayout {
                    id: errorColumn
                    anchors.fill: parent
                    anchors.margins: errorCard.padding
                    spacing: Theme.spaceS

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppIcon {
                            source: "qrc:/icons/tor.svg"
                            color: Theme.subtext
                            Layout.preferredWidth: 20
                            Layout.preferredHeight: 20
                            Layout.alignment: Qt.AlignTop
                            Accessible.ignored: true
                        }

                        Text {
                            Layout.fillWidth: true
                            text: root.bridge.errorText
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppButton {
                            text: root.bridge.oneClickTorButtonText
                            accessibleText: qsTranslate("TorChatWidget", "Automatically install and start official Tor")
                            onClicked: root.bridge.oneClickTorSetup()
                        }

                        AppButton {
                            text: qsTranslate("TorChatWidget", "Tor Settings")
                            accessibleText: qsTranslate("TorChatWidget", "Open Tor chat settings")
                            onClicked: MainBridge.navigateTo(8)
                        }
                    }
                }
            }

            // Chat panel + online room panel
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 14

                // Main chat panel
                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 12
                    color: Theme.alpha(Theme.surface0, 0.55)
                    border.width: 1
                    border.color: Theme.alpha(Theme.surface1, 0.7)

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ListView {
                                reuseItems: true
                                id: chatList
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                anchors.topMargin: 12
                                anchors.bottomMargin: 8
                                Accessible.name: qsTranslate("TorChatWidget", "Anonymous Tor group chat messages")
                                clip: true
                                spacing: 8
                                boundsBehavior: Flickable.StopAtBounds
                                model: root.bridge.messagesModel
                                ScrollBar.vertical: ScrollBar {
                                    policy: chatList.contentHeight > chatList.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                                }

                                onCountChanged: Qt.callLater(chatList.positionViewAtEnd)

                                delegate: Item {
                                    id: messageItem
                                    required property int index
                                    required property string kindName
                                    required property string sender
                                    required property string content
                                    required property string timeText

                                    readonly property bool isUser: kindName === "user"
                                    readonly property bool isSystem: kindName === "system"
                                    readonly property bool isHidden: kindName === "hidden"
                                    readonly property bool isBubble: !isSystem && !isHidden
                                    readonly property bool isMuted: {
                                        root.bridge.mutedSenders;
                                        return root.bridge.isSenderMuted(messageItem.sender);
                                    }
                                    readonly property bool isBlocked: {
                                        root.bridge.blockedSenders;
                                        return root.bridge.isSenderBlocked(messageItem.sender);
                                    }
                                    readonly property real maxBubbleWidth: Math.max(160, chatList.width * 0.72)
                                    readonly property string senderLabel: messageItem.isUser
                                        ? qsTranslate("TorChatWidget", "%1 (you)").arg(messageItem.sender)
                                        : messageItem.sender
                                    readonly property string headerText: timeText.length > 0
                                                                            ? senderLabel + "  •  " + timeText
                                                                            : senderLabel

                                    width: chatList.width
                                    height: messageItem.isSystem ? systemText.implicitHeight + 8
                                          : messageItem.isHidden ? hiddenCard.height + 8
                                          : bubble.height + 8

                                    Text {
                                        id: systemText
                                        visible: messageItem.isSystem
                                        width: Math.min(chatList.width, messageItem.maxBubbleWidth + 120)
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        text: messageItem.timeText.length > 0
                                              ? "[" + messageItem.timeText + "] " + messageItem.content
                                              : messageItem.content
                                        color: Theme.subtext
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.smallSize
                                        font.italic: true
                                        horizontalAlignment: Text.AlignHCenter
                                        wrapMode: Text.WordWrap
                                        Accessible.role: Accessible.StaticText
                                        Accessible.name: messageItem.content
                                    }

                                    Rectangle {
                                        id: hiddenCard
                                        objectName: "torHiddenMessageCard"
                                        visible: messageItem.isHidden
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: Math.min(chatList.width, messageItem.maxBubbleWidth + 120)
                                        height: hiddenColumn.implicitHeight + 20
                                        radius: 12
                                        color: Theme.mantle
                                        border.width: 1
                                        border.color: Theme.surface1

                                        ColumnLayout {
                                            id: hiddenColumn
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.top: parent.top
                                            anchors.leftMargin: 12
                                            anchors.rightMargin: 12
                                            anchors.topMargin: 10
                                            spacing: Theme.spaceS

                                            Text {
                                                Layout.fillWidth: true
                                                text: messageItem.headerText
                                                color: Theme.alpha(Theme.text, 0.8)
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.smallSize
                                                font.weight: Font.DemiBold
                                                elide: Text.ElideRight
                                            }

                                            Text {
                                                Layout.fillWidth: true
                                                text: messageItem.content
                                                color: Theme.text
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.bodySize
                                                wrapMode: Text.WordWrap
                                            }

                                            Flow {
                                                Layout.fillWidth: true
                                                spacing: Theme.spaceS

                                                AppButton {
                                                    objectName: "torHiddenMuteButton"
                                                    text: messageItem.isBlocked
                                                          ? qsTranslate("TorChatWidget", "Blocked")
                                                          : (messageItem.isMuted
                                                             ? qsTranslate("TorChatWidget", "Unmute")
                                                             : qsTranslate("TorChatWidget", "Mute"))
                                                    enabled: !messageItem.isBlocked
                                                    quiet: true
                                                    accessibleText: messageItem.isMuted
                                                                    ? qsTranslate("TorChatWidget", "Unmute %1 locally").arg(messageItem.sender)
                                                                    : qsTranslate("TorChatWidget", "Mute %1 locally").arg(messageItem.sender)
                                                    onClicked: {
                                                        if (messageItem.isMuted) {
                                                            root.bridge.unmuteSender(messageItem.sender);
                                                        } else {
                                                            root.bridge.muteSender(messageItem.sender);
                                                        }
                                                    }
                                                }

                                                AppButton {
                                                    objectName: "torHiddenBlockButton"
                                                    text: messageItem.isBlocked
                                                          ? qsTranslate("TorChatWidget", "Unblock")
                                                          : qsTranslate("TorChatWidget", "Block")
                                                    quiet: true
                                                    accessibleText: messageItem.isBlocked
                                                                    ? qsTranslate("TorChatWidget", "Unblock %1 locally").arg(messageItem.sender)
                                                                    : qsTranslate("TorChatWidget", "Block %1 locally").arg(messageItem.sender)
                                                    onClicked: {
                                                        if (messageItem.isBlocked) {
                                                            root.bridge.unblockSender(messageItem.sender);
                                                        } else {
                                                            root.bridge.blockSender(messageItem.sender);
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }

                                    TextMetrics {
                                        id: headerMetrics
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.smallSize
                                        font.weight: Font.DemiBold
                                        text: messageItem.isBubble ? messageItem.headerText : ""
                                    }

                                    TextMetrics {
                                        id: bodyMetrics
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.bodySize
                                        text: messageItem.isBubble ? messageItem.content : ""
                                    }

                                    Rectangle {
                                        id: bubble
                                        visible: messageItem.isBubble
                                        x: messageItem.isUser ? messageItem.width - width : 0
                                        width: Math.min(messageItem.maxBubbleWidth,
                                                        Math.max(90, Math.max(headerMetrics.advanceWidth + 26,
                                                                              bodyMetrics.advanceWidth + 26)))
                                        height: bubbleContent.implicitHeight + 20
                                        radius: 10
                                        color: messageItem.isUser ? Theme.accent : Theme.mantle
                                        border.width: 1
                                        border.color: messageItem.isUser ? Theme.accent : Theme.surface1
                                        Accessible.role: Accessible.StaticText
                                        Accessible.name: messageItem.sender + ": " + messageItem.content

                                        ColumnLayout {
                                            id: bubbleContent
                                            anchors.left: parent.left
                                            anchors.right: parent.right
                                            anchors.top: parent.top
                                            anchors.leftMargin: 12
                                            anchors.rightMargin: 12
                                            anchors.topMargin: 9
                                            spacing: 3

                                            Text {
                                                Layout.fillWidth: true
                                                text: messageItem.headerText
                                                color: messageItem.isUser
                                                       ? Theme.alpha(Theme.onAccent, 0.8)
                                                       : Theme.alpha(Theme.text, 0.72)
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.smallSize
                                                font.weight: Font.DemiBold
                                                elide: Text.ElideRight
                                            }

                                            Text {
                                                Layout.fillWidth: true
                                                text: messageItem.content
                                                color: messageItem.isUser ? Theme.onAccent : Theme.text
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.bodySize
                                                wrapMode: Text.WordWrap
                                            }
                                        }
                                    }
                                }
                            }

                            EmptyState {
                                anchors.fill: parent
                                anchors.margins: 18
                                visible: chatList.count === 0
                                iconSource: "qrc:/icons/tor.svg"
                                message: root.bridge.joined
                                         ? qsTranslate("TorChatWidget", "No messages yet. Be kind and say hello when you are ready.")
                                         : qsTranslate("TorChatWidget", "Not connected yet. Connect over Tor to join the anonymous community room.")
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            color: Theme.alpha(Theme.surface1, 0.55)
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 12
                            Layout.rightMargin: 12
                            Layout.topMargin: 10
                            spacing: 8

                            AppTextField {
                                id: inputField
                                objectName: "torChatInputField"
                                Layout.fillWidth: true
                                implicitHeight: 40
                                topPadding: 6
                                bottomPadding: 6
                                enabled: root.bridge.joined && !root.bridge.moderationBusy
                                         && !root.bridge.chatLocked
                                placeholderText: root.bridge.moderationBusy
                                                 ? qsTranslate("TorChatWidget", "Checking message on this device.")
                                                 : qsTranslate("TorChatWidget", "Message %1 anonymously over Tor.").arg(root.bridge.channel)
                                accessibleText: qsTranslate("TorChatWidget", "Anonymous group message input")
                                onAccepted: root.sendDraft()
                            }

                            AppButton {
                                objectName: "torSendButton"
                                implicitHeight: 40
                                leftPadding: 18
                                rightPadding: 18
                                topPadding: 0
                                bottomPadding: 0
                                text: root.bridge.moderationBusy
                                      ? qsTranslate("TorChatWidget", "Checking.")
                                      : qsTranslate("TorChatWidget", "Send")
                                primary: true
                                accessibleText: qsTranslate("TorChatWidget", "Send anonymous group message")
                                enabled: root.bridge.joined && !root.bridge.moderationBusy
                                         && inputField.text.trim().length > 0
                                onClicked: root.sendDraft()
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.leftMargin: 14
                            Layout.rightMargin: 12
                            Layout.topMargin: 6
                            visible: root.bridge.moderationBusy
                            text: qsTranslate("TorChatWidget", "Checking this message locally before sending.")
                            color: Theme.subtext
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.smallSize
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.leftMargin: 14
                            Layout.rightMargin: 12
                            Layout.topMargin: 5
                            Layout.bottomMargin: 10
                            text: qsTranslate("TorChatWidget", "Messages are never saved centrally and disappear when you disconnect or lock Moodboost.")
                            color: Theme.subtext
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.smallSize
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Online participants panel
                Rectangle {
                    Layout.preferredWidth: Math.min(250, Math.max(190, root.width * 0.2))
                    Layout.fillHeight: true
                    radius: 12
                    color: Theme.alpha(Theme.surface0, 0.55)
                    border.width: 1
                    border.color: Theme.alpha(Theme.surface1, 0.7)

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 8

                        Text {
                            Layout.fillWidth: true
                            text: qsTranslate("TorChatWidget", "Online in Room (%1)").arg(root.bridge.participants.length)
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            ListView {
                                reuseItems: true
                                id: peersList
                                anchors.fill: parent
                                visible: root.bridge.participants.length > 0
                                Accessible.name: qsTranslate("TorChatWidget", "Online anonymous group participants")
                                clip: true
                                spacing: 4
                                boundsBehavior: Flickable.StopAtBounds
                                model: root.bridge.participants
                                ScrollBar.vertical: ScrollBar {
                                    policy: peersList.contentHeight > peersList.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                                }

                                delegate: Item {
                                    id: peerItem
                                    required property int index
                                    required property string modelData

                                    readonly property bool isMe: peerItem.modelData.toLowerCase()
                                                                 === root.bridge.nickname.toLowerCase()
                                    readonly property bool isMuted: {
                                        root.bridge.mutedSenders;
                                        return root.bridge.isSenderMuted(peerItem.modelData);
                                    }
                                    readonly property bool isBlocked: {
                                        root.bridge.blockedSenders;
                                        return root.bridge.isSenderBlocked(peerItem.modelData);
                                    }

                                    width: peersList.width
                                    height: Math.max(32, peerRow.implicitHeight + 4)

                                    RowLayout {
                                        id: peerRow
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        spacing: 6

                                        Rectangle {
                                            Layout.preferredWidth: 7
                                            Layout.preferredHeight: 7
                                            Layout.alignment: Qt.AlignVCenter
                                            radius: 3.5
                                            color: Theme.green
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: peerItem.isMe
                                                  ? qsTranslate("TorChatWidget", "%1 (you)").arg(peerItem.modelData)
                                                  : peerItem.modelData
                                            color: Theme.text
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.bodySize
                                            elide: Text.ElideRight
                                        }

                                        AppButton {
                                            objectName: "peerMuteButton"
                                            visible: !peerItem.isMe
                                            enabled: !peerItem.isBlocked
                                            implicitHeight: 26
                                            leftPadding: 8
                                            rightPadding: 8
                                            topPadding: 0
                                            bottomPadding: 0
                                            quiet: true
                                            text: peerItem.isMuted
                                                  ? qsTranslate("TorChatWidget", "Unmute")
                                                  : qsTranslate("TorChatWidget", "Mute")
                                            accessibleText: peerItem.isMuted
                                                            ? qsTranslate("TorChatWidget", "Unmute %1 locally").arg(peerItem.modelData)
                                                            : qsTranslate("TorChatWidget", "Mute %1 locally").arg(peerItem.modelData)
                                            onClicked: {
                                                if (peerItem.isMuted) {
                                                    root.bridge.unmuteSender(peerItem.modelData);
                                                } else {
                                                    root.bridge.muteSender(peerItem.modelData);
                                                }
                                            }
                                        }

                                        AppButton {
                                            objectName: "peerBlockButton"
                                            visible: !peerItem.isMe
                                            implicitHeight: 26
                                            leftPadding: 8
                                            rightPadding: 8
                                            topPadding: 0
                                            bottomPadding: 0
                                            quiet: true
                                            text: peerItem.isBlocked
                                                  ? qsTranslate("TorChatWidget", "Unblock")
                                                  : qsTranslate("TorChatWidget", "Block")
                                            accessibleText: peerItem.isBlocked
                                                            ? qsTranslate("TorChatWidget", "Unblock %1 locally").arg(peerItem.modelData)
                                                            : qsTranslate("TorChatWidget", "Block %1 locally").arg(peerItem.modelData)
                                            onClicked: {
                                                if (peerItem.isBlocked) {
                                                    root.bridge.unblockSender(peerItem.modelData);
                                                } else {
                                                    root.bridge.blockSender(peerItem.modelData);
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            EmptyState {
                                anchors.fill: parent
                                visible: root.bridge.participants.length === 0
                                iconSource: "qrc:/icons/tor.svg"
                                message: root.bridge.joined
                                         ? qsTranslate("TorChatWidget", "No one else is online in the room yet.")
                                         : qsTranslate("TorChatWidget", "Connect over Tor to see who is online.")
                            }
                        }
                    }
                }
            }
        }
    }
}
