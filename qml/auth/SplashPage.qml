pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root

    color: Theme.base

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: Theme.alpha(Theme.accent, 0.08) }
            GradientStop { position: 0.55; color: Theme.alpha(Theme.accent, 0.0) }
            GradientStop { position: 1.0; color: Theme.alpha(Theme.base, 0.0) }
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(Theme.contentMaxWidth, parent.width - Theme.pageMargin * 2)
        spacing: Theme.spaceM

        Image {
            Layout.alignment: Qt.AlignHCenter
            source: "qrc:/icons/app_logo.png"
            sourceSize.width: 88
            sourceSize.height: 88
            fillMode: Image.PreserveAspectFit
            Accessible.role: Accessible.Graphic
            Accessible.name: qsTranslate("SplashWidget", "Moodboost logo")
        }

        Text {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignHCenter
            text: qsTranslate("SplashWidget", "Moodboost")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.titleSize
            font.weight: Font.Bold
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            Accessible.role: Accessible.Heading
        }

        Text {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignHCenter
            text: qsTranslate("SplashWidget", "Private, Encrypted Mood & Wellness Companion")
            color: Theme.subtext
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
        }

        Text {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: Theme.spaceS
            text: MainBridge.splashBridge.statusMessage.length > 0
                  ? MainBridge.splashBridge.statusMessage
                  : qsTranslate("SplashWidget", "Verifying vault encryption...")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            Accessible.role: Accessible.StaticText
            Accessible.name: qsTranslate("SplashWidget", "Startup verification status")
        }

        Text {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignHCenter
            visible: MainBridge.splashBridge.errorMessage.length > 0
            text: MainBridge.splashBridge.errorMessage
            color: Theme.red
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            Accessible.role: Accessible.AlertMessage
        }

        AppProgressBar {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 280
            Layout.maximumWidth: root.width - Theme.pageMargin * 2
            enabled: MainBridge.splashBridge.errorMessage.length === 0
            indeterminate: MainBridge.splashBridge.errorMessage.length === 0
            accessibleText: qsTranslate("SplashWidget", "Startup verification progress")
        }
    }

    Component.onCompleted: MainBridge.startup()
}
