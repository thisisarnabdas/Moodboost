pragma ComponentBehavior: Bound

import QtQuick

Rectangle {
    id: root

    property real padding: Theme.cardPadding

    color: Theme.surface0
    radius: Theme.cardRadius
    border.width: 1
    border.color: Theme.alpha(Theme.surface1, 0.55)
    Behavior on color { ColorAnimation { duration: Theme.durationFast } }
    Behavior on border.color { ColorAnimation { duration: Theme.durationFast } }
}
