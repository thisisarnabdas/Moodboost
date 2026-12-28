pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

// Native Qt Quick ListView host for a page made of vertically stacked
// sections. Only sections near the viewport are instantiated, so long pages
// keep a small scene graph and cheap polish work while scrolling.
Item {
    id: root
    objectName: "moodboostPageScroll"

    property list<Component> sections
    property int topMargin: Theme.pageMargin
    property int bottomMargin: Theme.pageMargin
    property int sectionSpacing: Theme.spaceM
    property int cacheBuffer: 500

    readonly property real contentHeight: list.contentHeight
    readonly property bool scrollable: list.contentHeight > list.height + 0.5
    // Compatibility with PageScroll callers/tests: contentItem is the Flickable.
    readonly property Item contentItem: list
    readonly property var flick: list

    function scrollToTop() {
        list.contentY = 0;
    }

    function positionAt(index) {
        list.positionViewAtIndex(index, ListView.Beginning);
    }

    ListView {
        id: list
        anchors.fill: parent
        anchors.topMargin: root.topMargin
        anchors.bottomMargin: root.bottomMargin
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick
        orientation: ListView.Vertical
        spacing: 0
        cacheBuffer: root.cacheBuffer
        model: root.sections
        Accessible.role: Accessible.List

        ScrollBar.vertical: ScrollBar {
            policy: root.scrollable ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
        }

        delegate: Item {
            id: sectionSlot

            required property Component modelData
            required property int index
            readonly property Item loadedItem: sectionLoader.item

            width: list.width
            height: sectionLoader.item && sectionLoader.item.visible
                    ? sectionLoader.item.implicitHeight
                      + (sectionSlot.index < root.sections.length - 1 ? root.sectionSpacing : 0)
                    : 0

            Loader {
                id: sectionLoader
                x: Math.round((sectionSlot.width - width) / 2)
                width: Math.max(0, Math.min(Theme.contentMaxWidth,
                                         sectionSlot.width - Theme.pageMargin * 2))
                sourceComponent: sectionSlot.modelData
                asynchronous: false

                onItemChanged: {
                    if (item) {
                        item.width = Qt.binding(function() { return sectionLoader.width })
                    }
                }
            }
        }
    }
}
