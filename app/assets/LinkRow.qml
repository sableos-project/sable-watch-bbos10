import bb.cascades 1.3

// One link to the watch: its name and whether it is up.
Container {
    property alias name: nameLabel.text
    property bool up: false
    property string upText: qsTr("Connected")
    property string note: qsTr("Not connected")

    horizontalAlignment: HorizontalAlignment.Fill
    layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
    Label {
        id: nameLabel
        layoutProperties: StackLayoutProperties { spaceQuota: 1 }
    }
    Label {
        text: up ? upText : note
        textStyle.color: up ? Color.create("#0CA30C") : Color.create("#A6A6A6")
    }
}
