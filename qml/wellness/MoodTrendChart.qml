pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Item {
    id: root

    required property var points
    readonly property var items: root.points ? root.points : []
    readonly property bool hasEntries: {
        for (let i = 0; i < root.items.length; ++i) {
            if (root.items[i].hasEntries) {
                return true;
            }
        }
        return false;
    }
    property int hoveredIndex: -1
    property real reveal: 0
    property bool needsReveal: true

    readonly property var detailPoint: {
        if (!root.hasEntries) {
            return null;
        }
        if (root.hoveredIndex >= 0 && root.hoveredIndex < root.items.length
                && root.items[root.hoveredIndex].hasEntries) {
            return root.items[root.hoveredIndex];
        }
        for (let i = 0; i < root.items.length; ++i) {
            if (root.items[i].isBest) {
                return root.items[i];
            }
        }
        for (let i = 0; i < root.items.length; ++i) {
            if (root.items[i].hasEntries) {
                return root.items[i];
            }
        }
        return null;
    }

    implicitWidth: 320
    implicitHeight: 290

    Accessible.role: Accessible.StaticText
    Accessible.name: qsTranslate("AnalyticsWidget", "7-day mood valence trend chart")

    function baseColorCss(color) {
        return "rgb(" + Math.round(color.r * 255) + ", " + Math.round(color.g * 255) + ", "
                + Math.round(color.b * 255) + ")";
    }

    function alphaColorCss(color, alpha) {
        return "rgba(" + Math.round(color.r * 255) + ", " + Math.round(color.g * 255) + ", "
                + Math.round(color.b * 255) + ", " + alpha + ")";
    }

    function plotGeometry() {
        const w = canvas.width;
        const h = canvas.height;
        const left = Math.max(42, Theme.smallSize * 2.6);
        const right = Math.max(20, Theme.smallSize * 1.9);
        const top = 18;
        const count = root.items.length;
        const plotWidth = Math.max(0, w - left - right);
        const slot = count > 1 ? plotWidth / (count - 1) : plotWidth;
        const maxLabelWidth = Theme.smallSize * 3.5;
        const staggerLabels = count > 1 && slot < maxLabelWidth + 4;
        const baseBottom = Math.max(30, Theme.smallSize * 1.9);
        const bottom = baseBottom + (staggerLabels ? Theme.smallSize * 1.45 : 0);
        return {
            left: left,
            top: top,
            right: right,
            staggerLabels: staggerLabels,
            bottom: bottom,
            plotW: plotWidth,
            plotH: Math.max(0, h - top - bottom),
            width: w,
            height: h
        };
    }

    function xForIndex(index, count, geo) {
        if (count <= 1) {
            return geo.left + geo.plotW / 2;
        }
        return geo.left + 8 + (index / (count - 1)) * Math.max(0, geo.plotW - 16);
    }

    function yForValence(valence, geo) {
        const clamped = Math.max(-2, Math.min(2, valence));
        const norm = (clamped + 2) / 4;
        return geo.top + geo.plotH - norm * geo.plotH;
    }

    function updateHover(px, py) {
        if (!root.hasEntries) {
            root.hoveredIndex = -1;
            return;
        }
        const geo = root.plotGeometry();
        const count = root.items.length;
        let closest = -1;
        let closestDistSq = 16 * 16;
        for (let i = 0; i < count; ++i) {
            const point = root.items[i];
            if (!point.hasEntries) {
                continue;
            }
            const x = root.xForIndex(i, count, geo);
            const y = root.yForValence(Number(point.average), geo);
            const dx = px - x;
            const dy = py - y;
            const distSq = dx * dx + dy * dy;
            if (distSq <= closestDistSq) {
                closestDistSq = distSq;
                closest = i;
            }
        }
        if (closest !== root.hoveredIndex) {
            root.hoveredIndex = closest;
        }
    }

    function formatPoint(point) {
        if (!point) {
            return "";
        }
        return qsTranslate("MoodTrendChartWidget", "%1\nAvg valence: %2\nEntries: %3")
            .arg(point.tooltipDate)
            .arg(Number(point.average).toFixed(2))
            .arg(point.count);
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

    onPointsChanged: {
        root.hoveredIndex = -1;
        root.restartReveal();
        canvas.requestPaint();
    }
    onRevealChanged: canvas.requestPaint()
    onHoveredIndexChanged: canvas.requestPaint()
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
            canvas.requestPaint();
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Theme.spaceS

        Item {
            id: plotArea
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 180

            Canvas {
                id: canvas
                anchors.fill: parent
                visible: root.hasEntries
                renderStrategy: Canvas.Cooperative
                Accessible.ignored: true
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onVisibleChanged: if (visible) requestPaint()
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.clearRect(0, 0, canvas.width, canvas.height);
                    if (!root.hasEntries) {
                        return;
                    }
                    const geo = root.plotGeometry();
                    if (geo.plotW < 24 || geo.plotH < 24) {
                        return;
                    }
                    const count = root.items.length;
                    const textStyle = root.baseColorCss(Theme.subtext);
                    const gridStyle = Theme.dark ? "#39424E" : "#E4DDD0";

                    // Horizontal gridlines and -2..+2 valence labels.
                    ctx.font = Theme.smallSize + "px " + Theme.fontFamily;
                    ctx.textAlign = "right";
                    ctx.textBaseline = "middle";
                    for (let v = -2; v <= 2; ++v) {
                        const y = root.yForValence(v, geo);
                        ctx.beginPath();
                        ctx.moveTo(geo.left, y);
                        ctx.lineTo(geo.left + geo.plotW, y);
                        ctx.lineWidth = v === 0 ? 1.2 : 1.0;
                        ctx.globalAlpha = v === 0 ? 0.5 : 0.22;
                        ctx.strokeStyle = gridStyle;
                        ctx.setLineDash(v === 0 ? [] : [4, 4]);
                        ctx.stroke();
                        ctx.setLineDash([]);
                        ctx.globalAlpha = 1.0;
                        ctx.fillStyle = textStyle;
                        ctx.fillText(v > 0 ? "+" + v : String(v), geo.left - 8, y);
                    }

                    // Date labels along the bottom (staggered on two rows when narrow/large text).
                    ctx.textAlign = "center";
                    ctx.textBaseline = "top";
                    ctx.fillStyle = textStyle;
                    const labelBaseY = geo.top + geo.plotH + 6;
                    for (let d = 0; d < count; ++d) {
                        const x = root.xForIndex(d, count, geo);
                        const y = geo.staggerLabels && (d % 2 === 1)
                                  ? labelBaseY + Theme.smallSize * 1.35
                                  : labelBaseY;
                        ctx.fillText(String(root.items[d].label), x, y);
                    }

                    const progress = Math.max(0, Math.min(1, root.reveal));
                    ctx.save();
                    ctx.beginPath();
                    ctx.rect(geo.left, geo.top, geo.plotW * progress, geo.plotH);
                    ctx.clip();

                    // Smooth Catmull-Rom splines converted to cubic Bezier runs.
                    let runStart = 0;
                    while (runStart < count) {
                        while (runStart < count && !root.items[runStart].hasEntries) {
                            ++runStart;
                        }
                        if (runStart >= count) {
                            break;
                        }
                        let runEnd = runStart;
                        while (runEnd + 1 < count && root.items[runEnd + 1].hasEntries) {
                            ++runEnd;
                        }
                        const runLen = runEnd - runStart + 1;
                        if (runLen >= 2) {
                            const runPts = [];
                            for (let idx = runStart; idx <= runEnd; ++idx) {
                                runPts.push({
                                    x: root.xForIndex(idx, count, geo),
                                    y: root.yForValence(Number(root.items[idx].average), geo)
                                });
                            }
                            ctx.beginPath();
                            ctx.moveTo(runPts[0].x, runPts[0].y);
                            for (let j = 0; j < runLen - 1; ++j) {
                                const p0 = j === 0 ? runPts[0] : runPts[j - 1];
                                const p1 = runPts[j];
                                const p2 = runPts[j + 1];
                                const p3 = j + 2 < runLen ? runPts[j + 2] : runPts[runLen - 1];
                                let c1x = p1.x + (p2.x - p0.x) / 6;
                                let c1y = p1.y + (p2.y - p0.y) / 6;
                                let c2x = p2.x - (p3.x - p1.x) / 6;
                                let c2y = p2.y - (p3.y - p1.y) / 6;
                                c1y = Math.max(geo.top, Math.min(geo.top + geo.plotH, c1y));
                                c2y = Math.max(geo.top, Math.min(geo.top + geo.plotH, c2y));
                                ctx.bezierCurveTo(c1x, c1y, c2x, c2y, p2.x, p2.y);
                            }
                            ctx.lineWidth = 2.5;
                            ctx.lineJoin = "round";
                            ctx.lineCap = "round";
                            ctx.strokeStyle = "#0F766E";
                            ctx.stroke();
                        }
                        runStart = runEnd + 1;
                    }

                    // Nodes, hover halo and best-day highlight.
                    const surfaceStyle = root.baseColorCss(Theme.surface0);
                    const accentStyle = "#0F766E";
                    const bestStyle = "#E6A23C";
                    for (let n = 0; n < count; ++n) {
                        const point = root.items[n];
                        if (!point.hasEntries) {
                            continue;
                        }
                        const x = root.xForIndex(n, count, geo);
                        const y = root.yForValence(Number(point.average), geo);
                        if (n === root.hoveredIndex) {
                            ctx.beginPath();
                            ctx.arc(x, y, 10.5, 0, Math.PI * 2);
                            ctx.fillStyle = root.alphaColorCss(Theme.accent, 0.28);
                            ctx.fill();
                        }
                        const isBest = Boolean(point.isBest);
                        if (isBest) {
                            ctx.beginPath();
                            ctx.arc(x, y, 8, 0, Math.PI * 2);
                            ctx.lineWidth = 2.5;
                            ctx.strokeStyle = bestStyle;
                            ctx.stroke();
                        }
                        ctx.beginPath();
                        ctx.arc(x, y, 4.5, 0, Math.PI * 2);
                        ctx.fillStyle = isBest ? bestStyle : accentStyle;
                        ctx.fill();
                        ctx.lineWidth = 1.5;
                        ctx.strokeStyle = surfaceStyle;
                        ctx.stroke();
                    }
                    ctx.restore();
                }
            }

            Text {
                anchors.centerIn: parent
                visible: !root.hasEntries
                width: Math.min(parent.width, 260)
                text: qsTranslate("MoodTrendChartWidget", "No mood entries in this period")
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                Accessible.name: text
            }

            MouseArea {
                anchors.fill: parent
                enabled: root.hasEntries
                hoverEnabled: true
                onPositionChanged: function(mouse) { root.updateHover(mouse.x, mouse.y) }
                onExited: root.hoveredIndex = -1
            }
        }

        Text {
            id: detailText
            Layout.fillWidth: true
            visible: root.hasEntries && text.length > 0
            text: root.formatPoint(root.detailPoint)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            wrapMode: Text.WordWrap
            Accessible.name: text
        }
    }
}
