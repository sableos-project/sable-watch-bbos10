package io.github.aimindseye.sablewatch.wear.health

import io.github.aimindseye.sablewatch.wear.health.HeartRateLog.Entry
import org.junit.Assert.assertEquals
import org.junit.Test

class HeartRateLogTest {
    @Test
    fun keepsTheLastReadingOfEachMinute() {
        val log = HeartRateLog()
        log.add(600, 70)
        log.add(630, 75)
        log.add(659, 0) // no contact with the skin
        log.add(660, 80)
        assertEquals(listOf(Entry(630, 75), Entry(660, 80)), log.next())
    }

    @Test
    fun handsOutADayInSeveralMessages() {
        val log = HeartRateLog()
        val minutes = HeartRateLog.MAX_ENTRIES + 10
        for (minute in 0 until minutes) log.add(minute * 60L, 60 + minute % 50)

        val received = mutableListOf<Entry>()
        while (log.next().isNotEmpty()) {
            val message = log.next()
            assertEquals(message, log.next()) // still there if sending failed
            received += message
            log.remove(message)
        }
        assertEquals(HeartRateLog.MAX_ENTRIES, received.size)
        assertEquals(10 * 60L, received.first().timestampSec)
        assertEquals((minutes - 1) * 60L, received.last().timestampSec)
    }
}
