package io.github.aimindseye.sablewatch.wear.link

import org.junit.Assert.assertEquals
import org.junit.Test
import java.net.InetAddress

class WifiLinkTest {
    private fun broadcast(ip: String, prefix: Int) =
        WifiLink.subnetBroadcast(InetAddress.getByName(ip).address, prefix).hostAddress

    @Test
    fun findsTheBroadcastAddress() {
        assertEquals("192.168.1.255", broadcast("192.168.1.20", 24))
        assertEquals("172.20.10.15", broadcast("172.20.10.4", 28))
        assertEquals("10.255.255.255", broadcast("10.1.2.3", 8))
        assertEquals("10.1.2.3", broadcast("10.1.2.3", 32))
    }
}
