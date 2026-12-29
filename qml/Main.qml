pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Qt.labs.platform as Platform

ApplicationWindow {
    id: scene

    visible: true
    width: 1100
    height: 780
    minimumWidth: 840
    minimumHeight: 580
    title: MainBridge.windowTitle
    color: Theme.base
    property real sidebarWidth: Theme.sidebarDefaultWidth
    property bool lastThemeDark: Theme.dark

    Binding { target: Theme; property: "mode"; value: MainBridge.themeMode }
    Binding { target: Theme; property: "textScale"; value: MainBridge.textScale }
    Binding { target: Theme; property: "reduceMotion"; value: MainBridge.reduceMotion }

    onClosing: function(close) {
        if (!MainBridge.handleWindowClose()) {
            close.accepted = false;
        }
    }
    onVisibilityChanged: {
        if (scene.visibility === Window.Minimized) {
            MainBridge.handleWindowMinimized();
        }
        if (scene.visible) {
            MainBridge.applyWindowTheme();
        }
    }
    onLastThemeDarkChanged: {
        MainBridge.applyWindowTheme();
        themeFade.opacity = 0.32;
        themeFadeAnimation.restart();
    }
    Component.onCompleted: MainBridge.applyWindowTheme()

    function bringToFront() {
        if (scene.visibility === Window.Minimized) {
            scene.showNormal();
        } else {
            scene.show();
        }
        scene.raise();
        scene.requestActivate();
    }

    function openNewVaultDialog() {
        if (!newVaultDialog) {
            newVaultDialog = newVaultDialogComponent.createObject(scene);
        }
        newVaultDialog.selectedFile = MainBridge.urlForPath(MainBridge.defaultVaultPath());
        newVaultDialog.open();
    }

    function openExistingVaultDialog() {
        if (!openVaultDialog) {
            openVaultDialog = openVaultDialogComponent.createObject(scene);
        }
        openVaultDialog.open();
    }

    function openFeedbackDialog() {
        MainBridge.requestFeedbackDialog();
    }

    function openAboutDialog() {
        MainBridge.requestAboutDialog();
    }

    function pageComponentFor(page) {
        switch (page) {
        case 0: return homeComponent;
        case 1: return journalComponent;
        case 2: return analyticsComponent;
        case 3: return libraryComponent;
        case 4: return tasksComponent;
        case 5: return gamesComponent;
        case 6: return companionComponent;
        case 7: return torChatComponent;
        case 8: return profileComponent;
        default: return homeComponent;
        }
    }

    function authComponentFor(screen) {
        switch (screen) {
        case MainBridge.Splash: return splashComponent;
        case MainBridge.Welcome: return welcomeComponent;
        case MainBridge.Setup: return vaultSetupComponent;
        case MainBridge.Unlock: return unlockComponent;
        default: return null;
        }
    }

    footer: Rectangle {
        implicitHeight: 30
        color: Theme.mantle
        border.width: 0

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 1
            color: Theme.alpha(Theme.surface1, 0.6)
        }

        Text {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.leftMargin: Theme.spaceM
            anchors.rightMargin: Theme.spaceM
            text: MainBridge.statusText
            color: Theme.subtext
            font.family: Theme.fontFamily
            font.pixelSize: Theme.smallSize
            elide: Text.ElideRight
            Accessible.name: MainBridge.statusText
        }
    }

    // Lazily created dialogs (see below): native file dialogs are only
    // instantiated on first use, then kept for the rest of the session.
    property var openVaultDialog: null
    property var newVaultDialog: null

    Component {
        id: openVaultDialogComponent
        FileDialog {
            title: qsTranslate("MainWindow", "Open Existing Moodboost Vault")
            fileMode: FileDialog.OpenFile
            nameFilters: [qsTranslate("MainWindow", "Moodboost Encrypted Vault (*.jwe)"), qsTranslate("MainWindow", "All Files (*)")]
            onAccepted: MainBridge.openVaultFile(MainBridge.localPath(selectedFile))
        }
    }

    Component {
        id: newVaultDialogComponent
        FileDialog {
            title: qsTranslate("MainWindow", "Create New Moodboost Vault")
            fileMode: FileDialog.SaveFile
            defaultSuffix: "jwe"
            nameFilters: [qsTranslate("MainWindow", "Moodboost Encrypted Vault (*.jwe)")]
            onAccepted: MainBridge.createNewVaultAt(MainBridge.localPath(selectedFile))
        }
    }

    Component { id: splashComponent; SplashPage {} }
    Component { id: welcomeComponent; WelcomePage {} }
    Component { id: vaultSetupComponent; VaultSetupPage {} }
    Component { id: unlockComponent; UnlockPage {} }

    Component { id: homeComponent; HomePage {} }
    Component { id: journalComponent; MoodJournalPage {} }
    Component { id: analyticsComponent; AnalyticsPage {} }
    Component { id: libraryComponent; LibraryPage {} }
    Component { id: tasksComponent; TasksPage {} }
    Component { id: gamesComponent; GamesPage {} }
    Component { id: companionComponent; CompanionPage {} }
    Component { id: torChatComponent; TorChatPage {} }
    Component { id: profileComponent; ProfilePage {} }

    // Support (crisis resources, F1) stays eager so it is instant even on
    // the lock screen. The other dialogs are created on first request and
    // then kept, so startup does not instantiate their layouts while state
    // across opens is preserved exactly as before. Their Connections guard
    // on `opened` / refresh in onAboutToShow, so nothing is missed by
    // creating them late.
    SupportDialog { id: supportDialog; objectName: "supportDialog" }

    property var feedbackDialog: null
    property var aboutDialog: null
    property var backupExportDialog: null
    property var backupImportDialog: null
    property var messageDialog: null

    Component { id: feedbackDialogComponent; FeedbackDialog {} }
    Component { id: aboutDialogComponent; AboutDialog {} }
    Component { id: backupExportDialogComponent; BackupExportDialog {} }
    Component { id: backupImportDialogComponent; BackupImportDialog {} }
    Component { id: messageDialogComponent; MessageDialog {} }

    function showFeedbackDialog() {
        if (!feedbackDialog) {
            feedbackDialog = feedbackDialogComponent.createObject(scene);
        }
        feedbackDialog.open();
    }

    function showAboutDialog() {
        if (!aboutDialog) {
            aboutDialog = aboutDialogComponent.createObject(scene);
        }
        aboutDialog.open();
    }

    function showBackupExportDialog() {
        if (!backupExportDialog) {
            backupExportDialog = backupExportDialogComponent.createObject(scene);
        }
        backupExportDialog.open();
    }

    function showBackupImportDialog() {
        if (!backupImportDialog) {
            backupImportDialog = backupImportDialogComponent.createObject(scene);
        }
        backupImportDialog.open();
    }

    function showMessageDialog() {
        if (!messageDialog) {
            messageDialog = messageDialogComponent.createObject(scene);
        }
        messageDialog.open();
    }

    // Native tray icon lives in the QML shell (Qt.labs.platform); MainBridge only
    // exposes availability, generic reminder messages and shell actions.
    Platform.SystemTrayIcon {
        id: trayIcon
        objectName: "systemTrayIcon"
        visible: MainBridge.trayAvailable
        tooltip: qsTranslate("MainWindow", "Moodboost")
        icon.source: "qrc:/icons/app_logo.png"
        menu: Platform.Menu {
            Platform.MenuItem {
                text: qsTranslate("MainWindow", "Open Moodboost")
                onTriggered: scene.bringToFront()
            }
            Platform.MenuItem {
                text: qsTranslate("MainWindow", "Lock Vault")
                enabled: MainBridge.unlocked
                onTriggered: {
                    if (MainBridge.unlocked) {
                        MainBridge.lockVault();
                        scene.bringToFront();
                    }
                }
            }
            Platform.MenuSeparator {}
            Platform.MenuItem {
                text: qsTranslate("MainWindow", "Quit")
                onTriggered: MainBridge.trayQuit()
            }
        }
        onActivated: function(reason) {
            if (reason === Platform.SystemTrayIcon.Trigger
                || reason === Platform.SystemTrayIcon.DoubleClick) {
                scene.bringToFront();
            }
        }
        Component.onCompleted: MainBridge.setTrayAvailable(trayIcon.available)
    }

    Connections {
        target: MainBridge

        function onSupportDialogRequested() { supportDialog.open(); }
        function onBackupExportRequested() { scene.showBackupExportDialog(); }
        function onBackupImportRequested() { scene.showBackupImportDialog(); }
        function onFeedbackDialogRequested() { scene.showFeedbackDialog(); }
        function onAboutDialogRequested() { scene.showAboutDialog(); }
        function onMessageRequested() { scene.showMessageDialog(); }
        function onHideToTrayRequested() { scene.hide(); }
        function onBringToFrontRequested() { scene.bringToFront(); }
        function onCloseWindowRequested() { scene.close(); }
        function onTrayMessageRequested(title, text) {
            if (trayIcon.visible && trayIcon.supportsMessages) {
                trayIcon.showMessage(title, text, Platform.SystemTrayIcon.Information, 5000);
            } else {
                MainBridge.showBanner(text);
            }
        }
        function onScreenChanged() {
            if (!MainBridge.unlocked) {
                supportDialog.close();
                if (scene.feedbackDialog) {
                    scene.feedbackDialog.close();
                }
                if (scene.aboutDialog) {
                    scene.aboutDialog.close();
                }
                if (scene.backupExportDialog) {
                    scene.backupExportDialog.close();
                }
                if (scene.backupImportDialog) {
                    scene.backupImportDialog.close();
                }
                if (scene.messageDialog) {
                    scene.messageDialog.close();
                }
            }
        }
    }

    Shortcut {
        sequence: "Ctrl+O"
        onActivated: {
            if (MainBridge.unlocked) {
                MainBridge.lockVault();
            }
            scene.openExistingVaultDialog();
        }
    }
    Shortcut {
        sequence: "Ctrl+Shift+N"
        onActivated: {
            if (MainBridge.unlocked) {
                MainBridge.lockVault();
            }
            scene.openNewVaultDialog();
        }
    }
    Shortcut {
        sequence: "Ctrl+W"
        enabled: MainBridge.unlocked || MainBridge.screen === MainBridge.Setup
                 || MainBridge.screen === MainBridge.Unlock
        onActivated: {
            if (MainBridge.unlocked) {
                MainBridge.lockVault();
            } else {
                MainBridge.showWelcomeScreen();
            }
        }
    }
    Shortcut {
        sequence: "Ctrl+L"
        context: Qt.ApplicationShortcut
        enabled: MainBridge.unlocked
        onActivated: MainBridge.lockVault()
    }
    Shortcut {
        sequence: "Ctrl+,"
        enabled: MainBridge.unlocked
        onActivated: MainBridge.navigateTo(8)
    }
    Shortcut {
        sequence: "Ctrl+Q"
        onActivated: MainBridge.requestQuit()
    }
    Shortcut { sequence: "Ctrl+1"; enabled: MainBridge.unlocked; onActivated: MainBridge.navigateTo(0) }
    Shortcut { sequence: "Ctrl+2"; enabled: MainBridge.unlocked; onActivated: MainBridge.navigateTo(1) }
    Shortcut { sequence: "Ctrl+3"; enabled: MainBridge.unlocked; onActivated: MainBridge.navigateTo(2) }
    Shortcut { sequence: "Ctrl+4"; enabled: MainBridge.unlocked; onActivated: MainBridge.navigateTo(3) }
    Shortcut { sequence: "Ctrl+5"; enabled: MainBridge.unlocked; onActivated: MainBridge.navigateTo(4) }
    Shortcut { sequence: "Ctrl+6"; enabled: MainBridge.unlocked; onActivated: MainBridge.navigateTo(5) }
    Shortcut { sequence: "Ctrl+7"; enabled: MainBridge.unlocked && MainBridge.companionAvailable; onActivated: MainBridge.navigateTo(6) }
    Shortcut { sequence: "Ctrl+8"; enabled: MainBridge.unlocked && MainBridge.torChatAvailable; onActivated: MainBridge.navigateTo(7) }
    Shortcut { sequence: "Ctrl+9"; enabled: MainBridge.unlocked; onActivated: MainBridge.navigateTo(8) }
    Shortcut { sequence: "Ctrl+N"; enabled: MainBridge.unlocked; onActivated: MainBridge.requestQuickCheckIn() }
    Shortcut { sequence: "Ctrl+B"; enabled: MainBridge.unlocked; onActivated: MainBridge.requestBreathingTool() }
    Shortcut { sequence: "Ctrl+G"; enabled: MainBridge.unlocked; onActivated: MainBridge.requestGratitudeTool() }
    Shortcut { sequence: "F1"; onActivated: MainBridge.openSupportDialog() }

    Rectangle {
        id: contentRoot
        anchors.fill: parent
        color: Theme.base
        Behavior on color { ColorAnimation { duration: Theme.durationFast } }

        // Input screen host: Splash -> Welcome -> Setup -> Unlock.
        Loader {
            id: authLoader
            anchors.fill: parent
            active: !MainBridge.unlocked
            opacity: 0
            sourceComponent: scene.authComponentFor(MainBridge.screen)
            onLoaded: {
                opacity = 0;
                authFade.restart();
            }

            NumberAnimation {
                id: authFade
                target: authLoader
                property: "opacity"
                from: 0
                to: 1
                duration: Theme.reduceMotion ? Theme.durationFast : Theme.durationPage
                easing.type: Easing.OutCubic
            }
        }

        // Unlocked workspace: sidebar + current page.
        Item {
            id: mainWorkspace
            anchors.fill: parent
            visible: MainBridge.unlocked

            Rectangle {
                id: sidebar
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: scene.sidebarWidth
                color: Theme.mantle
                Behavior on color { ColorAnimation { duration: Theme.durationFast } }

                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 1
                    color: Theme.alpha(Theme.surface1, 0.6)
                }

                Flickable {
                    id: navFlick
                    objectName: "sidebarNavFlickable"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: sidebarDock.top
                    contentWidth: width
                    contentHeight: navColumn.implicitHeight + Theme.spaceL
                    boundsBehavior: Flickable.StopAtBounds
                    clip: true

                    ColumnLayout {
                        id: navColumn
                        x: 12
                        y: 12
                        width: navFlick.width - 24
                        spacing: Theme.spaceS

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 4
                            Layout.bottomMargin: 4
                            spacing: 10

                            Image {
                                source: "qrc:/icons/app_logo.png"
                                sourceSize.width: 28
                                sourceSize.height: 28
                                Layout.preferredWidth: 28
                                Layout.preferredHeight: 28
                                fillMode: Image.PreserveAspectFit
                                Accessible.ignored: true
                            }

                            Text {
                                Layout.fillWidth: true
                                text: qsTranslate("MainWindow", "Moodboost")
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.headingSize
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                        }

                        NavItem {
                            Layout.fillWidth: true
                            label: qsTranslate("MainWindow", "Home")
                            iconSource: "qrc:/icons/home.svg"
                            selected: MainBridge.currentPage === 0
                            onClicked: MainBridge.navigateTo(0)
                        }
                        NavItem {
                            Layout.fillWidth: true
                            label: qsTranslate("MainWindow", "Mood Journal")
                            iconSource: "qrc:/icons/journal.svg"
                            selected: MainBridge.currentPage === 1
                            onClicked: MainBridge.navigateTo(1)
                        }
                        NavItem {
                            Layout.fillWidth: true
                            label: qsTranslate("MainWindow", "Analytics")
                            iconSource: "qrc:/icons/analytics.svg"
                            selected: MainBridge.currentPage === 2
                            onClicked: MainBridge.navigateTo(2)
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            Layout.bottomMargin: 4
                            Layout.preferredHeight: 1
                            implicitHeight: 1
                            color: Theme.alpha(Theme.surface1, 0.6)
                        }

                        NavItem {
                            Layout.fillWidth: true
                            label: qsTranslate("MainWindow", "Wellness Library")
                            iconSource: "qrc:/icons/library.svg"
                            selected: MainBridge.currentPage === 3
                            onClicked: MainBridge.navigateTo(3)
                        }
                        NavItem {
                            Layout.fillWidth: true
                            label: qsTranslate("MainWindow", "To-Do & Focus")
                            iconSource: "qrc:/icons/tasks.svg"
                            selected: MainBridge.currentPage === 4
                            onClicked: MainBridge.navigateTo(4)
                        }
                        NavItem {
                            Layout.fillWidth: true
                            label: qsTranslate("MainWindow", "Mindfulness & Games")
                            iconSource: "qrc:/icons/games.svg"
                            selected: MainBridge.currentPage === 5
                            onClicked: MainBridge.navigateTo(5)
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            Layout.bottomMargin: 4
                            Layout.preferredHeight: 1
                            implicitHeight: 1
                            color: Theme.alpha(Theme.surface1, 0.6)
                        }

                        NavItem {
                            Layout.fillWidth: true
                            visible: MainBridge.companionAvailable
                            label: qsTranslate("MainWindow", "AI Companion")
                            iconSource: "qrc:/icons/companion.svg"
                            selected: MainBridge.currentPage === 6
                            onClicked: MainBridge.navigateTo(6)
                        }
                        NavItem {
                            Layout.fillWidth: true
                            visible: MainBridge.torChatAvailable
                            label: qsTranslate("MainWindow", "Anonymous Chat (Tor)")
                            iconSource: "qrc:/icons/tor.svg"
                            selected: MainBridge.currentPage === 7
                            onClicked: MainBridge.navigateTo(7)
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.topMargin: 4
                            Layout.bottomMargin: 4
                            visible: MainBridge.torChatAvailable
                            Layout.preferredHeight: 1
                            implicitHeight: 1
                            color: Theme.alpha(Theme.surface1, 0.6)
                        }

                        NavItem {
                            Layout.fillWidth: true
                            label: qsTranslate("MainWindow", "Profile & Settings")
                            iconSource: "qrc:/icons/profile.svg"
                            selected: MainBridge.currentPage === 8
                            onClicked: MainBridge.navigateTo(8)
                        }
                    }
                }

                Rectangle {
                    id: sidebarDock
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    implicitHeight: sidebarDockColumn.implicitHeight + Theme.spaceM * 2
                    color: Theme.mantle

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        height: 1
                        color: Theme.alpha(Theme.surface1, 0.6)
                    }

                    ColumnLayout {
                        id: sidebarDockColumn
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: Theme.spaceM
                        spacing: Theme.spaceS

                        AppButton {
                            objectName: "sidebarHelpButton"
                            Layout.fillWidth: true
                            quiet: true
                            text: qsTranslate("MainWindow", "Need help now?")
                            accessibleText: qsTranslate("MainWindow", "Open support and crisis resources")
                            onClicked: MainBridge.openSupportDialog()
                        }

                        AppButton {
                            objectName: "sidebarLockButton"
                            Layout.fillWidth: true
                            text: qsTranslate("MainWindow", "Lock")
                            iconSource: "qrc:/icons/lock.svg"
                            accessibleText: qsTranslate("MainWindow", "Lock journal")
                            tooltip: qsTranslate("MainWindow", "Lock journal (Ctrl+L)")
                            onClicked: MainBridge.lockVault()
                        }
                    }
                }
            }

            // Drag handle for resizable sidebar (180..280 px).
            MouseArea {
                id: sidebarResizeHandle
                x: scene.sidebarWidth - 3
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: 6
                z: 10
                cursorShape: Qt.SizeHorCursor
                hoverEnabled: true
                property real pressGlobalX: 0
                property real pressWidth: 0
                onPressed: function(mouse) {
                    pressGlobalX = mapToItem(null, mouse.x, mouse.y).x;
                    pressWidth = scene.sidebarWidth;
                }
                onPositionChanged: function(mouse) {
                    if (!pressed) {
                        return;
                    }
                    const currentX = mapToItem(null, mouse.x, mouse.y).x;
                    const next = pressWidth + (currentX - pressGlobalX);
                    scene.sidebarWidth = Math.max(Theme.sidebarMinWidth, Math.min(Theme.sidebarMaxWidth, next));
                }

                Rectangle {
                    anchors.centerIn: parent
                    width: 2
                    height: 44
                    radius: 1
                    color: sidebarResizeHandle.containsMouse || sidebarResizeHandle.pressed ? Theme.accent : "transparent"
                    Behavior on color { ColorAnimation { duration: Theme.durationFast } }
                }
            }

            Rectangle {
                id: workspaceBackground
                anchors.left: parent.left
                anchors.leftMargin: scene.sidebarWidth
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                color: Theme.base
                Behavior on color { ColorAnimation { duration: Theme.durationFast } }

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    // Calm transient notification banner (never animated).
                    Rectangle {
                        id: banner
                        Layout.fillWidth: true
                        visible: MainBridge.bannerVisible
                        implicitHeight: bannerRow.implicitHeight + Theme.spaceM * 2
                        color: Theme.surface0

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            height: 1
                            color: Theme.alpha(Theme.surface1, 0.6)
                        }

                        RowLayout {
                            id: bannerRow
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.leftMargin: Theme.spaceL
                            anchors.rightMargin: Theme.spaceL
                            spacing: Theme.spaceM

                            AppIcon {
                                source: "qrc:/icons/help.svg"
                                color: Theme.accent
                                Layout.preferredWidth: 20
                                Layout.preferredHeight: 20
                                Accessible.ignored: true
                            }

                            Text {
                                Layout.fillWidth: true
                                text: MainBridge.bannerMessage
                                color: Theme.text
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.bodySize
                                wrapMode: Text.WordWrap
                                Accessible.name: MainBridge.bannerMessage
                            }

                            AppButton {
                                text: qsTranslate("MainWindow", "Dismiss")
                                accessibleText: qsTranslate("MainWindow", "Dismiss notification banner")
                                onClicked: MainBridge.dismissBanner()
                            }
                        }
                    }

                    Item {
                        id: pageHost
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        objectName: "moodboostPageHost"

                        // Direction-aware tab deck. Pages are loaded lazily, stay alive while the
                        // vault is unlocked (so scroll positions and form input survive tab
                        // switches), and are destroyed on lock. Only neighboring pages are
                        // preloaded, after an idle delay, so scrolling is never competing with
                        // construction of an unrelated page.
                        property int activePage: -1
                        property bool switching: false
                        property string lastDirection: "none"
                        property int transitionSerial: 0
                        readonly property int tabSwitchDuration: Theme.reduceMotion ? Theme.durationFast : 190

                        function slotAt(index) {
                            return pageSlots.itemAt(index);
                        }

                        function preloadNextPage() {
                            if (!MainBridge.unlocked || activePage < 0) {
                                return;
                            }
                            if (switching) {
                                pagePreloadTimer.restart();
                                return;
                            }
                            const neighbors = [activePage + 1, activePage - 1];
                            for (let n = 0; n < neighbors.length; ++n) {
                                const i = neighbors[n];
                                if (i < 0 || i >= pageSlots.count) {
                                    continue;
                                }
                                const slot = slotAt(i);
                                if (slot && !slot.active) {
                                    slot.active = true;
                                    pagePreloadTimer.restart();
                                    return;
                                }
                            }
                        }

                        function startPreloading() {
                            if (!MainBridge.unlocked) {
                                return;
                            }
                            pagePreloadTimer.restart();
                        }

                        function closePageDialogs(slot) {
                            if (!slot || !slot.item) {
                                return;
                            }
                            const content = slot.item;
                            if (typeof content.closeDialogs === "function") {
                                content.closeDialogs();
                            }
                        }

                        function hideSlot(slot) {
                            if (!slot) {
                                return;
                            }
                            closePageDialogs(slot);
                            slot.visible = false;
                            slot.enabled = false;
                            slot.opacity = 0;
                            slot.y = 0;
                            slot.z = 0;
                        }

                        function ensureSlot(index) {
                            const slot = slotAt(index);
                            if (!slot) {
                                return null;
                            }
                            if (!slot.item) {
                                slot.active = true;
                            }
                            return slot;
                        }

                        function activateRevisitedPage(index) {
                            switch (index) {
                            case 3:
                                MainBridge.libraryBridge.pageActivated();
                                break;
                            case 7:
                                MainBridge.torChatBridge.onViewActivated();
                                break;
                            default:
                                break;
                            }
                        }

                        function resetForLock() {
                            transitionSerial += 1;
                            switching = false;
                            pagePreloadTimer.stop();
                            pageSwitchAnimation.stop();
                            pageInitialAnimation.stop();
                            pageSwitchAnimation.outgoingSlot = null;
                            pageSwitchAnimation.incomingSlot = null;
                            pageInitialAnimation.slot = null;
                            for (let i = 0; i < pageSlots.count; ++i) {
                                const slot = slotAt(i);
                                if (!slot) {
                                    continue;
                                }
                                hideSlot(slot);
                                if (slot.active) {
                                    slot.active = false;
                                }
                            }
                            activePage = -1;
                            lastDirection = "none";
                        }

                        function showInitial(page) {
                            if (!MainBridge.unlocked || page < 0 || page > 8) {
                                return;
                            }
                            transitionSerial += 1;
                            const serial = transitionSerial;
                            pageSwitchAnimation.stop();
                            pageInitialAnimation.stop();
                            pageSwitchAnimation.outgoingSlot = null;
                            pageSwitchAnimation.incomingSlot = null;
                            for (let i = 0; i < pageSlots.count; ++i) {
                                hideSlot(slotAt(i));
                            }
                            const slot = ensureSlot(page);
                            activePage = page;
                            lastDirection = "none";
                            if (!slot || !slot.item) {
                                switching = false;
                                return;
                            }
                            slot.y = Theme.pageSlide;
                            slot.opacity = 0;
                            slot.z = 0;
                            slot.visible = true;
                            slot.enabled = true;
                            switching = true;
                            pageInitialAnimation.slot = slot;
                            pageInitialAnimation.serial = serial;
                            pageInitialAnimation.restart();
                        }

                        function finishInitial(serial) {
                            if (serial !== transitionSerial) {
                                return;
                            }
                            const slot = pageInitialAnimation.slot;
                            if (slot) {
                                slot.y = 0;
                                slot.opacity = 1;
                            }
                            pageInitialAnimation.slot = null;
                            switching = false;
                            startPreloading();
                        }

                        function switchTo(page) {
                            if (!MainBridge.unlocked || page < 0 || page > 8) {
                                return;
                            }
                            if (page === activePage) {
                                return;
                            }
                            if (activePage < 0) {
                                showInitial(page);
                                return;
                            }

                            const oldPage = activePage;
                            const oldSlot = slotAt(oldPage);
                            if (!oldSlot) {
                                showInitial(page);
                                return;
                            }
                            closePageDialogs(oldSlot);

                            transitionSerial += 1;
                            const serial = transitionSerial;
                            pageSwitchAnimation.stop();
                            pageInitialAnimation.stop();
                            pageInitialAnimation.slot = null;

                            const direction = page > oldPage ? 1 : -1;
                            lastDirection = direction > 0 ? "down" : "up";

                            // Cancel any half-finished transition cleanly: settle the previously
                            // requested page as the visible outgoing page and hide the rest.
                            for (let i = 0; i < pageSlots.count; ++i) {
                                const slot = slotAt(i);
                                if (!slot) {
                                    continue;
                                }
                                if (i === oldPage) {
                                    slot.visible = true;
                                    slot.enabled = false;
                                    slot.opacity = 1;
                                    slot.y = 0;
                                    slot.z = 0;
                                } else {
                                    hideSlot(slot);
                                }
                            }

                            if (oldPage === 3) {
                                MainBridge.libraryBridge.pageDeactivated();
                            }

                            const wasLoaded = slotAt(page) && slotAt(page).item !== null;
                            const newSlot = ensureSlot(page);
                            activePage = page;
                            if (!newSlot || !newSlot.item) {
                                hideSlot(oldSlot);
                                const fallback = slotAt(page);
                                if (fallback) {
                                    fallback.y = 0;
                                    fallback.opacity = 1;
                                    fallback.z = 0;
                                    fallback.visible = true;
                                    fallback.enabled = true;
                                }
                                switching = false;
                                return;
                            }
                            if (wasLoaded) {
                                activateRevisitedPage(page);
                            }

                            const reduce = Theme.reduceMotion;
                            const slide = reduce ? 0 : Math.max(24, Math.min(56, pageHost.height * 0.075));
                            oldSlot.visible = true;
                            oldSlot.enabled = false;
                            oldSlot.z = 0;
                            oldSlot.y = 0;
                            oldSlot.opacity = 1;

                            newSlot.visible = true;
                            newSlot.enabled = false;
                            newSlot.z = 1;
                            newSlot.y = direction * slide;
                            newSlot.opacity = 0;

                            pageSwitchAnimation.outgoingSlot = oldSlot;
                            pageSwitchAnimation.incomingSlot = newSlot;
                            pageSwitchAnimation.serial = serial;

                            outgoingYAnimation.from = 0;
                            outgoingYAnimation.to = -direction * slide;
                            outgoingOpacityAnimation.from = 1;
                            outgoingOpacityAnimation.to = 0;
                            incomingYAnimation.from = direction * slide;
                            incomingYAnimation.to = 0;
                            incomingOpacityAnimation.from = 0;
                            incomingOpacityAnimation.to = 1;

                            switching = true;
                            pageSwitchAnimation.restart();
                        }

                        function finishSwitch(serial) {
                            if (serial !== transitionSerial) {
                                return;
                            }
                            const oldSlot = pageSwitchAnimation.outgoingSlot;
                            const newSlot = pageSwitchAnimation.incomingSlot;
                            if (oldSlot) {
                                hideSlot(oldSlot);
                            }
                            if (newSlot) {
                                newSlot.y = 0;
                                newSlot.opacity = 1;
                                newSlot.z = 0;
                                newSlot.visible = true;
                                newSlot.enabled = true;
                            }
                            pageSwitchAnimation.outgoingSlot = null;
                            pageSwitchAnimation.incomingSlot = null;
                            switching = false;
                            startPreloading();
                        }

                        Connections {
                            target: MainBridge
                            function onScreenChanged() {
                                if (MainBridge.unlocked) {
                                    if (pageHost.activePage < 0) {
                                        pageHost.showInitial(MainBridge.currentPage);
                                    } else if (pageHost.activePage !== MainBridge.currentPage) {
                                        pageHost.switchTo(MainBridge.currentPage);
                                    }
                                } else {
                                    pageHost.resetForLock();
                                }
                            }
                            function onPageChanged() {
                                if (!MainBridge.unlocked) {
                                    return;
                                }
                                if (pageHost.activePage < 0) {
                                    pageHost.showInitial(MainBridge.currentPage);
                                } else {
                                    pageHost.switchTo(MainBridge.currentPage);
                                }
                            }
                        }

                        Repeater {
                            id: pageSlots
                            model: 9

                            delegate: Loader {
                                id: pageSlot
                                required property int index

                                objectName: "moodboostPageSlot" + pageSlot.index
                                x: 0
                                width: pageHost.width
                                height: pageHost.height
                                y: 0
                                z: 0
                                opacity: 0
                                visible: false
                                enabled: false
                                active: false
                                sourceComponent: scene.pageComponentFor(pageSlot.index)
                            }
                        }

                        Timer {
                            id: pagePreloadTimer
                            interval: 750
                            repeat: false
                            onTriggered: pageHost.preloadNextPage()
                        }

                        ParallelAnimation {
                            id: pageSwitchAnimation
                            property Item outgoingSlot: null
                            property Item incomingSlot: null
                            property int serial: -1

                            YAnimator {
                                id: outgoingYAnimation
                                target: pageSwitchAnimation.outgoingSlot
                                duration: pageHost.tabSwitchDuration
                                easing.type: Easing.OutCubic
                            }
                            OpacityAnimator {
                                id: outgoingOpacityAnimation
                                target: pageSwitchAnimation.outgoingSlot
                                duration: pageHost.tabSwitchDuration
                                easing.type: Easing.OutCubic
                            }
                            YAnimator {
                                id: incomingYAnimation
                                target: pageSwitchAnimation.incomingSlot
                                duration: pageHost.tabSwitchDuration
                                easing.type: Easing.OutCubic
                            }
                            OpacityAnimator {
                                id: incomingOpacityAnimation
                                target: pageSwitchAnimation.incomingSlot
                                duration: pageHost.tabSwitchDuration
                                easing.type: Easing.OutCubic
                            }
                            onFinished: pageHost.finishSwitch(pageSwitchAnimation.serial)
                        }

                        ParallelAnimation {
                            id: pageInitialAnimation
                            property Item slot: null
                            property int serial: -1

                            YAnimator {
                                target: pageInitialAnimation.slot
                                from: Theme.pageSlide
                                to: 0
                                duration: Theme.durationPage
                                easing.type: Easing.OutCubic
                            }
                            OpacityAnimator {
                                target: pageInitialAnimation.slot
                                from: 0
                                to: 1
                                duration: Theme.durationPage
                                easing.type: Easing.OutCubic
                            }
                            onFinished: pageHost.finishInitial(pageInitialAnimation.serial)
                        }
                    }
                }
            }
        }

        // Gentle cross-fade mask when the effective theme changes.
        Rectangle {
            id: themeFade
            anchors.fill: parent
            z: 100
            color: Theme.base
            opacity: 0
            visible: opacity > 0
            Accessible.ignored: true

            SequentialAnimation {
                id: themeFadeAnimation
                NumberAnimation {
                    target: themeFade
                    property: "opacity"
                    from: 0.32
                    to: 0
                    duration: Theme.reduceMotion ? Theme.durationFast : Theme.durationPage
                    easing.type: Easing.OutCubic
                }
            }
        }
    }
}
