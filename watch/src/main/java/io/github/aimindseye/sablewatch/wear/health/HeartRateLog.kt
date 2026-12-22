package io.github.aimindseye.sablewatch.wear.health

/**
 * Heart rates that have not reached the phone yet, each with the time it was
 * measured. Health Services delivers them in batches, and the phone may be
 * out of range for hours.
 *
 * Keeps one reading a minute, for a day at most: during exercise the watch
 * measures every second, which the phone has no use for.
 */
class HeartRateLog {
    data class Entry(val timestampSec: Long, val bpm: Int)

    private val entries = ArrayDeque<Entry>()

    fun add(timestampSec: Long, bpm: Int) {
        if (bpm <= 0) return
        if (entries.lastOrNull()?.let { it.timestampSec / 60 == timestampSec / 60 } == true) entries.removeLast()
        entries.addLast(Entry(timestampSec, bpm))
        if (entries.size > MAX_ENTRIES) entries.removeFirst()
    }

    /** The oldest readings, as many as go into one message. */
    fun next(): List<Entry> = entries.take(MAX_PER_MESSAGE)

    /** Call when the readings from [next] were sent. */
    fun remove(sent: List<Entry>) {
        entries.removeAll(sent.toSet())
    }

    companion object {
        const val MAX_ENTRIES = 24 * 60
        const val MAX_PER_MESSAGE = 240
    }
}
