package io.github.matbar87.dayseemore

import com.sun.net.httpserver.HttpServer
import org.junit.Assert.*
import org.junit.Test
import java.net.InetSocketAddress
import java.util.concurrent.ConcurrentHashMap

/** Szukanie w sieci: rozpoznawanie urządzeń i odporność na inne sprzęty z serwerem WWW. */
class SearchTest {
    private val servers = ArrayList<HttpServer>()

    private fun serve(ip: String, port: Int, vararg pages: Pair<String, String>) {
        servers += HttpServer.create(InetSocketAddress(ip, port), 0).apply {
            createContext("/") { x ->
                val body = pages.toMap()[x.requestURI.path]?.toByteArray()
                x.sendResponseHeaders(if (body == null) 404 else 200, body?.size?.toLong() ?: -1)
                if (body != null) x.responseBody.write(body)
                x.close()
            }
            start()
        }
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
        } finally { servers.forEach { it.stop(0) } }
    }
}
