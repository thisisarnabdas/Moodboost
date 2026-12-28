pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root

    default property alias contentData: contentColumn.data
    property alias column: contentColumn
    property alias contentWidth: contentColumn.width
    property int topMargin: Theme.pageMargin
    property int bottomMargin: Theme.pageMargin

    readonly property bool scrollable: contentColumn.implicitHeight + topMargin + bottomMargin
                                       > scroll.height + 0.5
    readonly property var flick: scroll.contentItem

    ScrollView {
        id: scroll
        objectName: "moodboostPageScroll"
        anchors.fill: parent
        contentWidth: availableWidth
        contentHeight: contentColumn.implicitHeight + root.topMargin + root.bottomMargin
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: root.scrollable ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff

        Item {
            width: scroll.availableWidth
            height: contentColumn.implicitHeight + root.topMargin + root.bottomMargin

            ColumnLayout {
                id: contentColumn
                x: Math.round((parent.width - width) / 2)
                y: root.topMargin
                width: Math.min(Theme.contentMaxWidth, parent.width - Theme.pageMargin * 2)
                spacing: Theme.spaceM
            }
        }
    }
}
