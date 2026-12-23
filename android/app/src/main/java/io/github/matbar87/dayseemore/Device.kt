package io.github.matbar87.dayseemore

import android.content.Context
import android.net.Network
import android.os.Handler
import android.os.Looper
import org.json.JSONObject
import java.io.IOException
import java.net.HttpURLConnection
import java.util.concurrent.Executors
import java.util.concurrent.ThreadPoolExecutor
import java.util.concurrent.TimeUnit

/**
 * Jedno urządzenie, rozpoznawane po numerze układu (adres i nazwa mogą się zmienić). Metody sieciowe wywołuj w [run].
 * Puste [id] oznacza, że nie wybrano jeszcze żadnego urządzenia.
 */
class Device(private val app: Context, val id: String) {
    private val prefs = app.getSharedPreferences("device_$id", Context.MODE_PRIVATE)
    private val main = Handler(Looper.getMainLooper())

    // Urządzenie obsługuje jedno zapytanie naraz. Wątek znika po chwili bezczynności.
    private val io = (Executors.newFixedThreadPool(1) as ThreadPoolExecutor).apply {
        setKeepAliveTime(20, TimeUnit.SECONDS)
        allowCoreThreadTimeOut(true)
    }

    /** Nazwa ustawiona w urządzeniu (hostname). */
    val name: String get() = settings.optString("hostname").ifEmpty { if (id.isEmpty()) app.getString(R.string.app_name) else "geekmagic" }
    var password: String
        get() = prefs.getString("password", "")!!
        set(v) = prefs.edit().putString("password", v).apply()

    /** Ostatni adres, pod którym było urządzenie. */
    val ip: String get() = prefs.getString("ip", "")!!
    val version: String get() = prefs.getString("version", "")!!

    /** Czas ostatnio uruchomionego minutnika w sekundach (dla kafelka i skrótu). */
    var seconds: Int
        get() = prefs.getInt("seconds", prefs.getInt("minutes", 10) * 60)
        private set(v) = prefs.edit().putInt("seconds", v).apply()

    /** Ostatnio pobrane ustawienia: kolory motywu i nazwy są potrzebne, zanim urządzenie odpowie. */
    var settings: JSONObject
        get() = try { JSONObject(prefs.getString("settings", null) ?: "{}") } catch (e: org.json.JSONException) { JSONObject() }
        private set(v) {
            val keep = JSONObject()
            for (k in v.keys()) if (KEEP.matches(k)) keep.put(k, v.get(k))
            prefs.edit().putString("settings", keep.toString()).apply()
        }

    /** Praca w tle, wynik na wątku głównym. */
    fun <T> run(work: () -> T, done: (Result<T>) -> Unit = {}) {
        io.execute {
            val r = runCatching(work)
            main.post { done(r) }
        }
    }

    // ---------------------------------------------------------------- sieć

    /** Sieć i adres, dla których sprawdzono, że odpowiada właśnie to urządzenie. */
    @Volatile private var checked: String? = null

    private fun key(net: Network?, address: String) = "${net?.networkHandle}|$address"

    /** Zapamiętuje adres, pod którym to urządzenie zostało właśnie rozpoznane. */
    fun seen(net: Network?, f: Found) {
        prefs.edit().putString("ip", f.address).putString("version", f.version).apply()
        checked = key(net, f.address)
    }

    /** Adres urządzenia w tej sieci; szuka po nazwie, gdy pod ostatnim adresem go nie ma. */
    private fun locate(net: Network?): String {
        if (id.isEmpty()) throw LinkError(LinkError.Kind.NONE)
        val last = ip
        if (last.isNotEmpty() && checked == key(net, last)) return last
        val link = link(net)
        val found = sequence {
            if (last.isNotEmpty()) yield(last)
            yieldAll(Search.resolve(net, "$name.local"))
        }.mapNotNull { link.identify(it) }.firstOrNull { it.id == id }
        if (found == null) {
            checked = null
            throw LinkError(if (net == null) LinkError.Kind.NO_WIFI else LinkError.Kind.NOT_FOUND)
        }
        seen(net, found)
        return found.address
    }

    private fun <T> request(net: Network? = Search.homeNetwork(app), f: (Link, String) -> T): T {
        val address = locate(net)
        return try {
            f(link(net), address)
        } catch (e: LinkError) {
            throw e
        } catch (e: IOException) {
            // Mogło dostać od routera nowy adres: wtedy pod starym nikt nie wykonał polecenia i wolno je powtórzyć.
            // Ten sam adres to zwykła przerwa w łączności, a polecenie mogło już dotrzeć.
            checked = null
            val now = locate(net)
            if (now == address) throw LinkError(LinkError.Kind.NOT_FOUND)
            f(link(net), now)
        }
    }

    private fun get(path: String) = request { l, a -> l.get(a, password, path) }

    fun post(path: String, vararg fields: Pair<String, String>) {
        request { l, a -> l.post(a, password, path, fields.toList()) }
    }

    // ---------------------------------------------------------------- polecenia

    fun find(): String = request { _, a -> a }

    fun state(): JSONObject = JSONObject(String(get("/api/state"))).also {
        if (!Proto.atLeast(it.optString("version"), 0, 7)) throw LinkError(LinkError.Kind.OLD_FIRMWARE)
    }

    fun loadSettings(): JSONObject = JSONObject(String(get("/api/settings"))).also {
        if (it.has("mods")) it.put("slots", Proto.slots(String(get("/api/modules"))))
        settings = it
    }

    /** Czy ekran jest zainstalowany i włączony. */
    fun shows(screen: Int): Boolean {
        val s = settings
        return s.optString("s${screen}_en", "1") == "1" && Proto.installed(
            screen, s.optString("mods").toIntOrNull(), s.optString("mail_en") == "1", s.optString("tasks_en") == "1", s.optInt("slots")
        )
    }

    /** Zapis ustawień. Po zmianie hasła do panelu aplikacja od razu używa nowego. */
    fun save(fields: List<Pair<String, String>>) {
        post("/api/settings", *fields.toTypedArray())
        passwordChanged(fields)
    }

    fun passwordChanged(fields: List<Pair<String, String>>) {
        fields.firstOrNull { it.first == "admin" && it.second.isNotEmpty() }?.let { password = it.second }
    }

    fun picture(): Proto.Picture? = Proto.picture(get("/api/screen.bmp"))

    /** Uruchamia odliczanie od nowa. Minutnik w trybie terminu przełącza na zwykłe odliczanie. */
    fun startTimer(sec: Int, fields: List<Pair<String, String>> = listOf("tm_mode" to "0", "tm_dur" to "$sec")) {
        post("/api/timer", "a" to "reset")
        save(fields)
        post("/api/timer", "a" to "start")
        seconds = sec
    }

    private fun notice(title: String, text: String, from: String, seconds: Int) = listOf(
        "title" to Proto.fit(title, 39), "message" to Proto.fit(text, 159), "from" to Proto.fit(from, 27), "time" to "$seconds")

    fun message(text: String, seconds: Int = 30) = post("/api/notify", *notice("", text, "", seconds).toTypedArray())

    /** Powiadomienie z telefonu: wyłącznie przez Wi-Fi i dopiero po sprawdzeniu, że w tej sieci jest nasze urządzenie. */
    fun forward(title: String, text: String, from: String, seconds: Int) {
        val net = Search.homeNetwork(app) ?: return
        request(net) { l, a -> l.post(a, password, "/api/notify", notice(title, text, from, seconds)) }
    }

    companion object {
        private val KEEP = Regex("c_.*|rm\\d_name|s\\d+_en|scr_order|mods|slots|mail_en|tasks_en|rot|brightness|night_(en|from|to|brt)|[ts][mw]_(mode|name)|hostname")

        fun link(net: Network?) = Link { url -> (net?.openConnection(url) ?: url.openConnection()) as HttpURLConnection }

        /** Urządzenie wybrane na pulpicie. */
        fun of(c: Context): Device = Devices.of(c).current
    }
}

/** Komunikat dla użytkownika. */
fun Throwable.explain(c: Context): String = when ((this as? LinkError)?.kind) {
    LinkError.Kind.NONE -> c.getString(R.string.err_none)
    LinkError.Kind.NO_WIFI -> c.getString(R.string.err_no_wifi)
    LinkError.Kind.PASSWORD -> c.getString(R.string.err_password)
    LinkError.Kind.OLD_FIRMWARE -> c.getString(R.string.err_old)
    LinkError.Kind.REFUSED -> c.getString(R.string.err_refused, message)
    LinkError.Kind.NOT_FOUND, null -> c.getString(R.string.err_not_found)
}
