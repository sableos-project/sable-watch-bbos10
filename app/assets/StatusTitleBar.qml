import bb.cascades 1.3

// The page's name, and beside it, if wanted, the link in use and the last sync.
TitleBar {
    id: bar
    property string pageTitle
    property bool showStatus: true

    kind: TitleBarKind.FreeForm
    kindProperties: FreeFormTitleBarKindProperties {
        Container {
            layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
            leftPadding: ui.du(2.5)
            rightPadding: ui.du(2.5)
            verticalAlignment: VerticalAlignment.Fill

            Label {
                text: bar.pageTitle
                verticalAlignment: VerticalAlignment.Center
                textStyle.fontSize: FontSize.Large
                layoutProperties: StackLayoutProperties { spaceQuota: 1 }
            }
            Label {
                visible: bar.showStatus
                text: "\u25CF"
                verticalAlignment: VerticalAlignment.Center
                rightMargin: ui.du(1.0)
                textStyle.fontSize: FontSize.XSmall
                textStyle.color: sable.connected ? Color.create("#0CA30C") : Color.create("#8C8C8C")
            }
            Label {
                visible: bar.showStatus
                text: (sable.connected ? sable.linkName : qsTr("Not connected")) +
                      (health.lastSync.length > 0 ? ", " + health.lastSync : "")
                verticalAlignment: VerticalAlignment.Center
                textStyle.fontSize: FontSize.Small
                textStyle.color: Color.create("#A6A6A6")
            }
        }
    }
}
