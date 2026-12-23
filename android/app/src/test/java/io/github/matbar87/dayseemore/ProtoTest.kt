package io.github.matbar87.dayseemore

import org.junit.Assert.*
import org.junit.Test

class ProtoTest {
    private fun hex(s: String) = s.replace(" ", "").chunked(2).map { it.toInt(16).toByte() }.toByteArray()

    @Test fun query() = assertArrayEquals(
        hex("4453 0000 0001 0000 0000 0000 09 6765656b6d61676963 05 6c6f63616c 00 0001 0001"), Proto.mdnsQuery("geekmagic.local"))

    @Test fun answers() {
        val rr = "8001 00000078 0004 c0a80117"
        val plain = hex("0000 8400 0000 0001 0000 0000 09 6765656b6d61676963 05 6c6f63616c 00 0001 $rr")
        assertEquals("192.168.1.23", Proto.mdnsAddress(plain, plain.size, "GeekMagic.local"))
        assertNull(Proto.mdnsAddress(plain, plain.size, "inna.local"))
        for (n in 0 until plain.size) assertNull("ucięte do $n", Proto.mdnsAddress(plain, n, "geekmagic.local"))
        // z pytaniem i nazwą jako wskaźnikiem (tak odpowiada urządzenie zwykłemu klientowi DNS)
        val ptr = hex("4453 8400 0001 0001 0000 0000 09 6765656b6d61676963 05 6c6f63616c 00 0001 0001 c00c 0001 $rr")
        assertEquals("192.168.1.23", Proto.mdnsAddress(ptr, ptr.size, "geekmagic.local"))
        val loop = hex("0000 8400 0000 0001 0000 0000 c00c 0001 $rr")
        assertNull("wskaźnik na siebie", Proto.mdnsAddress(loop, loop.size, "geekmagic.local"))
        assertNull("własne pytanie", Proto.mdnsQuery("geekmagic.local").let { Proto.mdnsAddress(it, it.size, "geekmagic.local") })
    }

    @Test fun clock() {
        assertEquals("00:00", Proto.clock(-5)); assertEquals("07:42", Proto.clock(462))
        assertEquals("59:59", Proto.clock(3599)); assertEquals("1:00:00", Proto.clock(3600)); assertEquals("99:59:59", Proto.clock(359999))
    }

    @Test fun terms() {
        val now = java.time.LocalDateTime.of(2026, 12, 23, 2, 17, 40)
        fun t(at: String, rep: Int, past: Boolean) = Proto.term(at, rep, past, now).format(Proto.AT)
        assertEquals("jednorazowy przyszły zostaje", "2026-12-24T17:00", t("2026-12-24T17:00", 0, false))
        assertEquals("jednorazowy miniony", "2026-12-23T03:00", t("2026-12-01T17:00", 0, false)); assertEquals("2026-12-23T03:00", t("", 0, false))
        assertEquals("powtarzany miniony zostaje", "2026-12-01T17:00", t("2026-12-01T17:00", 3, false))
        assertEquals("stoper liczy od przeszłości", "2026-12-14T08:00", t("2026-12-14T08:00", 0, true)); assertEquals("fabryczny", "2026-12-23T02:17", t("2026-01-01T08:00", 0, true))
        val five = java.time.LocalDateTime.of(2027, 5, 1, 17, 0)
        assertEquals("2026-12-23T17:00", Proto.firstDay(five, false, now).format(Proto.AT)); assertEquals("2026-12-16T17:00", Proto.firstDay(five, true, now).format(Proto.AT))
    }

    @Test fun steps() {
        assertEquals(30, Proto.step(25, true, 5)); assertEquals(20, Proto.step(25, false, 5)); assertEquals(55, Proto.step(52, true, 5)); assertEquals(50, Proto.step(52, false, 5))
        assertEquals(5, Proto.step(1, true, 5)); assertEquals(0, Proto.step(1, false, 1)); assertEquals(-1, Proto.step(0, false, 1))
    }

    @Test fun screens() {
        assertEquals((0..23).toList(), Proto.order(""))
        assertEquals(listOf(3, 1, 0, 2), Proto.order("3,1,99,3").take(4)); assertEquals(24, Proto.order("3,1").size)
        val o = Proto.order("2,0,1")
        assertEquals(0, Proto.neighbour(o, 2, 1) { true }); assertEquals(23, Proto.neighbour(o, 2, -1) { true })
        assertEquals(1, Proto.neighbour(o, 2, 1) { it == 1 }); assertEquals(2, Proto.neighbour(o, 2, 1) { false })
    }

    @Test fun installed() {
        val all = 0 until Proto.SCREENS
        assertEquals((0..15).toList(), all.filter { Proto.installed(it, null, false, false, 255) })  // firmware sprzed modułów
        assertEquals(listOf(0, 1, 2, 4, 8, 14, 15), all.filter { Proto.installed(it, 0, false, false, 0) })
        assertEquals((0..23).toList(), all.filter { Proto.installed(it, 127, true, true, 255) })
        assertEquals(listOf(6, 7, 10, 16, 18), all.filter { Proto.installed(it, 2, true, true, 5) } - listOf(0, 1, 2, 4, 8, 14, 15).toSet())
        assertEquals(5, Proto.slots("[{\"def\":{\"id\":\"prad\"}},null,{\"def\":{}},null,null,null,null,null]")); assertEquals(0, Proto.slots("[null,null]"))
    }

    @Test fun texts() {
        assertEquals("a b", Proto.fit("  a \n b ", 10))
        val long = Proto.fit("ąęół".repeat(60), 159)
        assertTrue(long.endsWith("…") && long.toByteArray().size <= 159)
        assertTrue(Proto.fit("😀".repeat(60), 159).let { it.toByteArray().size <= 159 && '\uFFFD' !in it })
        assertEquals("title=a+b%26c&x=%C4%85", Proto.form(listOf("title" to "a b&c", "x" to "ą")))
    }

    @Test fun codes() {
        for (t in listOf("Twój kod to 123456", "Kod SMS: 12-34-56", "G-482913 is your Google verification code", "PIN 4821", "Hasło jednorazowe 8841 2209",
                         "Your code is 123 456.", "Kod autoryzacyjny: 481920, nie podawaj nikomu")) assertTrue(t, Proto.looksLikeCode(t))
        for (t in listOf("Paczka 6200123 czeka", "Spotkanie o 14:32", "Kod rabatowy ZIMA", "Zadzwoń pod 600 700 800", "Hasło zmienione 2026-12-22", "Kod wejścia działa od 08:00", "Token wygasa 31.12.2026"))
            assertFalse(t, Proto.looksLikeCode(t))
    }

    @Test fun addresses() {
        val home = Proto.neighbours("192.168.1.23", 24)
        assertEquals(253, home.size); assertEquals("192.168.1.1", home.first()); assertEquals("192.168.1.254", home.last()); assertFalse("192.168.1.23" in home)
        assertEquals(listOf("10.0.0.1"), Proto.neighbours("10.0.0.2", 30))
        assertEquals(1021, Proto.neighbours("192.168.5.9", 22).size); assertEquals("192.168.4.1", Proto.neighbours("192.168.5.9", 22).first())
        val big = Proto.neighbours("10.1.2.3", 8)
        assertEquals(253, big.size); assertEquals("10.1.2.1", big.first())
        assertTrue(Proto.neighbours("255.255.255.254", 24).last() == "255.255.255.253")
        for (bad in listOf("", "fe80::1", "1.2.3.400")) assertTrue(Proto.neighbours(bad, 24).isEmpty())
        assertTrue(Proto.neighbours("10.0.0.2", 32).isEmpty())
    }

    @Test fun panelForm() {
        val f = listOf("city" to "Łódź & okolice", "tm_name" to "a=b", "admin" to "", "x" to "1+1 %")
        assertEquals(f, Proto.fields(Proto.form(f))); assertTrue(Proto.fields("").isEmpty())
    }

    @Test fun versions() {
        assertTrue(Proto.atLeast("0.7.0", 0, 7)); assertTrue(Proto.atLeast("1.0", 0, 7)); assertFalse(Proto.atLeast("0.6.3", 0, 7)); assertFalse(Proto.atLeast("", 0, 7))
    }

    @Test fun night() {
        assertTrue(Proto.isNight(1380, 1320, 360)); assertTrue(Proto.isNight(0, 1320, 360)); assertFalse(Proto.isNight(360, 1320, 360))
        assertTrue(Proto.isNight(60, 60, 120)); assertFalse(Proto.isNight(120, 60, 120))
    }

    @Test fun badPictures() {
        assertNull(Proto.picture(ByteArray(0))); assertNull(Proto.picture(ByteArray(200)))
        assertNull(Proto.picture(ByteArray(100).also { it[0] = 'B'.code.toByte(); it[1] = 'M'.code.toByte() }))
    }
}
