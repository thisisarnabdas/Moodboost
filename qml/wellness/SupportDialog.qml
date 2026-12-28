pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

AppDialog {
    id: root

    title: qsTranslate("MainWindow", "Support & Crisis Resources")
    preferredWidth: 600

    readonly property real overlayHeight: parent ? parent.height : 720
    readonly property real reservedHeight: Theme.spaceL * 2 + 48
                                           + (emergencyCard.visible ? 5 : 4) * Theme.spaceM
                                           + disclaimerCard.implicitHeight
                                           + countryRow.implicitHeight
                                           + (emergencyCard.visible ? emergencyCard.implicitHeight : 0)
                                           + Math.max(Theme.buttonMinHeight, Math.round(Theme.bodySize * 2.4))

    onAboutToShow: MainBridge.supportBridge.refreshForCountry("")

    Connections {
        target: MainBridge.supportBridge
        function onChanged() {
            countryCombo.currentIndex = MainBridge.supportBridge.selectedIndex
        }
    }

    AppCard {
        id: disclaimerCard

        Layout.fillWidth: true
        implicitHeight: disclaimerLayout.implicitHeight + disclaimerCard.padding * 2
        padding: Theme.spaceM
        color: Theme.alpha(Theme.accent, 0.10)

        RowLayout {
            id: disclaimerLayout
            anchors.fill: parent
            anchors.margins: disclaimerCard.padding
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
                text: qsTranslate("SupportWidget", "Moodboost is not a medical or emergency service. If you are in danger or thinking about harming yourself, contact local emergency services now.")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }
        }
    }

    RowLayout {
        id: countryRow

        Layout.fillWidth: true
        spacing: Theme.spaceM

        Text {
            text: qsTranslate("SupportWidget", "Country / Region:")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
        }

        AppComboBox {
            id: countryCombo
            Layout.fillWidth: true
            accessibleText: qsTranslate("SupportWidget", "Select country for crisis helplines")
            model: MainBridge.supportBridge.countryChoices
            onActivated: function(index) {
                const list = MainBridge.supportBridge.countries;
                if (index >= 0 && index < list.length) {
                    MainBridge.supportBridge.refreshForCountry(list[index].code);
                }
            }
        }
    }

    AppCard {
        id: emergencyCard

        visible: MainBridge.supportBridge.emergencyText.length > 0
        Layout.fillWidth: true
        implicitHeight: emergencyLayout.implicitHeight + emergencyCard.padding * 2
        padding: Theme.spaceM
        color: Theme.peachSoft

        RowLayout {
            id: emergencyLayout
            anchors.fill: parent
            anchors.margins: emergencyCard.padding
            spacing: Theme.spaceM

            AppIcon {
                source: "qrc:/icons/help.svg"
                color: Theme.peach
                Layout.preferredWidth: 22
                Layout.preferredHeight: 22
                Accessible.ignored: true
            }

            Text {
                Layout.fillWidth: true
                text: MainBridge.supportBridge.emergencyText
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }
        }
    }

    ScrollView {
        id: servicesScroll

        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(280, Math.max(80, root.overlayHeight - root.reservedHeight - Theme.spaceM))
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical.policy: contentHeight > height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff

        ColumnLayout {
            id: servicesColumn

            width: servicesScroll.availableWidth
            spacing: Theme.spaceS

            Text {
                visible: MainBridge.supportBridge.services.length === 0
                Layout.fillWidth: true
                text: qsTranslate("SupportWidget", "No local entries listed. Use the global helpline directory below.")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                wrapMode: Text.WordWrap
            }

            Repeater {
                model: MainBridge.supportBridge.services

                delegate: AppCard {
                    id: serviceCard
                    required property var modelData

                    Layout.fillWidth: true
                    implicitHeight: serviceLayout.implicitHeight + serviceCard.padding * 2
                    padding: Theme.spaceM
                    color: Theme.alpha(Theme.surface1, 0.30)

                    ColumnLayout {
                        id: serviceLayout
                        anchors.fill: parent
                        anchors.margins: serviceCard.padding
                        spacing: Theme.spaceS

                        Text {
                            Layout.fillWidth: true
                            text: serviceCard.modelData.name
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            visible: serviceCard.modelData.phone.length > 0
                            Layout.fillWidth: true
                            text: qsTranslate("SupportWidget", "Phone: %1").arg(serviceCard.modelData.phone)
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            visible: serviceCard.modelData.sms.length > 0
                            Layout.fillWidth: true
                            text: qsTranslate("SupportWidget", "Text / Chat: %1").arg(serviceCard.modelData.sms)
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            visible: serviceCard.modelData.hours.length > 0
                            Layout.fillWidth: true
                            text: qsTranslate("SupportWidget", "Hours: %1").arg(serviceCard.modelData.hours)
                            color: Theme.text
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.bodySize
                            wrapMode: Text.WordWrap
                        }

                        AppButton {
                            visible: serviceCard.modelData.url.length > 0
                            Layout.alignment: Qt.AlignLeft
                            text: qsTranslate("SupportWidget", "Open Website")
                            accessibleText: qsTranslate("SupportWidget", "Open %1 website").arg(serviceCard.modelData.name)
                            onClicked: MainBridge.supportBridge.openUrl(serviceCard.modelData.url)
                        }
                    }
                }
            }
        }
    }

    AppButton {
        Layout.fillWidth: true
        primary: true
        enabled: MainBridge.supportBridge.fallbackUrl.length > 0
        text: MainBridge.supportBridge.fallbackLabel.length > 0
              ? MainBridge.supportBridge.fallbackLabel
              : qsTranslate("SupportWidget", "Find A Helpline (Global Crisis Directory)")
        accessibleText: qsTranslate("SupportWidget", "Open global helpline directory in browser")
        onClicked: MainBridge.supportBridge.openUrl(MainBridge.supportBridge.fallbackUrl)
    }
}
