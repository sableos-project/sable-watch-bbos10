package io.github.aimindseye.sablewatch.wear.health

import java.time.LocalDate

/**
 * A count that Health Services restarts at midnight, such as steps. The last
 * value of yesterday must not be reported as today's.
 */
class DailyTotal {
    private var day: LocalDate? = null
    private var value = 0

    fun record(value: Double, day: LocalDate) {
        this.day = day
        this.value = value.toInt()
    }

    /** Null when nothing was counted that day yet. */
    fun on(day: LocalDate): Int? = value.takeIf { this.day == day }
}
