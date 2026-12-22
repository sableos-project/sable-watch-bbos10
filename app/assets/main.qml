import bb.cascades 1.3

TabbedPane {
    showTabsOnActionBar: true

    Tab {
        title: "Watch"
        Page {
            titleBar: TitleBar { title: "Sable Watch" }
            ScrollView {
                Container {
                    leftPadding: ui.du(2.5)
                    rightPadding: ui.du(2.5)
                    topPadding: ui.du(2.0)
                    bottomPadding: ui.du(3.0)

                    Container {
                        background: Color.create("#1C1F24")
                        horizontalAlignment: HorizontalAlignment.Fill
                        topPadding: ui.du(2.0)
                        bottomPadding: ui.du(2.0)
                        leftPadding: ui.du(2.0)
                        rightPadding: ui.du(2.0)
                        bottomMargin: ui.du(2.0)

                        LinkRow { name: "Sync service"; up: sable.serviceRunning; note: "Not running" }
                        LinkRow { name: "Bluetooth"; up: sable.sppConnected }
                        LinkRow {
                            name: "Bluetooth LE"
                            up: sable.bleConnected
                            note: sable.sppConnected ? "Not needed" : ""
                        }
                        LinkRow {
                            name: "Wi-Fi"
                            up: sable.wifiConnected
                            note: sable.phoneIp.length > 0 ? sable.phoneIp : "No network"
                        }
                        Label {
                            text: sable.detail
                            multiline: true
                            textStyle.fontSize: FontSize.Small
                            textStyle.color: Color.LightGray
                        }
                    }

                    Container {
                        layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                        bottomMargin: ui.du(2.0)
                        StatTile {
                            title: "STEPS TODAY"
                            value: sable.steps.toString()
                            rightMargin: ui.du(1.0)
                        }
                        StatTile {
                            title: "HEART RATE"
                            value: sable.heartRate > 0 ? sable.heartRate + " bpm" : "--"
                            leftMargin: ui.du(1.0)
                        }
                    }
                    Label {
                        text: "Watch battery: " + (sable.watchBattery >= 0 ? sable.watchBattery + "%" : "--")
                    }

                    Button {
                        text: "Sync now"
                        horizontalAlignment: HorizontalAlignment.Fill
                        enabled: sable.connected
                        onClicked: sable.syncNow()
                    }
                    Button {
                        text: "Send a test alert"
                        horizontalAlignment: HorizontalAlignment.Fill
                        enabled: sable.connected
                        onClicked: sable.sendTestNotification()
                    }
                }
            }
        }
    }

    Tab {
        title: "Setup"
        Page {
            titleBar: TitleBar { title: "Connect your watch" }
            ScrollView {
                Container {
                    leftPadding: ui.du(2.5)
                    rightPadding: ui.du(2.5)
                    topPadding: ui.du(2.5)

                    Label {
                        multiline: true
                        text: "1. On the watch, open Sable Watch and allow Bluetooth.\n" +
                              "2. Tap Make discoverable on the watch.\n" +
                              "3. Here, pair it in Settings, Bluetooth.\n" +
                              "4. Tap Connect below."
                    }
                    Label {
                        text: "Watch address (only if you have several watches)"
                        multiline: true
                        textStyle.fontSize: FontSize.Small
                    }
                    TextField {
                        id: macField
                        hintText: "Found automatically"
                        text: sable.watchMac
                        input.flags: TextInputFlag.AutoCorrectionOff | TextInputFlag.PredictionOff
                    }
                    Button {
                        text: "Connect"
                        horizontalAlignment: HorizontalAlignment.Fill
                        onClicked: sable.connectWatch(macField.text)
                    }
                    Label {
                        text: sable.detail
                        multiline: true
                        textStyle.color: Color.LightGray
                    }
                    Label {
                        multiline: true
                        textStyle.fontSize: FontSize.Small
                        textStyle.color: Color.Gray
                        text: "Without Bluetooth: put both on the same Wi-Fi and tap Connect over Wi-Fi on the watch."
                    }
                }
            }
        }
    }
}
