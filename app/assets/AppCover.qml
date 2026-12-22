import bb.cascades 1.3

// Active Frame.
Container {
    background: Color.create("#111317")
    leftPadding: 15
    rightPadding: 15
    topPadding: 15
    bottomPadding: 15

    Label {
        text: "SABLE WATCH"
        textStyle.fontSize: FontSize.XSmall
        textStyle.fontWeight: FontWeight.Bold
        textStyle.color: Color.Cyan
    }
    Label {
        text: sable.steps + " steps"
        textStyle.fontSize: FontSize.Large
        textStyle.fontWeight: FontWeight.Bold
        textStyle.color: Color.White
    }
    Label {
        text: (sable.heartRate > 0 ? sable.heartRate + " bpm" : "No heart rate") +
              (sable.watchBattery >= 0 ? ", watch " + sable.watchBattery + "%" : "")
        textStyle.fontSize: FontSize.Small
        textStyle.color: Color.LightGray
    }
    Label {
        text: sable.connected ? "Connected" : "Not connected"
        textStyle.fontSize: FontSize.XSmall
        textStyle.color: sable.connected ? Color.Green : Color.Gray
    }
}
