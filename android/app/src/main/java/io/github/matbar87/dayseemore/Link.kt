package io.github.matbar87.dayseemore

import org.json.JSONObject
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.util.Base64

/** Błąd, który da się wytłumaczyć użytkownikowi. */
class LinkError(val kind: Kind, detail: String = "") : IOException(detail) {
    enum class Kind { NONE, NO_WIFI, NOT_FOUND, PASSWORD, OLD_FIRMWARE, REFUSED }
}

/** Znalezione urządzenie. `id` = numer układu; null = oryginalny firmware GeekMagic, którym aplikacja nie steruje. */
class Found(val address: String, val id: String?, val version: String)

/** Rozmowa z urządzeniem przez HTTP. `open` pozwala wybrać sieć (Wi-Fi), którą ma iść połączenie. */
class Link(private val open: (URL) -> HttpURLConnection = { it.openConnection() as HttpURLConnection }) {
    /**
     * Co odpowiada pod adresem: nasze urządzenie, GeekMagic z oryginalnym firmware albo nic znajomego (null).
     * Pytanie nie zawiera hasła ani żadnych danych, więc wolno je zadać także w obcej sieci.
     */
    fun identify(address: String): Found? {
        ask(address, "/api/info")?.let { j ->
            val id = j.optString("chip_id")
            if (id.isNotEmpty() && j.optString("fw") in OURS) return Found(address, id, j.optString("version"))
        }
        ask(address, "/v.json")?.let { j ->
            if (j.optString("m").startsWith("SmallTV")) return Found(address, null, j.optString("v"))
        }
        return null
    }

    private fun ask(address: String, path: String): JSONObject? = try {
        val c = connect(address, path, 1500)
        try {
            if (c.responseCode == 200) JSONObject(String(c.inputStream.use { it.readNBytesCompat(8192) })) else null
        } finally {
            c.disconnect()
        }
    } catch (e: IOException) {
        null
    } catch (e: org.json.JSONException) {
        null
    }

    /** Początek odpowiedzi: pod przypadkowym adresem w sieci może być cokolwiek, także niekończący się strumień. */
    private fun java.io.InputStream.readNBytesCompat(max: Int): ByteArray {
        val b = ByteArray(max)
        var n = 0
        while (n < max) { val r = read(b, n, max - n); if (r < 0) break; n += r }
        return b.copyOf(n)
    }

    fun get(address: String, password: String, path: String): ByteArray = call(address, password, path, null)

    fun post(address: String, password: String, path: String, fields: List<Pair<String, String>>): ByteArray =
        call(address, password, path, Proto.form(fields).toByteArray())

    private fun connect(address: String, path: String, timeout: Int) = open(URL("http://$address$path")).apply {
        connectTimeout = timeout
        readTimeout = timeout * 3
        instanceFollowRedirects = false
        useCaches = false
        // Urządzenie obsługuje jedno połączenie naraz: nie trzymamy go otwartego.
        setRequestProperty("Connection", "close")
    }

    private fun call(address: String, password: String, path: String, body: ByteArray?): ByteArray {
        val c = connect(address, path, 2500)
        try {
            if (password.isNotEmpty())
                c.setRequestProperty("Authorization", "Basic " + Base64.getEncoder().encodeToString("admin:$password".toByteArray()))
            if (body != null) {
                c.requestMethod = "POST"
                c.doOutput = true
                c.setRequestProperty("Content-Type", "application/x-www-form-urlencoded")
                c.outputStream.use { it.write(body) }
            }
            val code = c.responseCode
            if (code == 200) return c.inputStream.use { it.readBytes() }
            val text = c.errorStream?.use { String(it.readBytes()) }.orEmpty()
            throw when (code) {
                401 -> LinkError(LinkError.Kind.PASSWORD)
                302, 404 -> LinkError(LinkError.Kind.OLD_FIRMWARE)  // nieznany adres API: przekierowanie na panel
                else -> LinkError(LinkError.Kind.REFUSED, errorText(text).ifEmpty { "HTTP $code" })
            }
        } finally {
            c.disconnect()
        }
    }

    private fun errorText(body: String) = try {
        JSONObject(body).optString("error")
    } catch (e: org.json.JSONException) {
        body.take(120)
    }

    private companion object { val OURS = setOf("Dayseemore OS", "GeekMagic-Custom") }  // drugi: wersje do 0.5
}
