import bb.cascades 1.3

// One figure, half as wide as the page.
Container {
    property alias title: titleLabel.text
    property alias value: valueLabel.text
    property alias note: noteLabel.text

    background: Color.create("#1C1F24")
    topPadding: ui.du(2.0)
    bottomPadding: ui.du(2.0)
    leftPadding: ui.du(3.0)
    rightPadding: ui.du(1.0)
    layoutProperties: StackLayoutProperties { spaceQuota: 1 }

    Label {
        id: titleLabel
        bottomMargin: 0
        textStyle.fontSize: FontSize.Small
        textStyle.color: Color.create("#A6A6A6")
    }
    Label {
        id: valueLabel
        topMargin: 0
        bottomMargin: 0
        textStyle.fontSize: FontSize.XLarge
        textStyle.fontWeight: FontWeight.Bold
    }
    Label {
        id: noteLabel
        topMargin: 0
        textStyle.fontSize: FontSize.Small
        textStyle.color: Color.create("#8C8C8C")
    }
}
