pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: page

    color: Theme.base

    readonly property LibraryBridge bridge: MainBridge.libraryBridge

    function openItemMenu(itemId, fromFavorites, anchorItem) {
        itemMenu.itemId = itemId
        itemMenu.fromFavorites = fromFavorites
        if (anchorItem)
            itemMenu.popup(anchorItem, 0, anchorItem.height)
        else
            itemMenu.popup()
    }

    Component.onCompleted: {
        page.bridge.pageActivated()
        if (page.bridge.detailOpen)
            itemDialog.open()
    }

    Component.onDestruction: page.bridge.pageDeactivated()

    function closeDialogs() {
        itemMenu.close();
        itemDialog.close();
    }

    Connections {
        target: page.bridge

        function onDetailOpenChanged() {
            if (page.bridge.detailOpen)
                itemDialog.open()
            else
                itemDialog.close()
        }
    }

    component Badge: Rectangle {
        id: badge

        property string label: ""

        visible: label.length > 0
        implicitWidth: badgeText.implicitWidth + Theme.spaceS * 2
        implicitHeight: badgeText.implicitHeight + 4
        radius: 8
        color: Theme.base

        Text {
            id: badgeText
            anchors.centerIn: parent
            text: badge.label
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.smallSize
            font.weight: Font.Medium
        }
    }

    PageScroll {
        anchors.fill: parent

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Text {
                Layout.fillWidth: true
                text: qsTranslate("LibraryWidget", "Wellness Library (Internet Archive)")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.titleSize
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }

            Text {
                Layout.fillWidth: true
                text: qsTranslate("LibraryWidget", "Search and enjoy open-license books, quotes, songs, motivational speeches, meditations, and videos directly from archive.org.")
                color: Theme.subtext
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }
        }

        AppCard {
            id: disclosureCard
            visible: page.bridge.onlineEnabled
            Layout.fillWidth: true
            implicitHeight: disclosureLayout.implicitHeight + disclosureCard.padding * 2

            RowLayout {
                id: disclosureLayout
                anchors.fill: parent
                anchors.margins: disclosureCard.padding
                spacing: Theme.spaceS

                AppIcon {
                    source: "qrc:/icons/help.svg"
                    color: Theme.accent
                    Layout.preferredWidth: 20
                    Layout.preferredHeight: 20
                    Layout.alignment: Qt.AlignTop
                    Accessible.ignored: true
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("LibraryWidget", "Internet Archive connected: searches, book excerpts, and media playback connect directly to archive.org.")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                }
            }
        }

        AppCard {
            id: enableOnlineCard
            visible: !page.bridge.onlineEnabled
            Layout.fillWidth: true
            implicitHeight: enableOnlineLayout.implicitHeight + enableOnlineCard.padding * 2

            RowLayout {
                id: enableOnlineLayout
                anchors.fill: parent
                anchors.margins: enableOnlineCard.padding
                spacing: Theme.spaceM

                AppIcon {
                    source: "qrc:/icons/help.svg"
                    color: Theme.accent
                    Layout.preferredWidth: 20
                    Layout.preferredHeight: 20
                    Layout.alignment: Qt.AlignTop
                    Accessible.ignored: true
                }

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("LibraryWidget", "Internet Archive access is currently turned off in Settings. Enable it to browse books, quotes, songs, motivational speeches, and videos from archive.org.")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                }

                AppButton {
                    text: qsTranslate("LibraryWidget", "Enable Internet Archive")
                    primary: true
                    onClicked: page.bridge.enableOnlineContent()
                }
            }
        }

        AppCard {
            id: searchCard
            Layout.fillWidth: true
            implicitHeight: searchLayout.implicitHeight + searchCard.padding * 2

            ColumnLayout {
                id: searchLayout
                anchors.fill: parent
                anchors.margins: searchCard.padding
                spacing: Theme.spaceS

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spaceS

                    AppTextField {
                        id: searchField
                        Layout.fillWidth: true
                        placeholderText: qsTranslate("LibraryWidget", "Search books, quotes, songs, motivational speeches, or videos on archive.org...")
                        accessibleText: qsTranslate("LibraryWidget", "Search Internet Archive library")
                        text: page.bridge.searchQuery
                        onTextEdited: page.bridge.searchQuery = text
                        onAccepted: page.bridge.submitSearch()
                    }

                    AppButton {
                        text: qsTranslate("LibraryWidget", "Search")
                        primary: page.bridge.onlineEnabled
                        accessibleText: qsTranslate("LibraryWidget", "Search Internet Archive")
                        onClicked: page.bridge.submitSearch()
                    }

                    AppButton {
                        visible: page.bridge.onlineEnabled
                        text: qsTranslate("LibraryWidget", "Next Page")
                        accessibleText: qsTranslate("LibraryWidget", "Load next page of archive.org results")
                        onClicked: page.bridge.nextPage()
                    }

                    AppButton {
                        visible: page.bridge.canSuggest
                        enabled: !page.bridge.suggestBusy
                        text: qsTranslate("LibraryWidget", "Suggest searches")
                        accessibleText: qsTranslate("LibraryWidget", "Suggest safe wellness search queries using local AI")
                        onClicked: page.bridge.suggestSearches()
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: Theme.spaceS
                    visible: page.bridge.suggestionQueries.length > 0

                    Repeater {
                        model: page.bridge.suggestionQueries

                        delegate: AppButton {
                            required property string modelData

                            text: modelData
                            accessibleText: qsTranslate("LibraryWidget", "Use suggested search: %1").arg(modelData)
                            onClicked: {
                                page.bridge.setSearchQuery(modelData)
                                searchField.forceActiveFocus()
                            }
                        }
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: Theme.spaceS

                    Text {
                        height: Theme.buttonMinHeight
                        text: qsTranslate("LibraryWidget", "Category:")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        verticalAlignment: Text.AlignVCenter
                    }

                    Repeater {
                        model: page.bridge.categoryFilters

                        delegate: AppButton {
                            required property string modelData

                            text: modelData
                            selected: page.bridge.categoryFilter === modelData
                            accessibleText: qsTranslate("LibraryWidget", "Category filter: %1").arg(modelData)
                            onClicked: page.bridge.setCategoryFilter(modelData)
                        }
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    spacing: Theme.spaceS

                    Text {
                        height: Theme.buttonMinHeight
                        text: qsTranslate("LibraryWidget", "Format:")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        verticalAlignment: Text.AlignVCenter
                    }

                    Repeater {
                        model: page.bridge.formatFilters

                        delegate: AppButton {
                            required property string modelData

                            text: modelData
                            selected: page.bridge.formatFilter === modelData
                            accessibleText: qsTranslate("LibraryWidget", "Format filter: %1").arg(modelData)
                            onClicked: page.bridge.setFormatFilter(modelData)
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: page.bridge.statusMessage.length > 0
                    text: page.bridge.statusMessage
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                    wrapMode: Text.WordWrap
                }
            }
        }

        AppCard {
            id: favoritesCard
            Layout.fillWidth: true
            implicitHeight: favoritesLayout.implicitHeight + favoritesCard.padding * 2

            ColumnLayout {
                id: favoritesLayout
                anchors.fill: parent
                anchors.margins: favoritesCard.padding
                spacing: Theme.spaceS

                Text {
                    Layout.fillWidth: true
                    text: qsTranslate("LibraryWidget", "Saved Favorites")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.headingSize
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }

                EmptyState {
                    visible: page.bridge.favorites.length === 0
                    Layout.fillWidth: true
                    message: qsTranslate("LibraryWidget", "No saved favorites yet. Toggle Favorite on an item to save it here.")
                    actionText: qsTranslate("LibraryWidget", "Search")
                    onActionClicked: searchField.forceActiveFocus()
                }

                ListView {
                    reuseItems: true
                    id: favoritesList
                    visible: page.bridge.favorites.length > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(contentHeight, 320)
                    interactive: contentHeight > height
                    clip: true
                    spacing: Theme.spaceS
                    model: page.bridge.favorites
                    boundsBehavior: Flickable.StopAtBounds
                    Accessible.role: Accessible.List
                    Accessible.name: qsTranslate("LibraryWidget", "Saved favorite Internet Archive items")
                    ScrollBar.vertical: ScrollBar {
                        policy: favoritesList.contentHeight > favoritesList.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff
                    }

                    delegate: ItemDelegate {
                        id: favoriteRow

                        required property var modelData
                        required property int index

                        width: ListView.view.width
                        padding: Theme.spaceS
                        implicitHeight: favoriteContent.implicitHeight + topPadding + bottomPadding
                        hoverEnabled: true
                        focusPolicy: Qt.StrongFocus
                        Accessible.role: Accessible.ListItem
                        Accessible.name: favoriteRow.modelData.title
                        onClicked: page.bridge.openFavoriteItem(favoriteRow.modelData.id)

                        background: Rectangle {
                            radius: Theme.buttonRadius
                            color: favoriteRow.hovered || favoriteRow.highlighted ? Theme.surface1 : Theme.base
                            border.width: favoriteRow.activeFocus ? Theme.focusRingWidth : 0
                            border.color: Theme.accent
                            Behavior on color { ColorAnimation { duration: Theme.durationFast } }
                        }

                        contentItem: RowLayout {
                            id: favoriteContent
                            spacing: Theme.spaceS

                            Rectangle {
                                Layout.preferredWidth: 56
                                Layout.preferredHeight: 56
                                Layout.alignment: Qt.AlignVCenter
                                radius: 10
                                color: Theme.surface2
                                border.color: Theme.surface1
                                border.width: 1
                                clip: true
                                Accessible.ignored: true

                                Text {
                                    anchors.centerIn: parent
                                    text: favoriteRow.modelData.thumbEmoji || "✨"
                                    font.pixelSize: 24
                                }

                                Image {
                                    anchors.fill: parent
                                    anchors.margins: 1
                                    source: favoriteRow.modelData.thumbnail || ""
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                    visible: status === Image.Ready
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Text {
                                    Layout.fillWidth: true
                                    text: favoriteRow.modelData.title
                                    color: Theme.text
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.bodySize
                                    font.weight: Font.Medium
                                    elide: Text.ElideRight
                                    wrapMode: Text.NoWrap
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: Theme.spaceS

                                    Badge {
                                        label: favoriteRow.modelData.type
                                    }

                                    Badge {
                                        label: favoriteRow.modelData.category
                                    }

                                    Text {
                                        visible: favoriteRow.modelData.durationText.length > 0
                                        text: favoriteRow.modelData.durationText
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.smallSize
                                    }
                                }
                            }

                            AppButton {
                                Layout.alignment: Qt.AlignVCenter
                                text: ""
                                quiet: true
                                iconSource: "qrc:/icons/ui/star_filled.svg"
                                tooltip: qsTranslate("LibraryWidget", "Toggle Favorite")
                                accessibleText: qsTranslate("LibraryWidget", "Remove %1 from favorites").arg(favoriteRow.modelData.title)
                                onClicked: page.bridge.toggleFavorite(favoriteRow.modelData.id)
                            }
                        }

                        TapHandler {
                            acceptedButtons: Qt.RightButton
                            onTapped: page.openItemMenu(favoriteRow.modelData.id, true, null)
                        }
                    }
                }
            }
        }

        AppCard {
            id: resultsCard
            Layout.fillWidth: true
            implicitHeight: resultsLayout.implicitHeight + resultsCard.padding * 2

            ColumnLayout {
                id: resultsLayout
                anchors.fill: parent
                anchors.margins: resultsCard.padding
                spacing: Theme.spaceS

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.spaceS

                    Text {
                        Layout.fillWidth: true
                        text: qsTranslate("LibraryWidget", "Internet Archive Results")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.headingSize
                        font.weight: Font.DemiBold
                        wrapMode: Text.WordWrap
                    }

                    AppButton {
                        text: qsTranslate("LibraryWidget", "Toggle Favorite")
                        accessibleText: qsTranslate("LibraryWidget", "Toggle favorite on selected item")
                        onClicked: page.bridge.toggleFavoriteForActive()
                    }
                }

                EmptyState {
                    visible: page.bridge.results.length === 0
                    Layout.fillWidth: true
                    message: qsTranslate("LibraryWidget", "No items to show yet. Try a search or enable Internet Archive in Settings.")
                    iconSource: "qrc:/icons/library.svg"
                    actionText: page.bridge.onlineEnabled
                                ? qsTranslate("LibraryWidget", "Search")
                                : qsTranslate("LibraryWidget", "Enable Internet Archive")
                    onActionClicked: {
                        if (page.bridge.onlineEnabled) {
                            page.bridge.submitSearch()
                            searchField.forceActiveFocus()
                        } else {
                            page.bridge.enableOnlineContent()
                        }
                    }
                }

                ListView {
                    reuseItems: true
                    id: resultsList
                    visible: page.bridge.results.length > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: contentHeight
                    interactive: false
                    spacing: Theme.spaceS
                    model: page.bridge.results
                    boundsBehavior: Flickable.StopAtBounds
                    Accessible.role: Accessible.List
                    Accessible.name: qsTranslate("LibraryWidget", "Internet Archive search results")

                    delegate: ItemDelegate {
                        id: resultRow

                        required property var modelData
                        required property int index

                        width: resultsList.width
                        padding: Theme.spaceM
                        implicitHeight: resultContent.implicitHeight + topPadding + bottomPadding
                        hoverEnabled: true
                        focusPolicy: Qt.StrongFocus
                        Accessible.role: Accessible.ListItem
                        Accessible.name: resultRow.modelData.title
                        onClicked: page.bridge.openResultItem(resultRow.modelData.id)

                        background: Rectangle {
                            radius: Theme.buttonRadius
                            color: resultRow.hovered || resultRow.highlighted ? Theme.surface1 : Theme.base
                            border.width: resultRow.activeFocus ? Theme.focusRingWidth : 0
                            border.color: Theme.accent
                            Behavior on color { ColorAnimation { duration: Theme.durationFast } }
                        }

                        contentItem: RowLayout {
                            id: resultContent
                            spacing: Theme.spaceS

                            Rectangle {
                                Layout.preferredWidth: 56
                                Layout.preferredHeight: 56
                                Layout.alignment: Qt.AlignVCenter
                                radius: 10
                                color: Theme.surface2
                                border.color: Theme.surface1
                                border.width: 1
                                clip: true
                                Accessible.ignored: true

                                Text {
                                    anchors.centerIn: parent
                                    text: resultRow.modelData.thumbEmoji || "✨"
                                    font.pixelSize: 24
                                }

                                Image {
                                    anchors.fill: parent
                                    anchors.margins: 1
                                    source: resultRow.modelData.thumbnail || ""
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                    visible: status === Image.Ready
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 4

                                Text {
                                    Layout.fillWidth: true
                                    text: resultRow.modelData.title
                                    color: Theme.text
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.bodySize
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                    wrapMode: Text.NoWrap
                                }

                                Text {
                                    Layout.fillWidth: true
                                    visible: resultRow.modelData.summary.length > 0
                                    text: resultRow.modelData.summary
                                    color: Theme.text
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.bodySize
                                    wrapMode: Text.WordWrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                    textFormat: Text.PlainText
                                }

                                Flow {
                                    Layout.fillWidth: true
                                    spacing: Theme.spaceS

                                    Badge {
                                        label: resultRow.modelData.type
                                    }

                                    Badge {
                                        label: resultRow.modelData.category
                                    }

                                    Text {
                                        visible: resultRow.modelData.durationText.length > 0
                                        text: resultRow.modelData.durationText
                                        color: Theme.text
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.smallSize
                                    }
                                }
                            }

                            AppButton {
                                Layout.alignment: Qt.AlignTop
                                text: ""
                                quiet: true
                                iconSource: resultRow.modelData.isFavorite
                                            ? "qrc:/icons/ui/star_filled.svg"
                                            : "qrc:/icons/ui/star_empty.svg"
                                tooltip: qsTranslate("LibraryWidget", "Toggle Favorite")
                                accessibleText: qsTranslate("LibraryWidget", "Toggle favorite on %1").arg(resultRow.modelData.title)
                                onClicked: page.bridge.toggleFavorite(resultRow.modelData.id)
                            }

                            AppButton {
                                id: resultMoreButton
                                Layout.alignment: Qt.AlignTop
                                text: "…"
                                quiet: true
                                tooltip: qsTranslate("LibraryWidget", "Item actions")
                                accessibleText: qsTranslate("LibraryWidget", "Item actions for %1").arg(resultRow.modelData.title)
                                onClicked: page.openItemMenu(resultRow.modelData.id, false, resultMoreButton)
                            }
                        }

                        TapHandler {
                            acceptedButtons: Qt.RightButton
                            onTapped: page.openItemMenu(resultRow.modelData.id, false, null)
                        }
                    }
                }
            }
        }
    }

    LibraryItemDialog {
        id: itemDialog
        libraryBridge: page.bridge
    }

    AppMenu {
        id: itemMenu

        property string itemId: ""
        property bool fromFavorites: false

        MenuItem {
            implicitHeight: Theme.buttonMinHeight
            text: qsTranslate("LibraryWidget", "Open")
            palette.window: Theme.surface0
            palette.windowText: Theme.text
            palette.buttonText: Theme.text
            palette.text: Theme.text
            palette.highlight: Theme.accentSoft
            palette.highlightedText: Theme.text
            onTriggered: {
                if (itemMenu.fromFavorites)
                    page.bridge.openFavoriteItem(itemMenu.itemId)
                else
                    page.bridge.openResultItem(itemMenu.itemId)
            }
        }

        MenuItem {
            implicitHeight: Theme.buttonMinHeight
            text: qsTranslate("LibraryWidget", "Toggle Favorite")
            palette.window: Theme.surface0
            palette.windowText: Theme.text
            palette.buttonText: Theme.text
            palette.text: Theme.text
            palette.highlight: Theme.accentSoft
            palette.highlightedText: Theme.text
            onTriggered: page.bridge.toggleFavorite(itemMenu.itemId)
        }
    }
}
