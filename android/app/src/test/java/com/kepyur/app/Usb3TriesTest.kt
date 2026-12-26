package com.kepyur.app

import org.junit.Assert.assertEquals
import org.junit.Test

class Usb3TriesTest {
    @Test fun `each delay is tried twice, then the best one is kept until it fails too often`() {
        var t = Usb3Tries()
        val seen = mutableListOf<Int>()
        repeat(10) {
            val d = t.next(); seen += d
            t.came(d, d == 40)
            t = Usb3Tries(t.toString())  // (the app starts again in between)
        }
        assertEquals(Usb3Tries.DELAYS + Usb3Tries.DELAYS, seen)
        assertEquals("1:0/2 40:2/2 100:0/2 15:0/2 4:0/2", t.toString())
        repeat(5) { assertEquals(40, t.next()); t.came(40, true) }
        repeat(40) { t.came(40, false) }
        assert(t.next() != 40)
    }

    @Test fun `what cannot be read counts as nothing`() {
        assertEquals("1:0/0 40:1/2 100:0/0 15:0/0 4:0/0", Usb3Tries("x 40:1/2 7:1/1 100:5/2 4").toString())
        assertEquals(9000L, Usb3Tries.waitMs(100))
    }
}
