package io.github.aimindseye.sablewatch.wear.link

import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update

data class LinkState(val connected: Boolean, val text: String)

/** What the service reports and the screen shows. Both live in the same process. */
data class BridgeStatus(
    val running: Boolean = false,
    val classic: LinkState = LinkState(false, "Off"),
    val ble: LinkState = LinkState(false, "Off"),
    val wifi: LinkState = LinkState(false, "Off"),
) {
    val connected get() = classic.connected || ble.connected || wifi.connected

    companion object {
        private val mutable = MutableStateFlow(BridgeStatus())
        val flow: StateFlow<BridgeStatus> = mutable.asStateFlow()

        fun update(change: (BridgeStatus) -> BridgeStatus) = mutable.update(change)
    }
}
