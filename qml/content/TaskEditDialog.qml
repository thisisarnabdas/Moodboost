pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

AppDialog {
    id: root

    required property TasksBridge bridge

    property var taskData: null
    property string dialogTitle: qsTranslate("TaskDialog", "New Task")
    property string errorText: ""

    preferredWidth: 520
    title: root.dialogTitle

    function openFor(data) {
        root.taskData = data
        root.dialogTitle = (data.id > 0)
                           ? qsTranslate("TaskDialog", "Edit Task")
                           : qsTranslate("TaskDialog", "New Task")
        titleField.text = (data.title !== undefined && data.title !== null) ? data.title : ""
        notesArea.text = (data.notes !== undefined && data.notes !== null) ? data.notes : ""
        hasDueCheck.checked = data.hasDueDate === true
        dueDateField.text = (data.hasDueDate === true && data.dueDate)
                            ? data.dueDate
                            : (data.today || "")
        const priority = (data.priority !== undefined && data.priority !== null) ? Number(data.priority) : 1
        priorityCombo.currentIndex = priority >= 2 ? 0 : (priority === 1 ? 1 : 2)
        tagsField.text = (data.tags !== undefined && data.tags !== null) ? data.tags : ""
        completedCheck.checked = data.isCompleted === true
        root.errorText = ""
        root.open()
    }

    function trySave() {
        const cleanTitle = titleField.text.trim()
        if (cleanTitle.length === 0) {
            root.errorText = qsTranslate("TaskDialog", "Please enter a task title.")
            titleField.forceActiveFocus()
            return
        }
        if (hasDueCheck.checked && !root.bridge.isValidDueDate(dueDateField.text)) {
            root.errorText = qsTranslate("TaskDialog", "Please enter a valid due date in YYYY-MM-DD format.")
            dueDateField.forceActiveFocus()
            return
        }
        const id = (root.taskData && root.taskData.id > 0) ? root.taskData.id : 0
        const priority = priorityCombo.currentValue !== undefined
                         ? priorityCombo.currentValue
                         : (priorityCombo.currentIndex === 0 ? 2 : (priorityCombo.currentIndex === 1 ? 1 : 0))
        if (root.bridge.saveEditedTask(id,
                                       cleanTitle,
                                       notesArea.text,
                                       hasDueCheck.checked,
                                       dueDateField.text,
                                       priority,
                                       tagsField.text,
                                       completedCheck.checked)) {
            root.close()
        }
    }

    onClosed: {
        titleField.text = ""
        notesArea.text = ""
        tagsField.text = ""
        dueDateField.text = ""
        root.errorText = ""
        root.taskData = null
    }

    Text {
        Layout.fillWidth: true
        text: qsTranslate("TaskDialog", "Title:")
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
    }

    AppTextField {
        id: titleField
        Layout.fillWidth: true
        accessibleText: qsTranslate("TaskDialog", "Task title")
        onTextEdited: root.errorText = ""
        onAccepted: root.trySave()
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceS
        visible: root.errorText.length > 0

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
            text: root.errorText
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
        }
    }

    Text {
        Layout.fillWidth: true
        text: qsTranslate("TaskDialog", "Notes:")
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
    }

    AppTextArea {
        id: notesArea
        Layout.fillWidth: true
        preferredHeight: 96
        accessibleText: qsTranslate("TaskDialog", "Task notes")
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceS

        AppCheckBox {
            id: hasDueCheck
            text: qsTranslate("TaskDialog", "Has due date")
            accessibleText: qsTranslate("TaskDialog", "Enable due date")
        }

        AppTextField {
            id: dueDateField
            Layout.fillWidth: true
            enabled: hasDueCheck.checked
            placeholderText: "YYYY-MM-DD"
            accessibleText: qsTranslate("TaskDialog", "Task due date")
            onTextEdited: root.errorText = ""
            onAccepted: root.trySave()
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceS

        Text {
            text: qsTranslate("TaskDialog", "Priority:")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
        }

        AppComboBox {
            id: priorityCombo
            Layout.fillWidth: true
            accessibleText: qsTranslate("TaskDialog", "Task priority")
            textRole: "text"
            valueRole: "value"
            model: [
                { text: qsTranslate("TaskDialog", "High"), value: 2 },
                { text: qsTranslate("TaskDialog", "Medium"), value: 1 },
                { text: qsTranslate("TaskDialog", "Low"), value: 0 }
            ]
        }
    }

    Text {
        Layout.fillWidth: true
        text: qsTranslate("TaskDialog", "Tags (comma-separated, e.g. #work, #wellness):")
        color: Theme.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        wrapMode: Text.WordWrap
    }

    AppTextField {
        id: tagsField
        Layout.fillWidth: true
        accessibleText: qsTranslate("TaskDialog", "Task tags")
        onAccepted: root.trySave()
    }

    AppCheckBox {
        id: completedCheck
        text: qsTranslate("TaskDialog", "Completed")
        accessibleText: qsTranslate("TaskDialog", "Task completed")
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceS

        Item {
            Layout.fillWidth: true
        }

        AppButton {
            text: qsTranslate("TaskDialog", "Cancel")
            onClicked: root.close()
        }

        AppButton {
            text: qsTranslate("TaskDialog", "Save")
            primary: true
            onClicked: root.trySave()
        }
    }
}
