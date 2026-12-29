pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

AppDialog {
    id: root

    property int tab: 0
    property bool copied: false

    title: qsTranslate("MainWindow", "About Moodboost")
    preferredWidth: 600
    onAboutToShow: {
        tab = 0;
        copied = false;
        MainBridge.refreshDebugInfo();
    }
    onClosed: copied = false

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.spaceM

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceM

            Image {
                source: "qrc:/icons/app_logo.png"
                sourceSize.width: 56
                sourceSize.height: 56
                Layout.preferredWidth: 56
                Layout.preferredHeight: 56
                fillMode: Image.PreserveAspectFit
                Accessible.ignored: true
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Text {
                    text: qsTranslate("MainWindow", "Moodboost")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.headingSize
                    font.weight: Font.DemiBold
                }

                Text {
                    text: qsTranslate("MainWindow", "Version %1").arg(MainBridge.appVersion)
                    color: Theme.subtext
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.bodySize
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spaceS

            AppButton {
                text: qsTranslate("MainWindow", "About")
                selected: root.tab === 0
                onClicked: root.tab = 0
            }
            AppButton {
                text: qsTranslate("MainWindow", "Contributors")
                selected: root.tab === 1
                onClicked: root.tab = 1
            }
            AppButton {
                text: qsTranslate("MainWindow", "Debug Info")
                selected: root.tab === 2
                onClicked: root.tab = 2
            }
            Item { Layout.fillWidth: true }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: root.tab === 2 ? 260 : 230
            currentIndex: root.tab

            Text {
                Layout.fillWidth: true
                textFormat: Text.RichText
                wrapMode: Text.WordWrap
                color: Theme.text
                linkColor: Theme.accent
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                lineHeight: 1.35
                onLinkActivated: (link) => MainBridge.openUrl(link)
                text: qsTranslate("MainWindow",
                    "<p><b>Moodboost</b> is a private, encrypted desktop wellness companion with a mood journal, "
                    + "Internet Archive wellness library, mindfulness tools, relaxing offline games, an optional "
                    + "on-device AI companion, and optional anonymous Tor community chat.</p>"
                    + "<p><b>Copyright:</b> Copyright (C) 2026 Arnab Das.</p>"
                    + "<p><b>License:</b> Distributed under the GNU General Public License v3.0 or later (GPL-3.0-or-later).</p>"
                    + "<p><b>Project Home:</b> <a href=\"https://github.com/thisisarnabdas/Moodboost\">"
                    + "https://github.com/thisisarnabdas/Moodboost</a></p>")
            }

            Text {
                Layout.fillWidth: true
                textFormat: Text.RichText
                wrapMode: Text.WordWrap
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                lineHeight: 1.35
                text: qsTranslate("MainWindow",
                    "<p><b>Creator &amp; Lead Developer</b><br>"
                    + "Arnab Das</p>"
                    + "<p><b>Open-Source Projects &amp; Libraries</b></p>"
                    + "<ul>"
                    + "<li><b>Qt 6</b> (LGPLv3 / GPLv3)</li>"
                    + "<li><b>cjose</b> (MIT) &amp; <b>Jansson</b> (MIT)</li>"
                    + "<li><b>OpenSSL 3</b> (Apache-2.0)</li>"
                    + "<li><b>MNN</b> (Apache-2.0) &amp; <b>MNN-Pocket-0.3B</b> model (Apache-2.0)</li>"
                    + "<li><b>Tor Expert Bundle</b> (BSD-3-Clause)</li>"
                    + "<li><b>Internet Archive</b> (archive.org open-license books, audio &amp; media)</li>"
                    + "</ul>")
            }

            ColumnLayout {
                spacing: Theme.spaceS

                AppTextArea {
                    id: debugArea
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    preferredHeight: 190
                    readOnly: true
                    text: MainBridge.debugInfo
                    accessibleText: qsTranslate("MainWindow", "Debug information")
                }

                RowLayout {
                    Layout.fillWidth: true

                    Item { Layout.fillWidth: true }

                    AppButton {
                        text: root.copied ? qsTranslate("MainWindow", "Copied!")
                                           : qsTranslate("MainWindow", "Copy to Clipboard")
                        primary: true
                        onClicked: {
                            MainBridge.copyToClipboard(MainBridge.debugInfo);
                            root.copied = true;
                        }
                    }
                }
            }
        }
    }
}
