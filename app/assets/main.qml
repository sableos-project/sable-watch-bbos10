import bb.cascades 1.3

TabbedPane {
    showTabsOnActionBar: true

    Tab {
        title: qsTr("Today")
        imageSource: "asset:///images/tab_today.png"
        TodayPage {}
    }
    Tab {
        title: qsTr("Trends")
        imageSource: "asset:///images/tab_trends.png"
        TrendsPage {}
    }
    Tab {
        title: qsTr("Watch")
        imageSource: "asset:///images/tab_watch.png"
        WatchPage {}
    }
    Tab {
        title: qsTr("Settings")
        imageSource: "asset:///images/tab_settings.png"
        SettingsPage {}
    }
}
