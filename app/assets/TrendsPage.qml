import bb.cascades 1.3
import sable 1.0

Page {
    titleBar: StatusTitleBar { pageTitle: qsTr("Trends") }

    ScrollView {
        Container {
            leftPadding: ui.du(2.5)
            rightPadding: ui.du(2.5)
            topPadding: ui.du(2.0)
            bottomPadding: ui.du(2.0)

            SegmentedControl {
                horizontalAlignment: HorizontalAlignment.Fill
                bottomMargin: ui.du(2.0)
                Option { text: qsTr("7 days"); value: 7; selected: true }
                Option { text: qsTr("30 days"); value: 30 }
                onSelectedValueChanged: health.trendDays = selectedValue
            }
            Card {
                Label {
                    text: qsTr("Steps, daily average")
                    bottomMargin: 0
                    textStyle.fontSize: FontSize.Small
                    textStyle.color: Color.create("#A6A6A6")
                }
                Label {
                    text: health.trendSteps
                    topMargin: 0
                    textStyle.fontSize: FontSize.XLarge
                    textStyle.fontWeight: FontWeight.Bold
                }
                TrendChart {
                    model: health
                    series: "steps"
                    horizontalAlignment: HorizontalAlignment.Fill
                }
                Label {
                    text: health.trendGoal
                    multiline: true
                    textStyle.fontSize: FontSize.Small
                    textStyle.color: Color.create("#8C8C8C")
                }
            }
            Card {
                Label {
                    text: qsTr("Heart rate, average")
                    bottomMargin: 0
                    textStyle.fontSize: FontSize.Small
                    textStyle.color: Color.create("#A6A6A6")
                }
                Label {
                    text: health.trendHeart
                    topMargin: 0
                    textStyle.fontSize: FontSize.XLarge
                    textStyle.fontWeight: FontWeight.Bold
                }
                TrendChart {
                    model: health
                    series: "heart"
                    horizontalAlignment: HorizontalAlignment.Fill
                }
                Label {
                    text: qsTr("Bar: lowest to highest that day. Dot: average.")
                    multiline: true
                    textStyle.fontSize: FontSize.Small
                    textStyle.color: Color.create("#8C8C8C")
                }
            }
        }
    }
}
