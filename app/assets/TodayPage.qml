import bb.cascades 1.3

Page {
    titleBar: StatusTitleBar { pageTitle: qsTr("Today") }

    ScrollView {
        Container {
            leftPadding: ui.du(2.5)
            rightPadding: ui.du(2.5)
            topPadding: ui.du(2.0)
            bottomPadding: ui.du(2.0)

            Card {
                Label {
                    text: qsTr("Steps")
                    bottomMargin: 0
                    textStyle.fontSize: FontSize.Small
                    textStyle.color: Color.create("#A6A6A6")
                }
                Label {
                    text: health.steps
                    topMargin: 0
                    textStyle.fontSize: FontSize.PointValue
                    textStyle.fontSizeValue: 22
                    textStyle.fontWeight: FontWeight.Bold
                }
                ProgressBar { value: health.progress }
                Container {
                    topMargin: ui.du(1.0)
                    horizontalAlignment: HorizontalAlignment.Fill
                    layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                    Label {
                        text: health.goalPercent
                        textStyle.fontSize: FontSize.Small
                        layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                    }
                    Label {
                        text: health.goalLeft
                        textStyle.fontSize: FontSize.Small
                        textStyle.color: Color.create("#A6A6A6")
                    }
                }
            }

            Container {
                bottomMargin: ui.du(2.0)
                horizontalAlignment: HorizontalAlignment.Fill
                layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                StatTile {
                    title: qsTr("Distance")
                    value: health.distance
                    note: health.distanceBefore
                    rightMargin: ui.du(2.0)
                }
                StatTile {
                    title: qsTr("Calories")
                    value: health.calories
                    note: health.caloriesBefore
                }
            }
            Container {
                bottomMargin: ui.du(2.0)
                horizontalAlignment: HorizontalAlignment.Fill
                layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                StatTile {
                    title: qsTr("Floors")
                    value: health.floors
                    note: health.floorsBefore
                    rightMargin: ui.du(2.0)
                }
                StatTile {
                    title: qsTr("Watch battery")
                    value: health.battery
                    note: health.charging
                }
            }

            Card {
                Label {
                    text: qsTr("Heart rate")
                    bottomMargin: 0
                    textStyle.fontSize: FontSize.Small
                    textStyle.color: Color.create("#A6A6A6")
                }
                Container {
                    horizontalAlignment: HorizontalAlignment.Fill
                    layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                    Label {
                        text: health.heartRate
                        textStyle.fontSize: FontSize.XXLarge
                        textStyle.fontWeight: FontWeight.Bold
                        layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                    }
                    Label {
                        text: health.heartRateTime
                        verticalAlignment: VerticalAlignment.Bottom
                        textStyle.fontSize: FontSize.Small
                        textStyle.color: Color.create("#A6A6A6")
                    }
                }
                Container {
                    horizontalAlignment: HorizontalAlignment.Fill
                    layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                    Label {
                        text: qsTr("Lowest %1").arg(health.heartLowest)
                        textStyle.fontSize: FontSize.Small
                        layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                    }
                    Label {
                        text: qsTr("Average %1").arg(health.heartAverage)
                        textStyle.fontSize: FontSize.Small
                        textStyle.textAlign: TextAlign.Center
                        layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                    }
                    Label {
                        text: qsTr("Highest %1").arg(health.heartHighest)
                        textStyle.fontSize: FontSize.Small
                        textStyle.textAlign: TextAlign.Right
                        layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                    }
                }
            }
        }
    }
}
