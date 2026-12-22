import bb.cascades 1.3

Page {
    titleBar: StatusTitleBar { pageTitle: qsTr("Watch"); showStatus: false }

    ScrollView {
        Container {
            leftPadding: ui.du(2.5)
            rightPadding: ui.du(2.5)
            topPadding: ui.du(2.0)
            bottomPadding: ui.du(3.0)

            Card {
                Label {
                    text: sable.watchName
                    bottomMargin: 0
                    textStyle.fontSize: FontSize.Large
                    textStyle.fontWeight: FontWeight.Bold
                }
                Label {
                    text: qsTr("Battery %1").arg(health.battery) +
                          (health.lastSync.length > 0 ? ", " + qsTr("last sync %1").arg(health.lastSync) : "")
                    topMargin: 0
                    textStyle.fontSize: FontSize.Small
                    textStyle.color: Color.create("#A6A6A6")
                }
            }

            Card {
                LinkRow {
                    name: qsTr("Sync service")
                    up: sable.serviceRunning
                    upText: qsTr("Running")
                    note: qsTr("Not running")
                }
                LinkRow { name: qsTr("Bluetooth"); up: sable.sppConnected }
                LinkRow {
                    name: qsTr("Bluetooth LE")
                    up: sable.bleConnected
                    note: sable.sppConnected ? qsTr("Not needed") : qsTr("Not connected")
                }
                LinkRow {
                    name: qsTr("Wi-Fi")
                    up: sable.wifiConnected
                    note: sable.phoneIp.length > 0 ? sable.phoneIp : qsTr("No network")
                }
                Label {
                    text: sable.detail
                    multiline: true
                    textStyle.fontSize: FontSize.Small
                    textStyle.color: Color.create("#A6A6A6")
                }
            }

            Button {
                text: qsTr("Sync now")
                horizontalAlignment: HorizontalAlignment.Fill
                enabled: sable.connected
                onClicked: sable.syncNow()
            }
            Button {
                text: qsTr("Send a test alert")
                horizontalAlignment: HorizontalAlignment.Fill
                enabled: sable.connected
                onClicked: sable.sendTestNotification()
            }

            Header { title: qsTr("Connect or change watch"); topMargin: ui.du(3.0) }
            Label {
                multiline: true
                text: qsTr("1. On the watch, open Sable Watch and allow Bluetooth.\n" +
                           "2. Tap Make discoverable on the watch.\n" +
                           "3. Tap Connect below and confirm the code on both.")
            }
            Label {
                text: qsTr("Watch address (only if you have several watches)")
                multiline: true
                textStyle.fontSize: FontSize.Small
            }
            TextField {
                id: macField
                hintText: qsTr("Found automatically")
                text: sable.watchMac
                input.flags: TextInputFlag.AutoCorrectionOff | TextInputFlag.PredictionOff
            }
            Button {
                text: qsTr("Connect")
                horizontalAlignment: HorizontalAlignment.Fill
                onClicked: sable.connectWatch(macField.text)
            }
            Label {
                multiline: true
                textStyle.fontSize: FontSize.Small
                textStyle.color: Color.create("#8C8C8C")
                text: qsTr("Without Bluetooth: put both on the same Wi-Fi and tap Connect over Wi-Fi on the watch.")
            }
        }
    }
}
