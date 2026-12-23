package io.github.matbar87.dayseemore

import org.junit.Assert.*
import org.junit.Test
import java.io.IOException
import java.net.InetAddress
import java.net.ServerSocket
import java.util.concurrent.ConcurrentHashMap

/** Szukanie w sieci: rozpoznawanie urządzeń i odporność na inne sprzęty z serwerem WWW. */
class SearchTest {
    private val servers = ArrayList<ServerSocket>()

    /** Najprostszy serwer WWW: podane strony, reszta 404. */
    private fun serve(ip: String, port: Int, vararg pages: Pair<String, String>) {
        val s = ServerSocket(port, 10, InetAddress.getByName(ip)).also { servers += it }
        Thread {
            while (!s.isClosed) try {
                s.accept().use { c ->
                    val r = c.getInputStream().bufferedReader()
                    val path = r.readLine()?.split(' ')?.get(1) ?: return@use  // samo sprawdzenie, czy port jest otwarty
                    while (!r.readLine().isNullOrEmpty()) { /* nagłówki */ }
                    val body = pages.toMap()[path]?.toByteArray()
                    val head = "HTTP/1.1 ${if (body == null) "404 No" else "200 OK"}\r\nContent-Length: ${body?.size ?: 0}\r\nConnection: close\r\n\r\n"
                    c.getOutputStream().write(head.toByteArray() + (body ?: ByteArray(0)))
                }
            } catch (e: IOException) { /* klient się rozłączył albo koniec testu */ }
        }.apply { isDaemon = true }.start()
    }

    private fun ours(id: String, fw: String = "Dayseemore OS", v: String = "0.7.0") = "/api/info" to """{"fw":"$fw","version":"$v","chip_id":"$id"}"""

    @Test fun findsOnlyGeekMagic() {
        val port = 18080
        try {
            serve("127.0.0.11", port, ours("aaa111"))
            serve("127.0.0.12", port, ours("bbb222", "GeekMagic-Custom", "0.5.0"))
            serve("127.0.0.13", port, "/v.json" to """{"m": "SmallTV-Ultra","v":"Ultra-V9.0.50"}""")
            serve("127.0.0.14", port, "/api/info" to """{"fw":"inne","chip_id":"x"}""", "/v.json" to "<html>")  // np. router
            serve("127.0.0.15", port, "/api/info" to "x".repeat(100_000))
            val found = ConcurrentHashMap<String, Found>()
            val start = System.currentTimeMillis()
            Search.scan(null, Proto.neighbours("127.0.0.1", 24), port) { found[it.address] = it }
            assertTrue("czas szukania", System.currentTimeMillis() - start < 15_000)
            assertEquals(setOf("127.0.0.11:$port", "127.0.0.12:$port", "127.0.0.13:$port"), found.keys)
            assertEquals("aaa111", found["127.0.0.11:$port"]!!.id); assertEquals("0.5.0", found["127.0.0.12:$port"]!!.version)
            assertNull("oryginalny firmware nie ma id", found["127.0.0.13:$port"]!!.id)
        } finally { servers.forEach { it.close() } }
    }
}
