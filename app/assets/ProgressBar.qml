import bb.cascades 1.3

Container {
    id: bar
    property real value: 0 // 0 to 1
    property real thickness: ui.du(1.5)

    background: Color.create("#184F95")
    horizontalAlignment: HorizontalAlignment.Fill
    preferredHeight: thickness
    layout: StackLayout { orientation: LayoutOrientation.LeftToRight }

    Container {
        visible: bar.value > 0
        background: Color.create("#3987E5")
        preferredHeight: bar.thickness
        layoutProperties: StackLayoutProperties { spaceQuota: Math.max(bar.value, 0.01) }
    }
    Container {
        visible: bar.value < 1
        preferredHeight: bar.thickness
        layoutProperties: StackLayoutProperties { spaceQuota: Math.max(1 - bar.value, 0.01) }
    }
}
