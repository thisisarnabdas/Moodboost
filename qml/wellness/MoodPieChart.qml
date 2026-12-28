pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Item {
    id: root

    required property var distribution
    readonly property var items: root.distribution ? root.distribution : []
    readonly property int total: {
        let sum = 0;
        for (let i = 0; i < root.items.length; ++i) {
            sum += Number(root.items[i].count) || 0;
        }
        return sum;
    }
    readonly property bool hasData: root.total > 0
    readonly property bool stacked: root.width < Theme.bodySize * 24
    property real reveal: 0
    property bool needsReveal: true

    implicitWidth: 300
    implicitHeight: root.hasData ? chartGrid.implicitHeight : 220

    Accessible.role: Accessible.StaticText
    Accessible.name: qsTranslate("AnalyticsWidget", "Mood distribution pie chart")

    function baseColorCss(color) {
        return "rgb(" + Math.round(color.r * 255) + ", " + Math.round(color.g * 255) + ", "
                + Math.round(color.b * 255) + ")";
    }

    function alphaColorCss(color, alpha) {
        return "rgba(" + Math.round(color.r * 255) + ", " + Math.round(color.g * 255) + ", "
                + Math.round(color.b * 255) + ", " + alpha + ")";
    }

    function relativeLuminance(color) {
        function linear(channel) {
            return channel <= 0.03928 ? channel / 12.92 : Math.pow((channel + 0.055) / 1.055, 2.4);
        }
        return 0.2126 * linear(color.r) + 0.7152 * linear(color.g) + 0.0722 * linear(color.b);
    }

    function contrastingLabelCss(color) {
        // Android InsightsPage: luma > 0.62 ? #0F172A : #FFFFFF.
        const luma = 0.2126 * color.r + 0.7152 * color.g + 0.0722 * color.b;
        return luma > 0.62 ? "#0F172A" : "#FFFFFF";
    }

    function restartReveal() {
        root.needsReveal = true;
        if (Theme.reduceMotion) {
            revealAnim.stop();
            root.reveal = 1;
            root.needsReveal = false;
            return;
        }
        if (root.visible) {
            root.reveal = 0;
            root.needsReveal = false;
            revealAnim.restart();
        }
    }

    onDistributionChanged: {
        root.restartReveal();
        donutCanvas.requestPaint();
        emptyCanvas.requestPaint();
    }
    onRevealChanged: donutCanvas.requestPaint()
    onVisibleChanged: {
        if (!root.visible) {
            revealAnim.stop();
            if (root.reveal < 1) {
                root.needsReveal = true;
            }
        } else if (root.needsReveal) {
            root.restartReveal();
        }
    }
    Component.onCompleted: {
        if (root.needsReveal) {
            root.restartReveal();
        }
    }

    NumberAnimation {
        id: revealAnim
        target: root
        property: "reveal"
        from: 0
        to: 1
        duration: 450
        easing.type: Easing.OutCubic
        onFinished: root.needsReveal = false
    }

    Connections {
        target: Theme
        function onChanged() {
            donutCanvas.requestPaint();
            emptyCanvas.requestPaint();
        }
    }

    GridLayout {
        id: chartGrid
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        width: implicitWidth
        height: implicitHeight
        visible: root.hasData
        columns: root.stacked ? 1 : 2
        columnSpacing: Theme.spaceL
        rowSpacing: Theme.spaceM

        Item {
            id: donutArea
            Layout.preferredWidth: root.stacked
                                   ? 220
                                   : Math.max(140, Math.min(root.width * 0.46, 210))
            Layout.preferredHeight: 220
            Layout.alignment: root.stacked ? Qt.AlignHCenter : Qt.AlignVCenter

            Canvas {
                id: donutCanvas
                anchors.fill: parent
                renderStrategy: Canvas.Cooperative
                Accessible.ignored: true
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.clearRect(0, 0, donutCanvas.width, donutCanvas.height);
                    if (!root.hasData) {
                        return;
                    }

                    const w = donutCanvas.width;
                    const h = donutCanvas.height;
                    const cx = w / 2;
                    const cy = h / 2;
                    const outerRadius = Math.min(w, h) / 2 - 8;
                    if (outerRadius < 24) {
                        return;
                    }
                    const innerRadius = outerRadius * 0.54;
                    const twoPi = Math.PI * 2;
                    const progress = Math.max(0, Math.min(1, root.reveal));
                    let startAngle = -Math.PI / 2;
                    let remaining = twoPi * progress;

                    for (let i = 0; i < root.items.length; ++i) {
                        const item = root.items[i];
                        const count = Number(item.count) || 0;
                        if (count <= 0) {
                            continue;
                        }
                        const fraction = count / root.total;
                        const span = fraction * twoPi;
                        if (remaining <= 0) {
                            break;
                        }
                        const drawnSpan = Math.min(span, remaining);
                        if (drawnSpan > 0.0001) {
                            const sliceColor = Theme.moodColor(item.key);
                            ctx.beginPath();
                            ctx.arc(cx, cy, outerRadius, startAngle, startAngle + drawnSpan, false);
                            ctx.arc(cx, cy, innerRadius, startAngle + drawnSpan, startAngle, true);
                            ctx.closePath();
                            ctx.fillStyle = root.baseColorCss(sliceColor);
                            ctx.fill();
                            ctx.lineWidth = 1.5;
                            ctx.strokeStyle = root.baseColorCss(Theme.surface0);
                            ctx.stroke();
                        }
                        startAngle += span;
                        remaining -= span;
                    }

                    if (progress >= 0.999) {
                        ctx.font = "600 " + Theme.smallSize + "px " + Theme.fontFamily;
                        ctx.textAlign = "center";
                        ctx.textBaseline = "middle";
                        let labelStart = -Math.PI / 2;
                        const midRadius = (outerRadius + innerRadius) * 0.5;
                        for (let j = 0; j < root.items.length; ++j) {
                            const item = root.items[j];
                            const count = Number(item.count) || 0;
                            if (count <= 0) {
                                continue;
                            }
                            const fraction = count / root.total;
                            const span = fraction * twoPi;
                            if (fraction >= 0.08) {
                                const midAngle = labelStart + span / 2;
                                const x = cx + Math.cos(midAngle) * midRadius;
                                const y = cy + Math.sin(midAngle) * midRadius;
                                ctx.fillStyle = root.contrastingLabelCss(Theme.moodColor(item.key));
                                ctx.fillText(Math.round(fraction * 100) + "%", x, y);
                            }
                            labelStart += span;
                        }
                    }
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                spacing: 0
                opacity: root.reveal

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: root.total
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.metricSize
                    font.weight: Font.DemiBold
                }

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: root.total === 1
                          ? qsTranslate("MoodPieChartWidget", "entry")
                          : qsTranslate("MoodPieChartWidget", "entries")
                    color: Theme.subtext
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.smallSize
                }
            }
        }

        ColumnLayout {
            id: legendColumn
            Layout.alignment: root.stacked ? Qt.AlignHCenter : Qt.AlignVCenter
            spacing: Theme.spaceS

            Repeater {
                model: root.items
                delegate: RowLayout {
                    id: legendRow
                    required property var modelData
                    required property int index

                    spacing: Theme.spaceS

                    Rectangle {
                        Layout.preferredWidth: 10
                        Layout.preferredHeight: 10
                        Layout.alignment: Qt.AlignVCenter
                        radius: 3
                        color: Theme.moodColor(legendRow.modelData.key)
                        Accessible.ignored: true
                    }

                    Text {
                        text: {
                            const pct = root.total > 0
                                        ? Math.round(legendRow.modelData.count * 100 / root.total)
                                        : 0;
                            return legendRow.modelData.label + " (" + pct + "%, "
                                   + legendRow.modelData.count + ")";
                        }
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.bodySize
                        wrapMode: Text.WordWrap
                        Accessible.name: text
                    }
                }
            }
        }
    }

    Canvas {
        id: emptyCanvas
        anchors.fill: parent
        visible: !root.hasData
        renderStrategy: Canvas.Cooperative
        Accessible.ignored: true
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onVisibleChanged: if (visible) requestPaint()
        onPaint: {
            const ctx = getContext("2d");
            ctx.clearRect(0, 0, emptyCanvas.width, emptyCanvas.height);
            if (root.hasData) {
                return;
            }
            const ringSize = Math.min(emptyCanvas.width, emptyCanvas.height) * 0.72;
            if (ringSize <= 32) {
                return;
            }
            ctx.beginPath();
            ctx.arc(emptyCanvas.width / 2, emptyCanvas.height / 2, ringSize / 2, 0, Math.PI * 2);
            ctx.lineWidth = 10;
            ctx.globalAlpha = 0.6;
            ctx.strokeStyle = Theme.dark ? "#39424E" : "#E4DDD0";
            ctx.stroke();
        }
    }

    Text {
        anchors.centerIn: parent
        width: Math.min(parent.width * 0.78, Math.min(parent.width, parent.height) * 0.54)
        visible: !root.hasData
        text: qsTranslate("MoodPieChartWidget", "No mood entries yet")
        color: Theme.subtext
        font.family: Theme.fontFamily
        font.pixelSize: Theme.smallSize
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        Accessible.name: text
    }
}
