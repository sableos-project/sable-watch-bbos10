package io.github.aimindseye.sablewatch.wear.health

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test
import java.time.LocalDate

class DailyTotalTest {
    private val monday = LocalDate.of(2026, 12, 21)

    @Test
    fun forgetsTheTotalAtMidnight() {
        val steps = DailyTotal()
        assertNull(steps.on(monday))
        steps.record(6240.0, monday)
        assertEquals(6240, steps.on(monday))
        assertNull(steps.on(monday.plusDays(1)))
        steps.record(12.9, monday.plusDays(1))
        assertEquals(12, steps.on(monday.plusDays(1)))
    }
}
