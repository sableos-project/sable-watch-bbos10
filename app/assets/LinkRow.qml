import bb.cascades 1.3

// One link to the watch: its name and whether it is up.
Container {
    property alias name: nameLabel.text
    property bool up: false
    property string note: ""

    layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
    Label {
        id: nameLabel
        layoutProperties: StackLayoutProperties { spaceQuota: 1 }
    }
    Label {
        text: up ? "Connected" : (note.length > 0 ? note : "Not connected")
        textStyle.color: up ? Color.Green : Color.Gray
    }
}
