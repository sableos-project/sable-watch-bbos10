import bb.cascades 1.3

Page {
    titleBar: StatusTitleBar { pageTitle: qsTr("Settings"); showStatus: false }

    ScrollView {
        Container {
            leftPadding: ui.du(2.5)
            rightPadding: ui.du(2.5)
            topPadding: ui.du(2.0)
            bottomPadding: ui.du(3.0)

            Card {
                Container {
                    horizontalAlignment: HorizontalAlignment.Fill
                    layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                    Label {
                        text: qsTr("Daily step goal")
                        layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                    }
                    Label {
                        text: health.formatNumber(goalSlider.rounded)
                        textStyle.fontWeight: FontWeight.Bold
                    }
                }
                Slider {
                    id: goalSlider
                    property int rounded: Math.round(immediateValue / 500) * 500
                    property bool ready: false // setting the range changes the value too
                    horizontalAlignment: HorizontalAlignment.Fill
                    fromValue: 1000
                    toValue: 20000
                    onValueChanged: {
                        if (ready) health.goal = Math.round(value / 500) * 500
                    }
                    onCreationCompleted: {
                        value = health.goal
                        ready = true
                    }
                }
            }

            Card {
                DropDown {
                    title: qsTr("Distance")
                    horizontalAlignment: HorizontalAlignment.Fill
                    Option { text: qsTr("Same as the phone"); value: 0; selected: health.units == 0 }
                    Option { text: qsTr("Kilometres"); value: 1; selected: health.units == 1 }
                    Option { text: qsTr("Miles"); value: 2; selected: health.units == 2 }
                    onSelectedValueChanged: health.units = selectedValue
                }
                Label {
                    multiline: true
                    textStyle.fontSize: FontSize.Small
                    textStyle.color: Color.create("#8C8C8C")
                    text: qsTr("Numbers, dates and times follow the region set on the phone.")
                }
            }
        }
    }
}
