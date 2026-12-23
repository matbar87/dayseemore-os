package io.github.matbar87.dayseemore

import android.annotation.SuppressLint
import android.app.PendingIntent
import android.content.Intent
import android.os.Build
import android.service.quicksettings.Tile
import android.service.quicksettings.TileService
import org.json.JSONObject

/** Kafelki w Szybkich ustawieniach: dotknięcie uruchamia, następne wstrzymuje. */
abstract class DeviceTile(private val name: Int) : TileService() {
    protected val dev get() = Device.of(this)
    private var listening = false

    /** Stan kafelka i podpis dla odczytanego stanu urządzenia. */
    protected abstract fun show(s: JSONObject): Pair<Boolean, String>

    /** Wykonuje polecenie; false = trzeba otworzyć aplikację. Działa w tle. */
    protected abstract fun toggle(s: JSONObject): Boolean

    override fun onStartListening() {
        listening = true
        dev.run({ dev.state() }, ::update)
    }

    override fun onStopListening() { listening = false }

    override fun onClick() {
        dev.run({ if (toggle(dev.state())) dev.state() else null }) { r ->
            if (r.isSuccess && r.getOrNull() == null) openApp() else update(r.map { it!! })
        }
    }

    private fun update(r: Result<JSONObject>) {
        val t = (if (listening) qsTile else null) ?: return
        val (on, text) = r.fold({ show(it) }, { false to getString(R.string.tile_offline) })
        t.state = if (on) Tile.STATE_ACTIVE else Tile.STATE_INACTIVE
        if (Build.VERSION.SDK_INT >= 29) { t.label = getString(name); t.subtitle = text } else t.label = "${getString(name)} $text"
        t.updateTile()
    }

    @SuppressLint("StartActivityAndCollapseDeprecated")
    @Suppress("DEPRECATION")
    private fun openApp() {
        val i = Intent(this, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        if (Build.VERSION.SDK_INT >= 34) startActivityAndCollapse(PendingIntent.getActivity(this, 0, i, PendingIntent.FLAG_IMMUTABLE))
        else startActivityAndCollapse(i)
    }
}

class TimerTile : DeviceTile(R.string.timer) {
    private fun timer(s: JSONObject) = s.getJSONObject("timers").getJSONObject("timer")

    override fun show(s: JSONObject) = timer(s).let {
        val going = it.getBoolean("active") && !it.getBoolean("paused")
        when {
            it.getBoolean("alarm") -> true to getString(R.string.timer_over)
            going || it.getBoolean("paused") -> going to Proto.clock(it.getLong("remaining"))
            else -> false to dev.seconds.let { s -> if (s % 60 == 0) resources.getQuantityString(R.plurals.start_minutes, s / 60, s / 60) else "${getString(R.string.start)} ${Proto.clock(s.toLong())}" }
        }
    }

    override fun toggle(s: JSONObject): Boolean {
        val t = timer(s)
        when {
            t.getBoolean("alarm") -> dev.post("/api/timer", "a" to "dismiss")
            dev.loadSettings().optString("tm_mode", "0") != "0" -> return false  // termin zmienia się w aplikacji, po pytaniu
            t.getBoolean("paused") -> dev.post("/api/timer", "a" to "start")
            t.getBoolean("active") -> dev.post("/api/timer", "a" to "pause")
            else -> dev.startTimer(dev.seconds)
        }
        return true
    }
}

class PomodoroTile : DeviceTile(R.string.pomodoro) {
    override fun show(s: JSONObject) = s.getJSONObject("pomodoro").let {
        it.getBoolean("running") to if (it.getInt("phase") == 0) getString(R.string.start) else Proto.clock(it.getLong("remaining"))
    }

    override fun toggle(s: JSONObject): Boolean {
        dev.post("/api/pomodoro", "a" to if (s.getJSONObject("pomodoro").getBoolean("running")) "pause" else "start")
        return true
    }
}
