import bb.cascades 1.3

// Active Frame.
Container {
    background: Color.create("#111317")
    leftPadding: ui.du(2.0)
    rightPadding: ui.du(2.0)
    topPadding: ui.du(2.0)
    bottomPadding: ui.du(2.0)

    Label {
        text: "Sable Watch"
        textStyle.fontSize: FontSize.XSmall
        textStyle.color: Color.create("#A6A6A6")
    }
    Label {
        text: health.steps
        bottomMargin: 0
        textStyle.fontSize: FontSize.XLarge
        textStyle.fontWeight: FontWeight.Bold
        textStyle.color: Color.create("#FAFAFA")
    }
    Label {
        text: health.goalText
        topMargin: 0
        textStyle.fontSize: FontSize.XSmall
        textStyle.color: Color.create("#A6A6A6")
    }
    ProgressBar {
        value: health.progress
        thickness: ui.du(1.0)
        bottomMargin: ui.du(1.5)
    }
    Label {
        text: health.heartRate
        bottomMargin: 0
        textStyle.fontSize: FontSize.Small
        textStyle.color: Color.create("#FAFAFA")
    }
    Label {
        text: qsTr("Watch %1").arg(health.battery)
        topMargin: 0
        textStyle.fontSize: FontSize.Small
        textStyle.color: Color.create("#FAFAFA")
    }
}
