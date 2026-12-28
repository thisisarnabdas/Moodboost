pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

Rectangle {
    id: root
    objectName: "profilePage"
    color: Theme.base
    readonly property ProfileBridge bridge: MainBridge.profileBridge
    property bool advancedExpanded: false

    component SettingLabel: Text {
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        font.weight: Font.DemiBold
        wrapMode: Text.WordWrap
        Layout.preferredWidth: 185
        Layout.minimumWidth: 120
        Layout.alignment: Qt.AlignVCenter
    }

    component CardTitle: Text {
        Layout.fillWidth: true
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.headingSize
        font.weight: Font.DemiBold
        wrapMode: Text.WordWrap
    }

    component BodyNote: Text {
        Layout.fillWidth: true
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        wrapMode: Text.WordWrap
    }

    component SectionDivider: Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: Theme.alpha(Theme.surface1, 0.6)
    }

    component SecurePassphraseField: PassphraseField {
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.inputMinHeight
        fontFamily: Theme.fontFamily
        fontPixelSize: Theme.bodySize
        textColor: Theme.text
        mutedColor: Theme.subtext
        backgroundColor: Theme.surface0
        borderColor: Theme.surface1
        accentColor: Theme.accent
    }

    function lockReasonText(key) {
        switch (key) {
        case "abuse": return qsTranslate("ProfileWidget", "abuse or harassment")
        case "sexual": return qsTranslate("ProfileWidget", "sexual content")
        case "threat": return qsTranslate("ProfileWidget", "threats or violence")
        case "spam": return qsTranslate("ProfileWidget", "spam")
        default: return qsTranslate("ProfileWidget", "messages that break the group chat rules")
        }
    }

    function syncHelplinePromptDialog() {
        if (root.bridge.helplineCountryPromptVisible) {
            if (!helplinePromptDialog.opened) {
                helplinePromptCombo.currentIndex = root.bridge.helplineCountryIndex >= 0
                                                    ? root.bridge.helplineCountryIndex : 0;
                helplinePromptDialog.open();
            }
        } else if (helplinePromptDialog.opened) {
            helplinePromptDialog.close();
        }
    }

    function closeDialogs() {
        inlineCurrentPassField.clear();
        inlineNewPassField.clear();
        inlineConfirmPassField.clear();
        changePassDialog.close();
        wipeDialog.close();
        oneClickTorConfirm.close();
        removeTorConfirm.close();
        torConsentDialog.close();
        helplinePromptDialog.close();
    }

    Component.onCompleted: {
        root.bridge.loadSettingsIntoUi();
        root.syncHelplinePromptDialog();
    }

    Connections {
        target: root.bridge
        function onPassphraseChangeSucceeded() {
            changePassDialog.close();
            inlineCurrentPassField.clear();
            inlineNewPassField.clear();
            inlineConfirmPassField.clear();
        }
        function onWipeSucceeded() {
            wipeDialog.close();
        }
        function onFormChanged() {
            root.syncHelplinePromptDialog();
        }
    }

    PageScroll {
        anchors.fill: parent

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceM

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceS

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("ProfileWidget", "Profile & Settings")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.titleSize
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("ProfileWidget", "Make Moodboost feel right for you. Changes save automatically.")
                    color: Theme.subtext
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    visible: root.bridge.autoSaveError.length > 0
                    text: root.bridge.autoSaveError
                    color: Theme.red
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                    Accessible.role: Accessible.AlertMessage
                }
            }

            // 1. General
            AppCard {
                id: generalCard
                Layout.fillWidth: true
                implicitHeight: generalColumn.implicitHeight + generalCard.padding * 2

                ColumnLayout {
                    id: generalColumn
                    anchors.fill: parent
                    anchors.margins: generalCard.padding
                    spacing: Theme.spaceM

                    CardTitle {
                        text: qsTranslate("ProfileWidget", "General")
                    }

                    AppCheckBox {
                        id: darkModeCheck
                        Layout.fillWidth: true
                        text: qsTranslate("ProfileWidget", "Dark mode")
                        accessibleText: qsTranslate("ProfileWidget", "Dark mode")
                        onToggled: root.bridge.themeIndex = darkModeCheck.checked ? 2 : 1
                        Binding {
                            target: darkModeCheck
                            property: "checked"
                            value: Theme.dark
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        SettingLabel {
                            text: qsTranslate("ProfileWidget", "Name")
                        }

                        AppTextField {
                            id: displayNameField
                            Layout.fillWidth: true
                            accessibleText: qsTranslate("ProfileWidget", "Name")
                            onTextEdited: root.bridge.displayName = displayNameField.text
                            Binding {
                                target: displayNameField
                                property: "text"
                                value: root.bridge.displayName
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        SettingLabel {
                            text: qsTranslate("ProfileWidget", "Theme")
                        }

                        AppComboBox {
                            id: themeCombo
                            Layout.fillWidth: true
                            model: [
                                qsTranslate("ProfileWidget", "Automatic"),
                                qsTranslate("ProfileWidget", "Light"),
                                qsTranslate("ProfileWidget", "Dark")
                            ]
                            accessibleText: qsTranslate("ProfileWidget", "Theme mode")
                            onActivated: root.bridge.themeIndex = themeCombo.currentIndex
                            Binding {
                                target: themeCombo
                                property: "currentIndex"
                                value: root.bridge.themeIndex
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        SettingLabel {
                            text: qsTranslate("ProfileWidget", "Text size")
                        }

                        AppSlider {
                            id: textScaleSlider
                            Layout.fillWidth: true
                            from: 85
                            to: 150
                            stepSize: 5
                            accessibleText: qsTranslate("ProfileWidget", "Text size percentage")
                            onMoved: root.bridge.textScale = Math.round(value)
                            Binding {
                                target: textScaleSlider
                                property: "value"
                                value: root.bridge.textScale
                            }
                        }

                        Text {
                            Layout.preferredWidth: 52
                            horizontalAlignment: Text.AlignRight
                            text: root.bridge.textScale + "%"
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        SettingLabel {
                            text: qsTranslate("ProfileWidget", "Language")
                        }

                        AppComboBox {
                            id: languageCombo
                            Layout.fillWidth: true
                            model: [
                                qsTranslate("ProfileWidget", "English"),
                                qsTranslate("ProfileWidget", "Español"),
                                qsTranslate("ProfileWidget", "বাংলা (Bengali)")
                            ]
                            accessibleText: qsTranslate("ProfileWidget", "Interface language")
                            onActivated: root.bridge.languageIndex = languageCombo.currentIndex
                            Binding {
                                target: languageCombo
                                property: "currentIndex"
                                value: root.bridge.languageIndex
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        SettingLabel {
                            text: qsTranslate("ProfileWidget", "Helpline country")
                        }

                        AppComboBox {
                            id: helplineCountryCombo
                            Layout.fillWidth: true
                            model: root.bridge.helplineCountries
                            accessibleText: qsTranslate("ProfileWidget", "Helpline country")
                            onActivated: root.bridge.helplineCountryIndex = helplineCountryCombo.currentIndex
                            Binding {
                                target: helplineCountryCombo
                                property: "currentIndex"
                                value: root.bridge.helplineCountryIndex
                            }
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppCheckBox {
                            id: reduceMotionCheck
                            Layout.fillWidth: true
                            text: qsTranslate("ProfileWidget", "Reduce motion")
                            accessibleText: qsTranslate("ProfileWidget", "Reduce motion")
                            onToggled: root.bridge.reduceMotion = reduceMotionCheck.checked
                            Binding {
                                target: reduceMotionCheck
                                property: "checked"
                                value: root.bridge.reduceMotion
                            }
                        }

                        BodyNote {
                            Layout.leftMargin: 60
                            color: Theme.subtext
                            text: qsTranslate("ProfileWidget", "Use simple fades instead of slides. Breathing exercises still show each phase and countdown.")
                        }
                    }

                    BodyNote {
                        color: Theme.subtext
                        text: qsTranslate("ProfileWidget", "Theme, text size, and language are stored unencrypted in the vault file's readable header so the unlock screen can match them.")
                    }
                }
            }


            // Vault, passphrase & backup (Android Settings layout)
            AppCard {
                id: vaultCard
                objectName: "profileVaultCard"
                Layout.fillWidth: true
                implicitHeight: vaultColumn.implicitHeight + vaultCard.padding * 2

                FileDialog {
                    id: inlineExportFileDialog
                    title: qsTranslate("MainWindow", "Export Encrypted Vault Backup")
                    fileMode: FileDialog.SaveFile
                    defaultSuffix: "jwe"
                    nameFilters: [qsTranslate("MainWindow", "Moodboost Encrypted Vault (*.jwe)"), qsTranslate("MainWindow", "All Files (*)")]
                    selectedFile: MainBridge.urlForPath(MainBridge.defaultBackupPath())
                    onAccepted: MainBridge.exportBackup(MainBridge.localPath(selectedFile))
                }

                ColumnLayout {
                    id: vaultColumn
                    anchors.fill: parent
                    anchors.margins: vaultCard.padding
                    spacing: Theme.spaceM

                    CardTitle {
                        text: qsTranslate("ProfileWidget", "Vault unlocked")
                    }

                    BodyNote {
                        color: Theme.subtext
                        text: qsTranslate("ProfileWidget", "Your journal is encrypted on this computer.")
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        AppTextField {
                            id: vaultDisplayNameField
                            Layout.fillWidth: true
                            accessibleText: qsTranslate("ProfileWidget", "Display name (greeting)")
                            placeholderText: qsTranslate("ProfileWidget", "Display name (greeting)")
                            Component.onCompleted: text = root.bridge.displayName
                            Connections {
                                target: root.bridge
                                function onFormChanged() {
                                    if (!vaultDisplayNameField.activeFocus)
                                        vaultDisplayNameField.text = root.bridge.displayName;
                                }
                            }
                        }

                        AppButton {
                            text: qsTranslate("ProfileWidget", "Save name")
                            quiet: true
                            onClicked: root.bridge.displayName = vaultDisplayNameField.text
                        }
                    }

                    CardTitle {
                        text: qsTranslate("ProfileWidget", "Change passphrase")
                    }

                    SecurePassphraseField {
                        id: inlineCurrentPassField
                        placeholder: qsTranslate("ProfileWidget", "Current passphrase")
                        enabled: !root.bridge.changePassphraseBusy
                    }

                    SecurePassphraseField {
                        id: inlineNewPassField
                        placeholder: qsTranslate("ProfileWidget", "New passphrase (10+ characters)")
                        enabled: !root.bridge.changePassphraseBusy
                    }

                    SecurePassphraseField {
                        id: inlineConfirmPassField
                        placeholder: qsTranslate("ProfileWidget", "Confirm new passphrase")
                        enabled: !root.bridge.changePassphraseBusy
                    }

                    BodyNote {
                        visible: root.bridge.changePassphraseError.length > 0
                        color: Theme.red
                        text: root.bridge.changePassphraseError
                        Accessible.role: Accessible.AlertMessage
                    }

                    AppButton {
                        Layout.fillWidth: true
                        text: qsTranslate("ProfileWidget", "Change passphrase")
                        primary: true
                        enabled: !root.bridge.changePassphraseBusy
                                 && inlineCurrentPassField.hasText
                                 && inlineNewPassField.length >= 10
                                 && inlineConfirmPassField.hasText
                        onClicked: root.bridge.changePassphrase(inlineCurrentPassField, inlineNewPassField, inlineConfirmPassField)
                    }

                    AppButton {
                        Layout.fillWidth: true
                        text: qsTranslate("ProfileWidget", "Lock vault now")
                        primary: true
                        onClicked: MainBridge.lockVault()
                    }

                    CardTitle {
                        text: qsTranslate("ProfileWidget", "Encrypted backup (.jwe)")
                    }

                    BodyNote {
                        color: Theme.subtext
                        text: qsTranslate("ProfileWidget", "A backup is an exact encrypted copy of this vault file and uses the same passphrase.")
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        AppButton {
                            text: qsTranslate("ProfileWidget", "Export backup")
                            quiet: true
                            enabled: !MainBridge.backupBusy
                            onClicked: inlineExportFileDialog.open()
                        }

                        AppButton {
                            text: qsTranslate("ProfileWidget", "Import backup")
                            quiet: true
                            enabled: !MainBridge.backupBusy
                            onClicked: MainBridge.requestBackupImport()
                        }
                    }

                    BodyNote {
                        visible: MainBridge.backupStatus.length > 0
                        color: Theme.subtext
                        text: MainBridge.backupStatus
                    }
                }
            }

            // 2. Reminders
            AppCard {
                id: remindersCard
                Layout.fillWidth: true
                implicitHeight: remindersColumn.implicitHeight + remindersCard.padding * 2

                ColumnLayout {
                    id: remindersColumn
                    anchors.fill: parent
                    anchors.margins: remindersCard.padding
                    spacing: Theme.spaceM

                    CardTitle {
                        text: qsTranslate("ProfileWidget", "Reminders")
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        AppCheckBox {
                            id: reminderCheck
                            Layout.fillWidth: true
                            text: qsTranslate("ProfileWidget", "Daily reminder")
                            accessibleText: qsTranslate("ProfileWidget", "Daily reminder")
                            onToggled: root.bridge.dailyReminderEnabled = reminderCheck.checked
                            Binding {
                                target: reminderCheck
                                property: "checked"
                                value: root.bridge.dailyReminderEnabled
                            }
                        }

                        AppTextField {
                            id: reminderTimeField
                            Layout.preferredWidth: 110
                            visible: root.bridge.dailyReminderEnabled
                            horizontalAlignment: TextInput.AlignHCenter
                            accessibleText: qsTranslate("ProfileWidget", "Reminder time")
                            onTextEdited: root.bridge.reminderTime = reminderTimeField.text
                            Binding {
                                target: reminderTimeField
                                property: "text"
                                value: root.bridge.reminderTime
                            }
                        }
                    }
                }
            }

            // 3. Privacy & Lock
            AppCard {
                id: privacyCard
                Layout.fillWidth: true
                implicitHeight: privacyColumn.implicitHeight + privacyCard.padding * 2

                ColumnLayout {
                    id: privacyColumn
                    anchors.fill: parent
                    anchors.margins: privacyCard.padding
                    spacing: Theme.spaceM

                    CardTitle {
                        text: qsTranslate("ProfileWidget", "Privacy & Lock")
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        SettingLabel {
                            text: qsTranslate("ProfileWidget", "Auto-lock after")
                        }

                        AppSlider {
                            id: autoLockSlider
                            Layout.fillWidth: true
                            from: 1
                            to: 60
                            stepSize: 1
                            accessibleText: qsTranslate("ProfileWidget", "Auto-lock after inactivity in minutes")
                            onMoved: root.bridge.autoLockMinutes = Math.round(value)
                            Binding {
                                target: autoLockSlider
                                property: "value"
                                value: root.bridge.autoLockMinutes
                            }
                        }

                        Text {
                            Layout.preferredWidth: 66
                            horizontalAlignment: Text.AlignRight
                            text: qsTranslate("ProfileWidget", "%1 min").arg(root.bridge.autoLockMinutes)
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                        }
                    }

                    AppCheckBox {
                        id: lockOnMinimizeCheck
                        visible: MainBridge.minimizeDetectionSupported
                        Layout.fillWidth: true
                        text: qsTranslate("ProfileWidget", "Lock when window is minimized")
                        accessibleText: qsTranslate("ProfileWidget", "Lock when window is minimized")
                        onToggled: root.bridge.lockOnMinimize = lockOnMinimizeCheck.checked
                        Binding {
                            target: lockOnMinimizeCheck
                            property: "checked"
                            value: root.bridge.lockOnMinimize
                        }
                    }

                    BodyNote {
                        visible: !MainBridge.minimizeDetectionSupported
                        color: Theme.subtext
                        text: qsTranslate("ProfileWidget", "Minimize detection isn't available on this display server. Auto-lock after inactivity still protects your journal.")
                    }

                    AppCheckBox {
                        id: closeToTrayCheck
                        visible: MainBridge.trayAvailable
                        Layout.fillWidth: true
                        text: qsTranslate("ProfileWidget", "Close window to system tray")
                        accessibleText: qsTranslate("ProfileWidget", "Close window to system tray")
                        onToggled: root.bridge.closeToTray = closeToTrayCheck.checked
                        Binding {
                            target: closeToTrayCheck
                            property: "checked"
                            value: root.bridge.closeToTray
                        }
                    }

                }
            }

            // 4. Extra Features
            AppCard {
                id: extraCard
                Layout.fillWidth: true
                implicitHeight: extraColumn.implicitHeight + extraCard.padding * 2

                ColumnLayout {
                    id: extraColumn
                    anchors.fill: parent
                    anchors.margins: extraCard.padding
                    spacing: Theme.spaceM

                    CardTitle {
                        text: qsTranslate("ProfileWidget", "Extra Features")
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppCheckBox {
                            id: onlineContentCheck
                            Layout.fillWidth: true
                            text: qsTranslate("ProfileWidget", "Online library & suggestions")
                            accessibleText: qsTranslate("ProfileWidget", "Online library and suggestions")
                            onToggled: root.bridge.onlineContentEnabled = onlineContentCheck.checked
                            Binding {
                                target: onlineContentCheck
                                property: "checked"
                                value: root.bridge.onlineContentEnabled
                            }
                        }

                        BodyNote {
                            Layout.leftMargin: 60
                            text: qsTranslate("ProfileWidget", "Search and play books, songs, talks, and videos from Internet Archive.")
                        }

                        BodyNote {
                            Layout.leftMargin: 60
                            color: Theme.subtext
                            text: qsTranslate("ProfileWidget", "When on, searches, excerpts, and media load from archive.org, which sees your IP address and search terms.")
                        }
                    }

                    SectionDivider {}

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppCheckBox {
                            id: gameMoodTuningCheck
                            Layout.fillWidth: true
                            text: qsTranslate("ProfileWidget", "Mood-aware games")
                            accessibleText: qsTranslate("ProfileWidget", "Mood-aware games")
                            onToggled: root.bridge.gameMoodTuningEnabled = gameMoodTuningCheck.checked
                            Binding {
                                target: gameMoodTuningCheck
                                property: "checked"
                                value: root.bridge.gameMoodTuningEnabled
                            }
                        }

                        BodyNote {
                            Layout.leftMargin: 60
                            text: qsTranslate("ProfileWidget", "Gently tunes game recommendations and pace to your mood.")
                        }
                    }

                    SectionDivider {}

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Theme.spaceS

                            AppCheckBox {
                                id: aiEnableCheck
                                objectName: "aiEnableCheck"
                                Layout.fillWidth: true
                                text: qsTranslate("ProfileWidget", "Local AI companion")
                                accessibleText: qsTranslate("ProfileWidget", "Local AI companion")
                                onToggled: root.bridge.aiEnabled = aiEnableCheck.checked
                                Binding {
                                    target: aiEnableCheck
                                    property: "checked"
                                    value: root.bridge.aiEnabled
                                }
                            }

                            BodyNote {
                                Layout.leftMargin: 60
                                text: qsTranslate("ProfileWidget", "Chat and get gentle reflections with a local AI model on this computer.")
                            }
                        }

                        BodyNote {
                            visible: root.bridge.aiEnabled
                            Layout.leftMargin: 60
                            color: Theme.subtext
                            text: qsTranslate("ProfileWidget", "Chat messages are cleared when you lock Moodboost, start a new chat, or quit. Downloading the companion happens securely inside the chat screen; your journal isn't sent online.")
                        }
                    }

                    SectionDivider {}

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: Theme.spaceS

                            AppCheckBox {
                                id: torChatEnableCheck
                                objectName: "torChatEnableCheck"
                                Layout.fillWidth: true
                                text: qsTranslate("ProfileWidget", "Anonymous group chat over Tor")
                                accessibleText: qsTranslate("ProfileWidget", "Anonymous group chat over Tor")
                                enabled: !root.bridge.torChatLocked
                                onToggled: {
                                    if (torChatEnableCheck.checked) {
                                        if (!root.bridge.torChatEnabled) {
                                            torConsentDialog.open();
                                        }
                                    } else if (root.bridge.torChatEnabled) {
                                        root.bridge.torChatEnabled = false;
                                    }
                                }
                                Binding {
                                    target: torChatEnableCheck
                                    property: "checked"
                                    value: root.bridge.torChatEnabled
                                }
                            }

                            BodyNote {
                                Layout.leftMargin: 60
                                text: qsTranslate("ProfileWidget", "Join an anonymous group conversation over Tor. Messages aren't saved.")
                            }

                            BodyNote {
                                objectName: "torChatLockedNotice"
                                visible: root.bridge.torChatLocked
                                Layout.leftMargin: 60
                                text: qsTranslate("ProfileWidget", "Group chat is locked until %1 because of %2. This lock stays even after restarting Moodboost or deleting this journal.").arg(root.bridge.torChatLockedUntilText, root.lockReasonText(root.bridge.torChatLockedCategory))
                            }
                        }

                        ColumnLayout {
                            visible: root.bridge.torChatEnabled
                                     && !root.bridge.torChatLocked
                            Layout.fillWidth: true
                            Layout.leftMargin: 60
                            spacing: Theme.spaceS

                            BodyNote {
                                visible: text.length > 0
                                text: root.bridge.torProbeStatusText
                            }

                            AppProgressBar {
                                Layout.fillWidth: true
                                visible: root.bridge.torSetupProgressVisible
                                from: 0
                                to: 100
                                value: root.bridge.torSetupProgressValue
                                indeterminate: root.bridge.torSetupProgressIndeterminate
                                accessibleText: qsTranslate("ProfileWidget", "Tor setup progress")
                            }

                            Flow {
                                Layout.fillWidth: true
                                spacing: Theme.spaceS

                                AppButton {
                                    text: root.bridge.oneClickTorButtonText
                                    enabled: root.bridge.oneClickTorEnabled
                                    accessibleText: qsTranslate("ProfileWidget", "Set up and start Tor")
                                    onClicked: {
                                        if (root.bridge.torInstalled) {
                                            root.bridge.oneClickTorSetup();
                                        } else {
                                            oneClickTorConfirm.open();
                                        }
                                    }
                                }

                                AppButton {
                                    visible: root.bridge.cancelTorVisible
                                    text: qsTranslate("ProfileWidget", "Cancel setup")
                                    accessibleText: qsTranslate("ProfileWidget", "Cancel Tor setup")
                                    onClicked: root.bridge.cancelTorSetup()
                                }

                                AppButton {
                                    text: qsTranslate("ProfileWidget", "Stop Tor")
                                    enabled: root.bridge.stopTorEnabled
                                    accessibleText: qsTranslate("ProfileWidget", "Stop Tor")
                                    onClicked: root.bridge.stopTor()
                                }
                            }

                            BodyNote {
                                color: Theme.subtext
                                text: qsTranslate("ProfileWidget", "Uses Tor with a random nickname to join %1. Messages are never saved.").arg(root.bridge.channel)
                            }
                        }
                    }
                }
            }

            // 5. Advanced (hidden unless group chat is enabled)
            AppCard {
                id: advancedCard
                objectName: "profileAdvancedCard"
                Layout.fillWidth: true
                visible: root.bridge.torChatEnabled
                implicitHeight: advancedColumn.implicitHeight + advancedCard.padding * 2

                onVisibleChanged: {
                    if (!visible) {
                        root.advancedExpanded = false;
                    }
                }

                ColumnLayout {
                    id: advancedColumn
                    anchors.fill: parent
                    anchors.margins: advancedCard.padding
                    spacing: Theme.spaceM
                    visible: advancedCard.visible

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        CardTitle {
                            text: qsTranslate("ProfileWidget", "Advanced")
                        }

                        AppButton {
                            text: root.advancedExpanded
                                  ? qsTranslate("ProfileWidget", "Hide")
                                  : qsTranslate("ProfileWidget", "Show")
                            quiet: true
                            accessibleText: root.advancedExpanded
                                            ? qsTranslate("ProfileWidget", "Hide advanced settings")
                                            : qsTranslate("ProfileWidget", "Show advanced settings")
                            onClicked: root.advancedExpanded = !root.advancedExpanded
                        }
                    }

                    ColumnLayout {
                        visible: root.advancedExpanded
                        Layout.fillWidth: true
                        spacing: Theme.spaceM

                        ColumnLayout {
                            visible: root.bridge.torChatEnabled
                            Layout.fillWidth: true
                            spacing: Theme.spaceM

                            Text {
                                Layout.fillWidth: true
                                text: qsTranslate("ProfileWidget", "Tor group chat")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.bodySize
                                font.weight: Font.DemiBold
                                wrapMode: Text.WordWrap
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.spaceM

                                SettingLabel {
                                    text: qsTranslate("ProfileWidget", "Proxy")
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.spaceS

                                    AppTextField {
                                        id: torSocksHostField
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 110
                                        placeholderText: "127.0.0.1"
                                        accessibleText: qsTranslate("ProfileWidget", "Tor SOCKS5 proxy host")
                                        onTextEdited: root.bridge.torSocksHost = torSocksHostField.text
                                        Binding {
                                            target: torSocksHostField
                                            property: "text"
                                            value: root.bridge.torSocksHost
                                        }
                                    }

                                    AppTextField {
                                        id: torSocksPortField
                                        Layout.preferredWidth: 88
                                        horizontalAlignment: Text.AlignHCenter
                                        hoverEnabled: true
                                        accessibleText: qsTranslate("ProfileWidget", "Tor SOCKS5 proxy port")
                                        validator: IntValidator { bottom: 1; top: 65535 }
                                        onTextEdited: {
                                            const port = parseInt(torSocksPortField.text, 10);
                                            if (!isNaN(port) && port >= 1 && port <= 65535) {
                                                root.bridge.torSocksPort = port;
                                            }
                                        }
                                        onEditingFinished: torSocksPortField.text = String(root.bridge.torSocksPort)
                                        Binding {
                                            target: torSocksPortField
                                            property: "text"
                                            value: String(root.bridge.torSocksPort)
                                        }
                                        ToolTip.visible: torSocksPortField.hovered
                                        ToolTip.text: qsTranslate("ProfileWidget", "9050 for Tor, 9150 for Tor Browser")
                                        ToolTip.delay: 400
                                    }
                                }
                            }

                            Flow {
                                Layout.fillWidth: true
                                Layout.leftMargin: 201
                                spacing: Theme.spaceS

                                AppButton {
                                    text: qsTranslate("ProfileWidget", "Test proxy")
                                    enabled: root.bridge.testTorProxyEnabled
                                    accessibleText: qsTranslate("ProfileWidget", "Test Tor proxy")
                                    onClicked: root.bridge.testTorProxy()
                                }

                                AppButton {
                                    text: qsTranslate("ProfileWidget", "Reset defaults")
                                    accessibleText: qsTranslate("ProfileWidget", "Reset Tor defaults")
                                    onClicked: root.bridge.resetTorDefaults()
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.spaceM

                                SettingLabel {
                                    text: qsTranslate("ProfileWidget", "Relay")
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.spaceS

                                    AppTextField {
                                        id: torOnionHostField
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 120
                                        placeholderText: root.bridge.defaultOnionHost
                                        accessibleText: qsTranslate("ProfileWidget", "Tor relay hostname")
                                        onTextEdited: root.bridge.torOnionHost = torOnionHostField.text
                                        Binding {
                                            target: torOnionHostField
                                            property: "text"
                                            value: root.bridge.torOnionHost
                                        }
                                    }

                                    AppTextField {
                                        id: torOnionPortField
                                        Layout.preferredWidth: 84
                                        horizontalAlignment: Text.AlignHCenter
                                        accessibleText: qsTranslate("ProfileWidget", "Tor relay port")
                                        validator: IntValidator { bottom: 1; top: 65535 }
                                        onTextEdited: {
                                            const port = parseInt(torOnionPortField.text, 10);
                                            if (!isNaN(port) && port >= 1 && port <= 65535) {
                                                root.bridge.torOnionPort = port;
                                            }
                                        }
                                        onEditingFinished: torOnionPortField.text = String(root.bridge.torOnionPort)
                                        Binding {
                                            target: torOnionPortField
                                            property: "text"
                                            value: String(root.bridge.torOnionPort)
                                        }
                                    }

                                    AppCheckBox {
                                        id: torUseTlsCheck
                                        text: qsTranslate("ProfileWidget", "TLS")
                                        accessibleText: qsTranslate("ProfileWidget", "Use TLS")
                                        Layout.alignment: Qt.AlignVCenter
                                        onToggled: root.bridge.torOnionUseTls = torUseTlsCheck.checked
                                        Binding {
                                            target: torUseTlsCheck
                                            property: "checked"
                                            value: root.bridge.torOnionUseTls
                                        }
                                        ToolTip.visible: torUseTlsCheck.hovered
                                        ToolTip.text: qsTranslate("ProfileWidget", "Use TLS for relay ports that require it")
                                        ToolTip.delay: 400
                                    }
                                }
                            }

                            Flow {
                                Layout.fillWidth: true
                                Layout.leftMargin: 201
                                spacing: Theme.spaceS

                                AppButton {
                                    text: qsTranslate("ProfileWidget", "Update Tor")
                                    enabled: root.bridge.updateTorEnabled
                                    accessibleText: qsTranslate("ProfileWidget", "Update Tor")
                                    onClicked: root.bridge.updateTor()
                                }

                                AppButton {
                                    text: qsTranslate("ProfileWidget", "Remove Tor…")
                                    enabled: root.bridge.removeTorEnabled
                                    accessibleText: qsTranslate("ProfileWidget", "Remove built-in Tor")
                                    onClicked: removeTorConfirm.open()
                                }
                            }
                        }
                    }
                }
            }

            // 6. Help & About
            AppCard {
                id: helpCard
                objectName: "profileHelpCard"
                Layout.fillWidth: true
                implicitHeight: helpColumn.implicitHeight + helpCard.padding * 2

                ColumnLayout {
                    id: helpColumn
                    anchors.fill: parent
                    anchors.margins: helpCard.padding
                    spacing: Theme.spaceM

                    CardTitle {
                        text: qsTranslate("ProfileWidget", "Help & About")
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppButton {
                            text: qsTranslate("ProfileWidget", "About Moodboost")
                            accessibleText: qsTranslate("ProfileWidget", "About Moodboost")
                            onClicked: MainBridge.requestAboutDialog()
                        }

                        AppButton {
                            text: qsTranslate("ProfileWidget", "Need help now?")
                            accessibleText: qsTranslate("ProfileWidget", "Open support and crisis resources")
                            onClicked: MainBridge.openSupportDialog()
                        }

                        AppButton {
                            text: qsTranslate("ProfileWidget", "Send feedback")
                            accessibleText: qsTranslate("ProfileWidget", "Send feedback")
                            onClicked: MainBridge.requestFeedbackDialog()
                        }
                    }
                }
            }

            // 7. Delete this journal (separate, at the bottom)
            AppCard {
                id: deleteCard
                objectName: "profileDeleteCard"
                Layout.fillWidth: true
                Layout.topMargin: Theme.spaceM
                implicitHeight: deleteColumn.implicitHeight + deleteCard.padding * 2

                ColumnLayout {
                    id: deleteColumn
                    anchors.fill: parent
                    anchors.margins: deleteCard.padding
                    spacing: Theme.spaceM

                    CardTitle {
                        text: qsTranslate("ProfileWidget", "Your data")
                    }

                    BodyNote {
                        text: qsTranslate("ProfileWidget", "Permanently delete the journal you have open on this computer. Other journals and backup files are not deleted.")
                    }

                    AppButton {
                        Layout.fillWidth: true
                        text: qsTranslate("ProfileWidget", "Erase everything…")
                        danger: true
                        accessibleText: qsTranslate("ProfileWidget", "Delete this journal")
                        onClicked: wipeDialog.open()
                    }
                }
            }
        }
    }

    AppDialog {
        id: changePassDialog
        title: qsTranslate("ProfileWidget", "Change password")
        preferredWidth: 480
        dismissible: !root.bridge.changePassphraseBusy
        showCloseButton: !root.bridge.changePassphraseBusy
        closePolicy: root.bridge.changePassphraseBusy
                     ? Popup.NoAutoClose
                     : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)

        onAboutToShow: {
            root.bridge.resetChangePassphraseState();
            currentPassField.clear();
            newPassField.clear();
            confirmPassField.clear();
            currentPassField.forceActiveFocus();
        }
        onClosed: {
            currentPassField.clear();
            newPassField.clear();
            confirmPassField.clear();
        }

        ColumnLayout {
            visible: !root.bridge.changePassphraseBusy
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Text {
                Layout.fillWidth: true
                text: qsTranslate("ProfileWidget", "Current password:")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            SecurePassphraseField {
                id: currentPassField
                placeholder: qsTranslate("ProfileWidget", "Current password")
            }

            Text {
                Layout.fillWidth: true
                text: qsTranslate("ProfileWidget", "New password (at least 10 characters):")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            SecurePassphraseField {
                id: newPassField
                placeholder: qsTranslate("ProfileWidget", "New password")
            }

            AppProgressBar {
                Layout.fillWidth: true
                from: 0
                to: 100
                value: newPassField.strengthScore
                accessibleText: qsTranslate("ProfileWidget", "New password strength")
            }

            Text {
                Layout.fillWidth: true
                visible: text.length > 0
                text: newPassField.strengthFeedback
                color: Theme.alpha(Theme.text, 0.8)
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            Text {
                Layout.fillWidth: true
                text: qsTranslate("ProfileWidget", "Confirm new password:")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            SecurePassphraseField {
                id: confirmPassField
                placeholder: qsTranslate("ProfileWidget", "Confirm new password")
            }
        }

        ColumnLayout {
            visible: root.bridge.changePassphraseBusy
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Text {
                Layout.fillWidth: true
                text: qsTranslate("ProfileWidget", "Changing password...")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            AppProgressBar {
                Layout.fillWidth: true
                indeterminate: true
                accessibleText: qsTranslate("ProfileWidget", "Changing password...")
            }
        }

        Text {
            Layout.fillWidth: true
            visible: root.bridge.changePassphraseError.length > 0
            text: root.bridge.changePassphraseError
            color: Theme.red
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
            Accessible.role: Accessible.StaticText
            Accessible.name: root.bridge.changePassphraseError
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Item { Layout.fillWidth: true }

            AppButton {
                text: qsTranslate("ProfileWidget", "Cancel")
                quiet: true
                enabled: !root.bridge.changePassphraseBusy
                onClicked: changePassDialog.close()
            }

            AppButton {
                text: qsTranslate("ProfileWidget", "Change password")
                primary: true
                enabled: !root.bridge.changePassphraseBusy
                onClicked: root.bridge.changePassphrase(currentPassField, newPassField, confirmPassField)
            }
        }
    }

    AppDialog {
        id: wipeDialog
        title: qsTranslate("ProfileWidget", "Delete this journal")
        preferredWidth: 500
        dismissible: !root.bridge.wipeBusy
        showCloseButton: !root.bridge.wipeBusy
        closePolicy: root.bridge.wipeBusy
                     ? Popup.NoAutoClose
                     : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)

        onAboutToShow: {
            root.bridge.resetWipeState();
            wipePassField.clear();
            wipeWordField.text = "";
            wipePassField.forceActiveFocus();
        }
        onClosed: {
            wipePassField.clear();
            wipeWordField.text = "";
        }

        ColumnLayout {
            visible: !root.bridge.wipeBusy
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Text {
                Layout.fillWidth: true
                text: qsTranslate("ProfileWidget", "This permanently deletes all data in the journal you have open on this computer: entries, tasks, chats, settings, and the journal file.\n\nOther journals on this computer and any backup files are not deleted.\n\nOn SSDs and some filesystems, overwriting can't be guaranteed. Any leftover fragments stay encrypted.")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            Text {
                Layout.fillWidth: true
                text: qsTranslate("ProfileWidget", "Enter your current password:")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            SecurePassphraseField {
                id: wipePassField
                placeholder: qsTranslate("ProfileWidget", "Current password")
            }

            Text {
                Layout.fillWidth: true
                text: qsTranslate("ProfileWidget", "Type DELETE to confirm:")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            AppTextField {
                id: wipeWordField
                Layout.fillWidth: true
                accessibleText: qsTranslate("ProfileWidget", "Type DELETE to confirm deleting this journal")
            }
        }

        ColumnLayout {
            visible: root.bridge.wipeBusy
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Text {
                Layout.fillWidth: true
                text: qsTranslate("ProfileWidget", "Deleting this journal...")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            AppProgressBar {
                Layout.fillWidth: true
                indeterminate: true
                accessibleText: qsTranslate("ProfileWidget", "Deleting this journal...")
            }
        }

        Text {
            Layout.fillWidth: true
            visible: root.bridge.wipeError.length > 0
            text: root.bridge.wipeError
            color: Theme.red
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
            Accessible.role: Accessible.StaticText
            Accessible.name: root.bridge.wipeError
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Item { Layout.fillWidth: true }

            AppButton {
                text: qsTranslate("ProfileWidget", "Cancel")
                quiet: true
                enabled: !root.bridge.wipeBusy
                onClicked: wipeDialog.close()
            }

            AppButton {
                text: qsTranslate("ProfileWidget", "Delete this journal permanently")
                danger: true
                enabled: !root.bridge.wipeBusy
                onClicked: root.bridge.secureWipe(wipePassField, wipeWordField.text)
            }
        }
    }

    AppDialog {
        id: oneClickTorConfirm
        title: qsTranslate("ProfileWidget", "Set up Tor for group chat")
        preferredWidth: 520

        Text {
            Layout.fillWidth: true
            text: root.bridge.oneClickTorSetupConfirmationText()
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
                text: qsTranslate("ProfileWidget", "Cancel")
                quiet: true
                onClicked: oneClickTorConfirm.close()
            }

            AppButton {
                text: qsTranslate("ProfileWidget", "Continue")
                primary: true
                onClicked: {
                    oneClickTorConfirm.close();
                    root.bridge.oneClickTorSetup();
                }
            }
        }
    }

    AppDialog {
        id: removeTorConfirm
        title: qsTranslate("ProfileWidget", "Remove Built-in Tor")
        preferredWidth: 460

        Text {
            Layout.fillWidth: true
            text: qsTranslate("ProfileWidget", "Stop and delete Moodboost's downloaded Tor files from disk?")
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
                text: qsTranslate("ProfileWidget", "Cancel")
                quiet: true
                onClicked: removeTorConfirm.close()
            }

            AppButton {
                text: qsTranslate("ProfileWidget", "Remove")
                danger: true
                onClicked: {
                    removeTorConfirm.close();
                    root.bridge.removeTor();
                }
            }
        }
    }

    AppDialog {
        id: torConsentDialog
        objectName: "profileTorConsentDialog"
        title: qsTranslate("ProfileWidget", "Turn on group chat?")
        preferredWidth: 540

        onClosed: {
            torChatEnableCheck.checked = root.bridge.torChatEnabled;
        }

        Text {
            objectName: "torConsentBodyText"
            Layout.fillWidth: true
            text: qsTranslate("ProfileWidget", "Group chat connects you over Tor to #moodboost-community under a random nickname.\n\nOther people in the room are strangers. This room isn't centrally moderated, so some messages may get through.\n\nMessages with abuse, sexual content, threats or spam aren't sent, and sending one yourself locks group chat for 7 days. Messages are never saved on this device.")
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
                objectName: "torConsentCancelButton"
                text: qsTranslate("ProfileWidget", "Cancel")
                quiet: true
                onClicked: torConsentDialog.close()
            }

            AppButton {
                objectName: "torConsentConfirmButton"
                text: qsTranslate("ProfileWidget", "Turn on group chat")
                primary: true
                onClicked: {
                    root.bridge.torChatEnabled = true;
                    torConsentDialog.close();
                }
            }
        }
    }

    AppDialog {
        id: helplinePromptDialog
        objectName: "profileHelplinePromptDialog"
        title: qsTranslate("ProfileWidget", "Helpline country")
        preferredWidth: 480
        closePolicy: Popup.CloseOnEscape

        onClosed: {
            if (root.bridge.helplineCountryPromptVisible) {
                root.bridge.dismissHelplineCountryPrompt();
            }
        }

        Text {
            Layout.fillWidth: true
            text: qsTranslate("ProfileWidget", "Which country should we use for helpline numbers? You can change this later in Settings.")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
        }

        AppComboBox {
            id: helplinePromptCombo
            Layout.fillWidth: true
            model: root.bridge.helplineCountries
            accessibleText: qsTranslate("ProfileWidget", "Helpline country")
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceS

            Item { Layout.fillWidth: true }

            AppButton {
                text: qsTranslate("ProfileWidget", "Cancel")
                quiet: true
                onClicked: helplinePromptDialog.close()
            }

            AppButton {
                text: qsTranslate("ProfileWidget", "Use this country")
                primary: true
                onClicked: {
                    root.bridge.acceptHelplineCountryPrompt(helplinePromptCombo.currentIndex);
                    helplinePromptDialog.close();
                }
            }
        }
    }
}
