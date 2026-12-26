package com.kepyur.app

/**
 * How long the adapter is told to stay off the bus on its way from USB 2 to USB 3 (the chip's switch delay, Native.usb3Switch),
 * and how often it came back with each. On a Quest it often does not, on a phone with the same adapter it always does: the
 * headset's port may be on its way to sleep just as the adapter comes back. So times well before that and well after are
 * tried in turn, twice each, and from then on the one that did best, with the others still in the running as it fails.
 * A step is about 40 ms, on top of some 0.3 s (seen: 4 is 0.48 s, 15 is 0.92 s).
 */
class Usb3Tries(saved: String = "") {
    private class Tally(var ok: Int = 0, var all: Int = 0)
    private val tallies = DELAYS.associateWith { Tally() }

    init {
        for (one in saved.split(' ')) {
            val v = one.split(':', '/').mapNotNull { it.toIntOrNull() }
            if (v.size == 3 && v[1] in 0..v[2]) tallies[v[0]]?.apply { ok = v[1]; all = v[2] }
        }
    }

    fun next(): Int {
        tallies.entries.filter { it.value.all < FIRST }.minByOrNull { it.value.all }?.let { return it.key }
        return tallies.maxByOrNull { (it.value.ok + 1f) / (it.value.all + 2) }!!.key
    }

    fun came(delay: Int, back: Boolean) {
        tallies[delay]?.apply { all++; if (back) ok++ }
    }

    /** "1:2/3 ..": delay, how often it came back, of how many. What [saved] takes. */
    override fun toString() = tallies.entries.joinToString(" ") { "${it.key}:${it.value.ok}/${it.value.all}" }

    companion object {
        val DELAYS = listOf(1, 40, 100, 15, 4)
        const val FIRST = 2
        /** How long to wait for it to come back, ms */
        fun waitMs(delay: Int) = 4000L + 50 * delay
    }
}
