pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: page

    color: Theme.base

    readonly property TasksBridge bridge: MainBridge.tasksBridge

    property int dragFromIndex: -1
    property int dragTargetIndex: -1
    property real dragPointerY: 0
    property int dragAutoDir: 0
    property int renameRequestIndex: -1
    property int renameRequestSerial: 0

    function selectedIndex() {
        const list = page.bridge.tasks
        const id = page.bridge.selectedTaskId
        if (id <= 0)
            return -1
        for (let i = 0; i < list.length; ++i) {
            if (list[i].id === id)
                return i
        }
        return -1
    }

    function selectIndex(index) {
        const list = page.bridge.tasks
        if (index < 0 || index >= list.length)
            return
        taskList.currentIndex = index
        page.bridge.selectTask(list[index].id, list[index].title)
    }

    function moveSelection(delta) {
        const list = page.bridge.tasks
        if (list.length === 0)
            return
        const current = page.selectedIndex()
        const next = current < 0 ? 0 : Math.max(0, Math.min(list.length - 1, current + delta))
        page.selectIndex(next)
    }

    function beginRenameSelected() {
        const idx = page.selectedIndex()
        if (idx < 0)
            return
        taskList.positionViewAtIndex(idx, ListView.Contain)
        page.renameRequestIndex = idx
        page.renameRequestSerial += 1
    }

    function openRowMenu(index, anchorItem) {
        const list = page.bridge.tasks
        if (index < 0 || index >= list.length)
            return
        page.selectIndex(index)
        if (anchorItem)
            rowMenu.popup(anchorItem, 0, anchorItem.height)
        else
            rowMenu.popup()
    }

    function showInfo(dialogTitle, text) {
        infoDialog.title = dialogTitle
        infoDialog.message = text
        infoDialog.open()
    }

    function beginEdit(taskId) {
        const data = page.bridge.taskForEdit(taskId)
        if (taskId > 0 && data.id === undefined)
            return
        editDialog.openFor(data)
    }

    function beginEditSelected() {
        const task = page.bridge.selectedTask()
        if (task.id === undefined) {
            page.showInfo(qsTranslate("TasksWidget", "No Task Selected"),
                          qsTranslate("TasksWidget", "Please select a task first."))
            return
        }
        page.beginEdit(task.id)
    }

    function beginDeleteSelected() {
        const task = page.bridge.selectedTask()
        if (task.id === undefined) {
            page.showInfo(qsTranslate("TasksWidget", "No Task Selected"),
                          qsTranslate("TasksWidget", "Please select a task to delete."))
            return
        }
        deleteDialog.title = qsTranslate("TasksWidget", "Delete Task")
        deleteDialog.message = qsTranslate("TasksWidget", "Delete \"%1\"?").arg(task.title)
        deleteDialog.open()
    }

    function updateDragTarget(mouseArea, mx, my) {
        const viewPoint = mouseArea.mapToItem(taskList, mx, my)
        page.dragPointerY = viewPoint.y
        page.dragAutoDir = viewPoint.y < 28 ? -1 : (viewPoint.y > taskList.height - 28 ? 1 : 0)
        const contentPoint = mouseArea.mapToItem(taskList.contentItem, mx, my)
        const idx = taskList.indexAt(contentPoint.x, contentPoint.y)
        if (idx >= 0)
            page.dragTargetIndex = idx
    }

    function resetDragState() {
        page.dragFromIndex = -1
        page.dragTargetIndex = -1
        page.dragAutoDir = 0
    }

    Component.onCompleted: page.bridge.refreshTasks()

    function closeDialogs() {
        rowMenu.close();
        editDialog.close();
        infoDialog.close();
        deleteDialog.close();
    }

    Item {
        id: frame
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.topMargin: Theme.pageMargin
        anchors.bottomMargin: Theme.pageMargin
        width: Math.min(Theme.contentMaxWidth, Math.max(0, page.width - Theme.pageMargin * 2))

        ColumnLayout {
            anchors.fill: parent
            spacing: Theme.spaceM

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("TasksWidget", "To-Do & Focus Timer")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.titleSize
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("TasksWidget", "Manage daily tasks, tags, and due dates alongside a 25-minute Pomodoro timer.")
                    color: Theme.subtext
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                }
            }

            AppCard {
                id: focusCard
                Layout.fillWidth: true
                implicitHeight: focusLayout.implicitHeight + focusCard.padding * 2

                RowLayout {
                    id: focusLayout
                    anchors.fill: parent
                    anchors.margins: focusCard.padding
                    spacing: Theme.spaceM

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        Text {
                            Layout.fillWidth: true
                            text: page.bridge.focusTaskLabel
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            font.weight: Font.Medium
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            Layout.fillWidth: true
                            text: page.bridge.clockText
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.metricSize
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }
                    }

                    AppButton {
                        text: page.bridge.startButtonText
                        primary: true
                        accessibleText: qsTranslate("TasksWidget", "Start or pause Pomodoro focus timer")
                        onClicked: page.bridge.togglePomodoro()
                    }

                    AppButton {
                        text: qsTranslate("TasksWidget", "Reset")
                        accessibleText: qsTranslate("TasksWidget", "Reset Pomodoro timer")
                        onClicked: page.bridge.resetPomodoro()
                    }
                }
            }

            AppCard {
                id: controlsCard
                Layout.fillWidth: true
                implicitHeight: controlsLayout.implicitHeight + controlsCard.padding * 2

                ColumnLayout {
                    id: controlsLayout
                    anchors.fill: parent
                    anchors.margins: controlsCard.padding
                    spacing: Theme.spaceS

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppTextField {
                            id: quickAddField
                            Layout.fillWidth: true
                            placeholderText: qsTranslate("TasksWidget", "Quick-add a task and press Enter...")
                            accessibleText: qsTranslate("TasksWidget", "Quick add task")
                            text: page.bridge.quickAddText
                            onTextEdited: page.bridge.quickAddText = text
                            onAccepted: page.bridge.submitQuickAdd()
                        }

                        AppButton {
                            text: qsTranslate("TasksWidget", "Add Task")
                            accessibleText: qsTranslate("TasksWidget", "Add task")
                            onClicked: page.bridge.submitQuickAdd()
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppButton {
                            text: qsTranslate("TasksWidget", "Inbox / All")
                            selected: page.bridge.viewFilter === 0
                            accessibleText: qsTranslate("TasksWidget", "Filter tasks: %1").arg(qsTranslate("TasksWidget", "Inbox / All"))
                            onClicked: page.bridge.setViewFilter(0)
                        }

                        AppButton {
                            text: qsTranslate("TasksWidget", "Today")
                            selected: page.bridge.viewFilter === 1
                            accessibleText: qsTranslate("TasksWidget", "Filter tasks: %1").arg(qsTranslate("TasksWidget", "Today"))
                            onClicked: page.bridge.setViewFilter(1)
                        }

                        AppButton {
                            text: qsTranslate("TasksWidget", "Upcoming")
                            selected: page.bridge.viewFilter === 2
                            accessibleText: qsTranslate("TasksWidget", "Filter tasks: %1").arg(qsTranslate("TasksWidget", "Upcoming"))
                            onClicked: page.bridge.setViewFilter(2)
                        }

                        AppButton {
                            text: qsTranslate("TasksWidget", "Completed")
                            selected: page.bridge.viewFilter === 3
                            accessibleText: qsTranslate("TasksWidget", "Filter tasks: %1").arg(qsTranslate("TasksWidget", "Completed"))
                            onClicked: page.bridge.setViewFilter(3)
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.spaceS

                        AppTextField {
                            id: searchField
                            Layout.fillWidth: true
                            placeholderText: qsTranslate("TasksWidget", "Search tasks or #tags...")
                            accessibleText: qsTranslate("TasksWidget", "Search tasks")
                            text: page.bridge.searchQuery
                            onTextEdited: page.bridge.searchQuery = text
                        }

                        Text {
                            text: qsTranslate("TasksWidget", "Sort:")
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                        }

                        AppComboBox {
                            id: sortCombo
                            Layout.preferredWidth: 170
                            accessibleText: qsTranslate("TasksWidget", "Sort tasks by")
                            textRole: "text"
                            valueRole: "value"
                            model: [
                                { text: qsTranslate("TasksWidget", "Manual"), value: 0 },
                                { text: qsTranslate("TasksWidget", "Due Date"), value: 1 },
                                { text: qsTranslate("TasksWidget", "Priority"), value: 2 },
                                { text: qsTranslate("TasksWidget", "Created"), value: 3 }
                            ]
                            currentIndex: page.bridge.sortMode
                            onActivated: (index) => page.bridge.setSortMode(index)
                        }
                    }

                    Text {
                        Layout.fillWidth: true
                        visible: !page.bridge.reorderAllowed
                        text: qsTranslate("TasksWidget", "Tip: Drag-and-drop reordering is active in Inbox / All with Manual sort and empty search.")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.smallSize
                        wrapMode: Text.WordWrap
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 140
                clip: true

                ListView {
                    reuseItems: true
                    id: taskList
                    anchors.fill: parent
                    visible: page.bridge.tasks.length > 0
                    model: page.bridge.tasks
                    clip: true
                    spacing: 0
                    activeFocusOnTab: true
                    boundsBehavior: Flickable.StopAtBounds
                    Accessible.role: Accessible.List
                    Accessible.name: qsTranslate("TasksWidget", "Tasks list")
                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                    }

                    Keys.onUpPressed: (event) => {
                        page.moveSelection(-1)
                        event.accepted = true
                    }
                    Keys.onDownPressed: (event) => {
                        page.moveSelection(1)
                        event.accepted = true
                    }
                    Keys.onPressed: (event) => {
                        if (event.key === Qt.Key_F2) {
                            page.beginRenameSelected()
                            event.accepted = true
                        }
                    }

                    delegate: Item {
                        id: taskDelegate

                        required property var modelData
                        required property int index

                        property bool renaming: false
                        property bool dragCandidate: false
                        property bool dragging: false
                        property real pressY: 0

                        readonly property bool isSelected: page.bridge.selectedTaskId === modelData.id
                        readonly property bool isDropTarget: page.dragFromIndex >= 0
                                                             && page.dragFromIndex !== index
                                                             && page.dragTargetIndex === index

                        width: ListView.view ? ListView.view.width : 0
                        height: rowCard.height + Theme.spaceS

                        Connections {
                            target: page
                            function onRenameRequestSerialChanged() {
                                if (page.renameRequestIndex === taskDelegate.index)
                                    taskDelegate.beginRename()
                            }
                        }

                        function beginRename() {
                            if (taskDelegate.renaming)
                                return
                            taskDelegate.renaming = true
                            renameField.text = taskDelegate.modelData.title
                            renameField.forceActiveFocus()
                            renameField.selectAll()
                        }

                        function finishRename() {
                            if (!taskDelegate.renaming)
                                return
                            const newTitle = renameField.text
                            taskDelegate.renaming = false
                            if (newTitle.trim().length > 0)
                                page.bridge.renameTask(taskDelegate.modelData.id, newTitle)
                        }

                        Rectangle {
                            id: rowCard
                            width: parent.width
                            height: rowLayout.implicitHeight + Theme.spaceM
                            radius: Theme.buttonRadius
                            color: taskDelegate.isDropTarget
                                   ? Theme.alpha(Theme.accent, 0.14)
                                   : taskDelegate.isSelected
                                     ? Theme.accentSoft
                                     : rowMouse.containsMouse
                                       ? Theme.surface1
                                       : Theme.surface0
                            border.width: 1
                            border.color: (taskDelegate.isDropTarget || taskDelegate.isSelected)
                                          ? Theme.accent
                                          : Theme.alpha(Theme.surface1, 0.55)
                            opacity: page.dragFromIndex === taskDelegate.index ? 0.65 : 1.0

                            Behavior on color { ColorAnimation { duration: Theme.durationFast } }
                            Behavior on border.color { ColorAnimation { duration: Theme.durationFast } }
                            Behavior on opacity { NumberAnimation { duration: Theme.reduceMotion ? 0 : Theme.durationFast } }

                            MouseArea {
                                id: rowMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                preventStealing: true
                                acceptedButtons: Qt.LeftButton | Qt.RightButton
                                cursorShape: page.dragFromIndex >= 0 ? Qt.ClosedHandCursor : Qt.PointingHandCursor

                                onPressed: (mouse) => {
                                    if (mouse.button === Qt.RightButton) {
                                        page.openRowMenu(taskDelegate.index, null)
                                        mouse.accepted = true
                                        return
                                    }
                                    taskDelegate.pressY = mouse.y
                                    taskDelegate.dragging = false
                                    taskDelegate.dragCandidate = page.bridge.reorderAllowed
                                }
                                onPositionChanged: (mouse) => {
                                    if (!pressed || (mouse.buttons & Qt.LeftButton) === 0)
                                        return
                                    if (!taskDelegate.dragCandidate)
                                        return
                                    if (!taskDelegate.dragging) {
                                        if (Math.abs(mouse.y - taskDelegate.pressY) < 8)
                                            return
                                        taskDelegate.dragging = true
                                        page.dragFromIndex = taskDelegate.index
                                        page.dragTargetIndex = taskDelegate.index
                                    }
                                    page.updateDragTarget(rowMouse, mouse.x, mouse.y)
                                }
                                onClicked: (mouse) => {
                                    if (mouse.button !== Qt.LeftButton)
                                        return
                                    if (taskDelegate.dragging)
                                        return
                                    page.selectIndex(taskDelegate.index)
                                    taskList.forceActiveFocus()
                                }
                                onDoubleClicked: (mouse) => {
                                    if (mouse.button !== Qt.LeftButton)
                                        return
                                    if (taskDelegate.dragging)
                                        return
                                    page.selectIndex(taskDelegate.index)
                                    taskList.forceActiveFocus()
                                    taskDelegate.beginRename()
                                }
                                onReleased: (mouse) => {
                                    if (mouse.button !== Qt.LeftButton)
                                        return
                                    if (taskDelegate.dragging) {
                                        const from = page.dragFromIndex
                                        const to = page.dragTargetIndex
                                        page.resetDragState()
                                        taskDelegate.dragging = false
                                        taskDelegate.dragCandidate = false
                                        if (from >= 0 && to >= 0 && from !== to)
                                            page.bridge.moveTask(from, to)
                                        return
                                    }
                                    taskDelegate.dragging = false
                                    taskDelegate.dragCandidate = false
                                }
                                onCanceled: {
                                    page.resetDragState()
                                    taskDelegate.dragging = false
                                    taskDelegate.dragCandidate = false
                                }
                            }

                            RowLayout {
                                id: rowLayout
                                anchors.fill: parent
                                anchors.leftMargin: Theme.spaceM
                                anchors.rightMargin: Theme.spaceS
                                anchors.topMargin: Theme.spaceS
                                anchors.bottomMargin: Theme.spaceS
                                spacing: Theme.spaceS

                                AppCheckBox {
                                    id: doneCheck
                                    Layout.alignment: Qt.AlignVCenter
                                    checked: taskDelegate.modelData.isCompleted
                                    accessibleText: qsTranslate("TasksWidget", "Mark \"%1\" as complete").arg(taskDelegate.modelData.title)
                                    onClicked: page.bridge.setTaskCompleted(taskDelegate.modelData.id, checked)
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: 4

                                    AppTextField {
                                        id: renameField
                                        visible: taskDelegate.renaming
                                        Layout.fillWidth: true
                                        text: taskDelegate.modelData.title
                                        accessibleText: qsTranslate("TaskDialog", "Task title")
                                        onAccepted: taskDelegate.finishRename()
                                        Keys.onEscapePressed: (event) => {
                                            taskDelegate.renaming = false
                                            event.accepted = true
                                        }
                                        onActiveFocusChanged: {
                                            if (!activeFocus && taskDelegate.renaming)
                                                taskDelegate.finishRename()
                                        }
                                    }

                                    Text {
                                        visible: !taskDelegate.renaming
                                        Layout.fillWidth: true
                                        text: taskDelegate.modelData.title
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.bodySize
                                        font.weight: Font.Medium
                                        font.strikeout: taskDelegate.modelData.isCompleted
                                        elide: Text.ElideRight
                                        wrapMode: Text.NoWrap
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: Theme.spaceS

                                        Rectangle {
                                            implicitWidth: priorityText.implicitWidth + Theme.spaceS * 2
                                            implicitHeight: priorityText.implicitHeight + 4
                                            radius: 8
                                            color: taskDelegate.modelData.priority >= 2 ? Theme.peachSoft : Theme.base

                                            Text {
                                                id: priorityText
                                                anchors.centerIn: parent
                                                text: taskDelegate.modelData.priorityLabel
                                                color: Theme.text
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.smallSize
                                                font.weight: Font.Medium
                                            }
                                        }

                                        Rectangle {
                                            visible: taskDelegate.modelData.hasDueDate
                                            implicitWidth: dueText.implicitWidth + Theme.spaceS * 2
                                            implicitHeight: dueText.implicitHeight + 4
                                            radius: 8
                                            color: Theme.base

                                            Text {
                                                id: dueText
                                                anchors.centerIn: parent
                                                text: taskDelegate.modelData.dueDate
                                                color: Theme.text
                                                font.family: Theme.fontFamily
                                                font.pixelSize: Theme.smallSize
                                            }
                                        }

                                        Rectangle {
                                            visible: taskDelegate.modelData.hasNotes
                                            implicitWidth: notesRow.implicitWidth + Theme.spaceS * 2
                                            implicitHeight: notesRow.implicitHeight + 4
                                            radius: 8
                                            color: Theme.base

                                            HoverHandler {
                                                id: notesHover
                                            }

                                            ToolTip.visible: notesHover.hovered
                                            ToolTip.text: taskDelegate.modelData.notes
                                            ToolTip.delay: 500

                                            RowLayout {
                                                id: notesRow
                                                anchors.centerIn: parent
                                                spacing: 4

                                                AppIcon {
                                                    source: "qrc:/icons/journal.svg"
                                                    color: Theme.text
                                                    Layout.preferredWidth: 14
                                                    Layout.preferredHeight: 14
                                                    Accessible.ignored: true
                                                }

                                                Text {
                                                    text: qsTranslate("TasksWidget", "Notes")
                                                    color: Theme.text
                                                    font.family: Theme.fontFamily
                                                    font.pixelSize: Theme.smallSize
                                                }
                                            }
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            visible: taskDelegate.modelData.tags.length > 0
                                            text: taskDelegate.modelData.tags
                                            color: Theme.text
                                            font.family: Theme.fontFamily
                                            font.pixelSize: Theme.smallSize
                                            elide: Text.ElideRight
                                        }
                                    }
                                }

                                AppButton {
                                    id: moreButton
                                    Layout.alignment: Qt.AlignVCenter
                                    text: "…"
                                    quiet: true
                                    tooltip: qsTranslate("TasksWidget", "Task actions")
                                    accessibleText: qsTranslate("TasksWidget", "Task actions for %1").arg(taskDelegate.modelData.title)
                                    onClicked: page.openRowMenu(taskDelegate.index, moreButton)
                                }
                            }
                        }
                    }
                }

                EmptyState {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, 480)
                    visible: page.bridge.tasks.length === 0
                    message: qsTranslate("TasksWidget", "No tasks to show here yet. Add a task to get started.")
                    iconSource: "qrc:/icons/tasks.svg"
                    actionText: qsTranslate("TasksWidget", "Add Task")
                    onActionClicked: page.beginEdit(0)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.spaceS

                AppButton {
                    text: qsTranslate("TasksWidget", "Edit Details…")
                    accessibleText: qsTranslate("TasksWidget", "Edit selected task details")
                    onClicked: page.beginEditSelected()
                }

                AppButton {
                    text: qsTranslate("TasksWidget", "Delete Task")
                    danger: true
                    accessibleText: qsTranslate("TasksWidget", "Delete selected task")
                    onClicked: page.beginDeleteSelected()
                }
            }
        }
    }

    Timer {
        id: autoScrollTimer
        interval: 50
        repeat: true
        running: page.dragFromIndex >= 0 && page.dragAutoDir !== 0
        onTriggered: {
            const maxY = Math.max(0, taskList.contentHeight - taskList.height)
            const nextY = Math.max(0, Math.min(maxY, taskList.contentY + page.dragAutoDir * 12))
            if (nextY === taskList.contentY)
                return
            taskList.contentY = nextY
            const idx = taskList.indexAt(taskList.width / 2, page.dragPointerY + taskList.contentY)
            if (idx >= 0)
                page.dragTargetIndex = idx
        }
    }

    TaskEditDialog {
        id: editDialog
        bridge: page.bridge
    }

    ConfirmDialog {
        id: infoDialog
        showCancel: false
        confirmText: qsTranslate("TasksWidget", "OK")
    }

    ConfirmDialog {
        id: deleteDialog
        confirmText: qsTranslate("TasksWidget", "Yes")
        cancelText: qsTranslate("TasksWidget", "No")
        onConfirmed: page.bridge.deleteSelectedTask()
    }

    AppMenu {
        id: rowMenu

        MenuItem {
            implicitHeight: Theme.buttonMinHeight
            text: qsTranslate("TasksWidget", "Edit Task…")
            palette.window: Theme.surface0
            palette.windowText: Theme.text
            palette.buttonText: Theme.text
            palette.text: Theme.text
            palette.highlight: Theme.accentSoft
            palette.highlightedText: Theme.text
            onTriggered: page.beginEditSelected()
        }

        MenuItem {
            implicitHeight: Theme.buttonMinHeight
            text: qsTranslate("TasksWidget", "Delete Task")
            palette.window: Theme.surface0
            palette.windowText: Theme.text
            palette.buttonText: Theme.text
            palette.text: Theme.text
            palette.highlight: Theme.accentSoft
            palette.highlightedText: Theme.text
            onTriggered: page.beginDeleteSelected()
        }
    }
}
