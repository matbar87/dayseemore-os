package io.github.matbar87.dayseemore

import org.json.JSONObject
import org.junit.Assert.*
import org.junit.Assume.assumeTrue
import org.junit.Test

/** Z prawdziwym kodem firmware w emulatorze na PC: DAYSEEMORE_TEST=127.0.0.1:8580. Test zmienia ustawienia i hasło. */
class LinkTest {
    private val at = System.getenv("DAYSEEMORE_TEST").orEmpty()
    private val link = Link()
    private fun state(pass: String = "") = JSONObject(String(link.get(at, pass, "/api/state")))
    private fun post(path: String, vararg f: Pair<String, String>, pass: String = "") = link.post(at, pass, path, f.toList())
    private fun fails(kind: LinkError.Kind, f: () -> Unit) = assertEquals(kind, assertThrows(LinkError::class.java) { f() }.kind)

    @Test fun talksToFirmware() {
        assumeTrue(at.startsWith("127.0.0.1:"))
        val me = link.identify(at)!!; assertEquals(at, me.address); assertFalse(me.id.isNullOrEmpty()); assertTrue(Proto.atLeast(me.version, 0, 7)); assertNull(link.identify("127.0.0.1:1"))
        assertTrue(Proto.atLeast(state().getString("version"), 0, 7))

        val pic = Proto.picture(link.get(at, "", "/api/screen.bmp"))!!
        assertEquals(240, pic.width); assertEquals(240, pic.height); assertTrue(pic.argb.distinct().size > 5)

        post("/api/timer", "a" to "reset"); post("/api/settings", "tm_mode" to "0", "tm_dur" to "300"); post("/api/timer", "a" to "start")
        val t = state().getJSONObject("timers").getJSONObject("timer")
        assertTrue(t.getBoolean("active")); assertTrue(t.getLong("remaining") in 295..300); assertEquals(1, state().getInt("screen"))
        post("/api/timer", "a" to "pause"); assertTrue(state().getJSONObject("timers").getJSONObject("timer").getBoolean("paused"))
        post("/api/timer", "a" to "reset")

        post("/api/pomodoro", "a" to "start"); assertTrue(state().getJSONObject("pomodoro").getBoolean("running")); post("/api/pomodoro", "a" to "reset")
        post("/api/stopwatch", "a" to "start"); assertTrue(state().getJSONObject("timers").getJSONObject("stopwatch").getBoolean("running")); post("/api/stopwatch", "a" to "reset")

        post("/api/notify", "message" to Proto.fit("Zażółć gęślą jaźń ".repeat(20), 159), "from" to "telefon", "time" to "5"); post("/api/notify", "a" to "dismiss")
        fails(LinkError.Kind.REFUSED) { post("/api/notify", "from" to "nikt") }
        fails(LinkError.Kind.OLD_FIRMWARE) { post("/api/nie-ma", "a" to "b") }

        post("/api/settings", "admin" to "tajne")
        fails(LinkError.Kind.PASSWORD) { state() }; fails(LinkError.Kind.PASSWORD) { state("zle") }
        assertEquals("rozpoznanie bez hasła", me.id, link.identify(at)?.id); state("tajne")
    }
}
