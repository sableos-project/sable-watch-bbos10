import bb.cascades 1.3

Container {
    property alias title: titleLabel.text
    property alias value: valueLabel.text

    background: Color.create("#1C1F24")
    topPadding: ui.du(2.0)
    bottomPadding: ui.du(2.0)
    leftPadding: ui.du(2.0)
    rightPadding: ui.du(2.0)
    layoutProperties: StackLayoutProperties { spaceQuota: 1 }

    Label {
        id: titleLabel
        textStyle.fontSize: FontSize.XSmall
        textStyle.color: Color.Gray
    }
    Label {
        id: valueLabel
        textStyle.fontSize: FontSize.XXLarge
        textStyle.fontWeight: FontWeight.Bold
    }
}
