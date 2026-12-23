package io.github.matbar87.dayseemore

import java.net.URLDecoder
import java.net.URLEncoder
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.time.LocalDateTime
import java.time.format.DateTimeFormatter
import java.time.format.DateTimeParseException
import java.time.temporal.ChronoUnit
import org.json.JSONArray

/** Formaty używane przez urządzenie. Bez zależności od Androida, żeby dało się je testować na komputerze. */
object Proto {
    /** Pytanie mDNS o adres IPv4 nazwy, np. "geekmagic.local". */
    fun mdnsQuery(host: String): ByteArray {
        val out = ArrayList<Byte>()
        for (b in intArrayOf(0x44, 0x53, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0)) out.add(b.toByte())
        for (label in host.trim('.').split('.')) {
            val b = label.toByteArray()
            require(b.size in 1..63)
            out.add(b.size.toByte())
            b.forEach(out::add)
        }
        for (b in intArrayOf(0, 0, 1, 0, 1)) out.add(b.toByte())  // koniec nazwy, typ A, klasa IN
        return out.toByteArray()
    }

    /** Adres IPv4 z odpowiedzi mDNS dla podanej nazwy albo null. */
    fun mdnsAddress(p: ByteArray, n: Int, host: String): String? {
        fun u16(i: Int) = if (i + 1 < n) (p[i].toInt() and 255 shl 8) or (p[i + 1].toInt() and 255) else 0
        if (n < 12 || p[2].toInt() and 0x80 == 0) return null
        var pos = 12

        // Czyta nazwę od pos i przesuwa pos za nią; null = uszkodzony pakiet.
        fun name(): String? {
            val sb = StringBuilder()
            var i = pos
            var end = -1
            for (hop in 0 until 64) {
                if (i >= n) return null
                val c = p[i].toInt() and 255
                if (c >= 0xC0) {
                    if (i + 1 >= n) return null
                    if (end < 0) end = i + 2
                    i = u16(i) and 0x3FFF
                } else if (c == 0) {
                    pos = if (end < 0) i + 1 else end
                    return sb.toString()
                } else {
                    if (c > 63 || i + 1 + c > n) return null
                    if (sb.isNotEmpty()) sb.append('.')
                    sb.append(String(p, i + 1, c))
                    i += 1 + c
                }
            }
            return null
        }

        repeat(u16(4)) { name() ?: return null; pos += 4 }
        repeat(u16(6)) {
            val who = name() ?: return null
            val type = u16(pos)
            val len = u16(pos + 8)
            val at = pos + 10
            if (at + len > n) return null
            if (type == 1 && len == 4 && who.equals(host.trim('.'), true))
                return (0..3).joinToString(".") { (p[at + it].toInt() and 255).toString() }
            pos = at + len
        }
        return null
    }

    class Picture(val width: Int, val height: Int, val argb: IntArray)

    /** /api/screen.bmp: 16 bitów na piksel (5-6-5), wiersze od góry. */
    fun picture(b: ByteArray): Picture? {
        if (b.size < 66 || b[0] != 'B'.code.toByte() || b[1] != 'M'.code.toByte()) return null
        val h = ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN)
        val at = h.getInt(10)
        val w = h.getInt(18)
        val rows = -h.getInt(22)
        if (h.getShort(28).toInt() != 16 || w !in 1..1024 || rows !in 1..1024 || at < 54 || b.size < at + w * rows * 2) return null
        val out = IntArray(w * rows) {
            val v = h.getShort(at + it * 2).toInt() and 0xFFFF
            val r = v shr 11
            val g = v shr 5 and 63
            val c = v and 31
            0xFF shl 24 or ((r shl 3 or (r shr 2)) shl 16) or ((g shl 2 or (g shr 4)) shl 8) or (c shl 3 or (c shr 2))
        }
        return Picture(w, rows, out)
    }

    fun form(fields: List<Pair<String, String>>) =
        fields.joinToString("&") { (k, v) -> URLEncoder.encode(k, "UTF-8") + "=" + URLEncoder.encode(v, "UTF-8") }

    /** Odwrotność [form]: pola wysłane przez panel. */
    fun fields(form: String): List<Pair<String, String>> = form.split('&').filter { it.isNotEmpty() }.map {
        URLDecoder.decode(it.substringBefore('='), "UTF-8") to URLDecoder.decode(it.substringAfter('=', ""), "UTF-8")
    }

    /**
     * Adresy do sprawdzenia przy szukaniu urządzeń: reszta sieci lokalnej, w której jest telefon.
     * W sieci większej niż 1022 adresy tylko najbliższe 254.
     */
    fun neighbours(own: String, prefix: Int): List<String> {
        val b = own.split('.').mapNotNull { it.toIntOrNull()?.takeIf { v -> v in 0..255 } }
        if (b.size != 4 || prefix !in 1..30) return emptyList()
        val me = b.fold(0L) { n, v -> n shl 8 or v.toLong() }
        val size = 1L shl (32 - if (prefix < 22) 24 else prefix)
        val net = me / size * size
        return (net + 1 until net + size - 1).filter { it != me }.map { n -> (3 downTo 0).joinToString(".") { (n shr (it * 8) and 255).toString() } }
    }

    fun clock(seconds: Long): String {
        val s = seconds.coerceAtLeast(0)
        val ms = "%02d:%02d".format(s / 60 % 60, s % 60)
        return if (s >= 3600) "${s / 3600}:$ms" else ms
    }

    /** Zapis terminu w ustawieniach urządzenia, np. "2026-12-17T08:00". */
    val AT: DateTimeFormatter = DateTimeFormatter.ofPattern("uuuu-MM-dd'T'HH:mm")

    /** Powtarzanie codziennie (1) i w dni robocze (2): liczy się tylko godzina. */
    fun hourOnly(repeat: Int) = repeat == 1 || repeat == 2

    /**
     * Termin do pokazania w oknie ustawień, tak jak w panelu: jednorazowy miniony zamienia się na najbliższą pełną
     * godzinę. Stoper ([past]) liczy od przeszłości, więc zmienia się tylko nieustawiony (fabryczny).
     */
    fun term(at: String, repeat: Int, past: Boolean, now: LocalDateTime): LocalDateTime {
        val t = try { LocalDateTime.parse(at, AT) } catch (e: DateTimeParseException) { null }
        val minute = now.truncatedTo(ChronoUnit.MINUTES)
        if (past) return if (t == null || at == "2026-01-01T08:00") minute else t
        return if (t == null || repeat == 0 && !t.isAfter(now)) minute.truncatedTo(ChronoUnit.HOURS).plusHours(1) else t
    }

    /** Pierwszy dzień dla [hourOnly]: minutnik rusza od dziś, a stoper ma już mieć poprzedni termin, od którego liczy. */
    fun firstDay(t: LocalDateTime, past: Boolean, now: LocalDateTime): LocalDateTime =
        now.toLocalDate().minusDays(if (past) 7 else 0).atTime(t.toLocalTime())

    /** Następna wartość przycisku − albo +: co [step], z dorównaniem do jego wielokrotności. */
    fun step(v: Int, up: Boolean, step: Int) = if (up) (Math.floorDiv(v, step) + 1) * step else Math.floorDiv(v - 1, step) * step

    const val SCREENS = 24
    /** Ekrany od tego numeru to moduły ze Store. */
    private const val STORE = 16
    /** Bit ustawienia „mods” potrzebny wbudowanemu ekranowi. */
    private val NEEDS = mapOf(3 to 1, 5 to 1, 6 to 2, 9 to 8, 11 to 4, 12 to 16, 13 to 32)

    /** Czy ekran jest zainstalowany. [mods] = null: firmware sprzed modułów, ma 16 ekranów. [slots]: zajęte miejsca modułów, bit na każde. */
    fun installed(id: Int, mods: Int?, mail: Boolean, tasks: Boolean, slots: Int): Boolean = when {
        id >= STORE -> mods != null && slots shr (id - STORE) and 1 == 1
        mods == null -> true
        id == 7 -> mail
        id == 10 -> tasks
        else -> NEEDS[id]?.let { mods and it != 0 } ?: true
    }

    /** /api/modules: osiem miejsc, wolne to null. */
    fun slots(json: String): Int = JSONArray(json).let { a -> (0 until a.length()).sumOf { if (a.isNull(it)) 0 else 1 shl it } }

    /** Kolejność ekranów z ustawienia scr_order; brakujące na końcu, jak w firmware. */
    fun order(setting: String): List<Int> {
        val given = Regex("\\d+").findAll(setting).mapNotNull { it.value.toIntOrNull() }.filter { it < SCREENS }.distinct().toList()
        return given + (0 until SCREENS).filter { it !in given }
    }

    /** Następny (step = 1) albo poprzedni (-1) ekran spełniający warunek; bez takiego: ten sam. */
    fun neighbour(order: List<Int>, current: Int, step: Int, usable: (Int) -> Boolean): Int {
        val from = order.indexOf(current).coerceAtLeast(0)
        for (i in 1 until order.size) {
            val id = order[Math.floorMod(from + i * step, order.size)]
            if (usable(id)) return id
        }
        return current
    }

    /** Skraca tekst do limitu bajtów UTF-8, jaki przyjmuje urządzenie, bez przecinania znaku. */
    fun fit(text: String, bytes: Int): String {
        val t = text.replace(Regex("\\s+"), " ").trim()
        if (t.toByteArray().size <= bytes) return t
        val sb = StringBuilder()
        var used = 3  // miejsce na wielokropek
        var i = 0
        while (i < t.length) {
            val c = t.codePointAt(i)
            val s = String(Character.toChars(c))
            used += s.toByteArray().size
            if (used > bytes) break
            sb.append(s)
            i += s.length
        }
        return sb.trimEnd().toString() + "…"
    }

    // 4-8 cyfr, także z odstępami lub myślnikami w środku; bez dat, godzin i numerów telefonów
    private val CODE = Regex("(?<![\\d.,:/])(?<!\\d[ -])(?!\\d{4}-\\d\\d-\\d\\d)\\d(?:[ -]?\\d){3,7}(?![ -]?\\d|[.,:/]\\d)")
    private val CODE_WORDS = Regex(
        "\\b(?:kod|hasł|code|passcode|password|verif|weryfikac|autoryzac|uwierzytelni|token|(?:otp|pin|2fa)\\b)",
        RegexOption.IGNORE_CASE
    )

    /** Czy tekst wygląda na jednorazowy kod (logowanie, bank). Takich powiadomień nie wysyłamy na ekran. */
    fun looksLikeCode(text: String) = CODE_WORDS.containsMatchIn(text) && CODE.containsMatchIn(text)

    /** Czy o tej minucie doby działa jasność nocna; zakres może przechodzić przez północ. */
    fun isNight(minute: Int, from: Int, to: Int) = if (from <= to) minute in from until to else minute >= from || minute < to

    /** Wersja firmware co najmniej taka jak podana, np. atLeast("0.7.0", 0, 7). */
    fun atLeast(version: String, major: Int, minor: Int): Boolean {
        val v = version.split('.', '-').mapNotNull { it.toIntOrNull() }
        val a = v.getOrElse(0) { 0 }
        return a > major || a == major && v.getOrElse(1) { 0 } >= minor
    }

    /** Kolor tekstu czytelny na podanym tle: ciemny albo biały. */
    fun onColor(rgb: Int): Int {
        val y = 0.299 * (rgb shr 16 and 255) + 0.587 * (rgb shr 8 and 255) + 0.114 * (rgb and 255)
        return if (y > 140) 0xFF0B1220.toInt() else 0xFFFFFFFF.toInt()
    }
}
