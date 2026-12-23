package io.github.matbar87.dayseemore

import android.app.Activity
import android.content.Intent
import android.content.res.ColorStateList
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.text.InputFilter
import android.text.InputType
import android.view.Gravity
import android.view.View
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.widget.Button
import android.widget.EditText
import android.widget.ImageButton
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.SeekBar
import android.widget.Switch
import android.widget.TextView
import org.json.JSONObject

/** Pulpit: podgląd ekranu i to, co się uruchamia z telefonu. Dane odświeżają się tylko, gdy ekran jest widoczny. */
class MainActivity : Activity() {
    private lateinit var dev: Device
    private lateinit var look: Look
    private val ui = Handler(Looper.getMainLooper())

    private var state: JSONObject? = null
    private var stateAt = 0L
    private var visible = false
    private var polling = false
    private var pictureAt = 0L
    private var settingsAt = 0L
    private var askedPassword = false
    private var problem: Throwable? = null

    private lateinit var dot: View
    private lateinit var title: TextView
    private lateinit var note: TextView
    private lateinit var noteBox: LinearLayout
    private lateinit var preview: Preview
    private lateinit var rotate: Switch
    private lateinit var due: LinearLayout
    private lateinit var timer: Clock
    private lateinit var pomodoro: Clock
    private lateinit var stopwatch: Clock
    private lateinit var message: EditText
    private lateinit var brightness: SeekBar
    private lateinit var brightnessLabel: TextView

    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        dev = Device.of(this)
        build()
        if (saved == null && dev.id.isEmpty()) startActivity(Intent(this, DevicesActivity::class.java).putExtra(DevicesActivity.FIRST, true))
    }

    override fun onResume() {
        super.onResume()
        visible = true
        val now = Device.of(this)
        if (now !== dev) {  // na liście wybrano inne urządzenie
            dev = now
            state = null
            problem = null
            askedPassword = false
            build()
        }
        settingsAt = 0
        pictureAt = 0
        poll()
        tick()
    }

    override fun onPause() {
        visible = false
        ui.removeCallbacksAndMessages(null)
        super.onPause()
    }

    // ---------------------------------------------------------------- budowa ekranu

    /** Karta z czasem: opis, cyfry, główny przycisk i przyciski dodatkowe. */
    private inner class Clock(val root: LinearLayout, val label: TextView, val digits: TextView, val main: Button, val extra: List<View>) {
        var remaining = 0L
        var step = 0  // -1 odlicza, 1 liczy w górę, 0 stoi

        fun set(name: String, value: Long, direction: Int) {
            label.text = name
            remaining = value
            step = direction
            draw()
        }

        fun draw() {
            val s = Proto.clock(remaining + step * ((SystemClock.elapsedRealtime() - stateAt) / 1000))
            if (digits.text.toString() != s) digits.text = s
        }
    }

    private fun small(icon: Int, description: Int, click: () -> Unit): ImageButton =
        look.icon(icon, description, click).apply { layoutParams = LinearLayout.LayoutParams(look.dp(44), look.dp(44)) }

    private fun build() {
        look = Look(this, dev.settings)
        val l = look
        val page = l.column().apply { setPadding(l.dp(16), l.dp(8), l.dp(16), l.dp(24)) }

        dot = View(this).apply { background = l.round(l.muted, 4) }
        title = l.label("", 17, face = l.bold)
        page.addView(l.row().apply {
            addView(dot, LinearLayout.LayoutParams(l.dp(8), l.dp(8)).apply { leftMargin = l.dp(4); rightMargin = l.dp(10) })
            addView(title, l.grow())
            addView(l.icon(R.drawable.ic_devices, R.string.devices) { openDevices() })
            addView(l.icon(R.drawable.ic_tune, R.string.panel) {
                if (dev.id.isEmpty()) openDevices()
                else startActivity(Intent(this@MainActivity, PanelActivity::class.java).putExtra(PanelActivity.IDS, arrayOf(dev.id)))
            })
        })

        note = l.label("")
        noteBox = l.card().apply {
            visibility = View.GONE
            addView(note)
            addView(l.row().apply {
                if (dev.id.isNotEmpty()) addView(l.button(getString(R.string.retry), Look.Kind.MAIN) { settingsAt = 0; poll() }, l.wrap().apply { rightMargin = l.dp(8) })
                addView(l.button(getString(R.string.devices), if (dev.id.isEmpty()) Look.Kind.MAIN else Look.Kind.OUTLINE) { openDevices() })
            }, l.wide(12))
        }
        page.addView(noteBox, l.wide(8))

        preview = Preview(this, l, ::turn).apply { contentDescription = getString(R.string.preview) }
        page.addView(l.row().apply {
            addView(l.icon(R.drawable.ic_prev, R.string.prev_screen) { turn(-1) })
            addView(preview, l.grow().apply { gravity = Gravity.CENTER })
            addView(l.icon(R.drawable.ic_next, R.string.next_screen) { turn(1) })
        }, l.wide(8))

        rotate = l.toggle()
        rotate.setOnClickListener { save("rot" to if (rotate.isChecked) "1" else "0") }
        page.addView(l.card(false).apply { setPadding(l.dp(16), l.dp(4), l.dp(16), l.dp(4)); addView(l.toggleRow(getString(R.string.rotate), rotate), l.wide()) }, l.wide(16))

        due = l.column()
        page.addView(due, l.wide())

        fun clock(api: String, main: Button, vararg more: View): Clock {
            val name = l.label("", 14, l.muted)
            val digits = l.digits(34)
            val open = { setup(api) }
            val box = l.card().apply {
                setPadding(l.dp(16), l.dp(4), l.dp(4), l.dp(12))
                addView(l.row().apply { addView(name, l.grow()); addView(small(R.drawable.ic_tune, R.string.set_up, open)) })
                addView(l.row().apply {
                    setPadding(0, 0, l.dp(12), 0)
                    addView(digits, l.grow())
                    more.forEach { addView(it) }
                    addView(main, l.wrap(4))
                })
            }
            digits.setOnClickListener { open() }
            return Clock(box, name, digits, main, more.toList())
        }
        fun main(api: String) = l.button("", Look.Kind.MAIN) { command(api, if (state?.let { running(api, it) } == true) "pause" else "start") }
        fun reset(api: String) = small(R.drawable.ic_reset, R.string.reset) { command(api, "reset") }

        timer = clock("timer", l.button("", Look.Kind.MAIN) { timerButton() }, reset("timer"))
        timer.root.addView(l.row().apply {
            setPadding(0, 0, l.dp(12), 0)
            fun chip(text: String, about: String, click: () -> Unit) = addView(l.button(text, Look.Kind.CHIP, click).apply {
                setPadding(0, l.dp(6), 0, l.dp(6))
                contentDescription = about
            }, l.grow().apply { if (childCount > 0) leftMargin = l.dp(6) })
            for (m in PRESETS) chip("$m", resources.getQuantityString(R.plurals.start_minutes, m, m)) { startTimer(m) }
            chip(getString(R.string.other), getString(R.string.other_time)) { setup("timer", 0) }
        }, l.wide(12))
        pomodoro = clock("pomodoro", main("pomodoro"), small(R.drawable.ic_skip, R.string.skip) { command("pomodoro", "skip") }, reset("pomodoro"))
        stopwatch = clock("stopwatch", main("stopwatch"), reset("stopwatch"))
        for (c in listOf(timer, pomodoro, stopwatch)) page.addView(c.root, l.wide(12))

        message = EditText(this).apply {
            hint = getString(R.string.message_hint)
            background = null
            typeface = l.medium
            textSize = 16f
            setTextColor(l.text)
            setHintTextColor(l.muted)
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_CAP_SENTENCES or InputType.TYPE_TEXT_FLAG_AUTO_CORRECT
            imeOptions = EditorInfo.IME_ACTION_SEND
            filters = arrayOf(InputFilter.LengthFilter(159))
            setPadding(0, l.dp(8), 0, l.dp(8))
            setOnEditorActionListener { _, id, _ -> (id == EditorInfo.IME_ACTION_SEND).also { if (it) sendMessage() } }
        }
        page.addView(l.card(false).apply {
            setPadding(l.dp(16), l.dp(8), l.dp(8), l.dp(8))
            addView(message, l.grow())
            addView(l.button(getString(R.string.send), Look.Kind.MAIN) { sendMessage() })
        }, l.wide(12))

        brightnessLabel = l.label("", 15)
        brightness = SeekBar(this).apply {
            max = 100
            progressTintList = ColorStateList.valueOf(l.accent)
            thumbTintList = ColorStateList.valueOf(l.accent)
            progressBackgroundTintList = ColorStateList.valueOf(l.muted)
            setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                private var sent = 0L
                override fun onStartTrackingTouch(b: SeekBar) = Unit
                override fun onProgressChanged(b: SeekBar, v: Int, user: Boolean) {
                    showBrightness(v)
                    val now = SystemClock.elapsedRealtime()
                    if (user && now - sent > 250) {
                        sent = now
                        dev.run({ dev.post("/api/brightness", "v" to "$v") })
                    }
                }
                override fun onStopTrackingTouch(b: SeekBar) = save((if (night()) "night_brt" else "brightness") to "${b.progress}")
            })
        }
        page.addView(l.card().apply { addView(brightnessLabel); addView(brightness, l.wide(8)) }, l.wide(12))

        page.addView(l.card().apply {
            setPadding(l.dp(4), l.dp(4), l.dp(4), l.dp(4))
            notifyScreen?.let { screen -> addView(link(R.string.notifications) { startActivity(Intent(this@MainActivity, screen)) }) }
            addView(link(R.string.devices) { openDevices() })
        }, l.wide(12))

        val root = ScrollView(this).apply { isFillViewport = true }
        // Na tablecie i w poziomie treść nie rozciąga się na całą szerokość.
        val narrow = l.row().apply { gravity = Gravity.CENTER_HORIZONTAL; addView(page) }
        page.layoutParams = LinearLayout.LayoutParams(minOf(resources.displayMetrics.widthPixels, l.dp(520)), LinearLayout.LayoutParams.WRAP_CONTENT)
        root.addView(narrow)
        setContentView(root)
        l.dress(this, root)
        render()
    }

    private fun link(name: Int, click: () -> Unit) = look.button(getString(name), Look.Kind.CHIP, click).apply {
        background = look.icon(R.drawable.ic_next, name) {}.background
        gravity = Gravity.CENTER_VERTICAL or Gravity.START
        typeface = look.medium
        setCompoundDrawablesRelativeWithIntrinsicBounds(0, 0, R.drawable.ic_next, 0)
        compoundDrawableTintList = ColorStateList.valueOf(look.muted)
        layoutParams = look.wide()
    }

    // ---------------------------------------------------------------- dane

    private fun poll() {
        ui.removeCallbacks(pollLater)
        if (!visible || polling) return
        polling = true
        val now = SystemClock.elapsedRealtime()
        val withSettings = settingsAt == 0L || now - settingsAt > 60_000
        val withPicture = pictureAt == 0L || now - pictureAt >= 4000
        val asked = dev
        asked.run({
            val settings = if (withSettings) asked.loadSettings() else null
            // Podgląd bywa niedostępny (brak pamięci w urządzeniu); reszta pulpitu działa wtedy normalnie.
            Triple(asked.state(), settings, if (withPicture) runCatching { asked.picture() }.getOrNull() else null)
        }) { r ->
            polling = false
            if (isDestroyed) return@run
            if (asked !== dev) return@run poll()  // w międzyczasie wybrano inne
            r.onSuccess { (s, settings, picture) ->
                problem = null
                askedPassword = false
                state = s
                stateAt = SystemClock.elapsedRealtime()
                if (settings != null) {
                    settingsAt = stateAt
                    if (!look.sameAs(Look(this, settings))) {
                        val text = message.text
                        build()
                        message.text = text
                    }
                }
                if (withPicture) pictureAt = stateAt
                if (picture != null) preview.show(picture)
            }.onFailure {
                problem = it
                state = null
                if ((it as? LinkError)?.kind == LinkError.Kind.PASSWORD && !askedPassword && visible) {
                    askedPassword = true
                    look.askPassword(this, asked) { settingsAt = 0; poll() }
                }
            }
            render()
            if (visible) ui.postDelayed(pollLater, if (r.isSuccess) 1500 else 5000)
        }
    }

    private val pollLater = Runnable { poll() }

    private fun tick() {
        if (state != null) { timer.draw(); pomodoro.draw(); stopwatch.draw() }
        ui.postDelayed(ticker, 250)
    }

    private val ticker = Runnable { tick() }

    private fun running(api: String, s: JSONObject) =
        if (api == "pomodoro") s.getJSONObject("pomodoro").getBoolean("running")
        else s.getJSONObject("timers").getJSONObject(api).getBoolean("running")

    private fun night(): Boolean {
        val t = state?.optString("time").orEmpty()  // "2026-12-22 23:53:45"
        val minute = if (t.length >= 16) (t.substring(11, 13).toIntOrNull() ?: return false) * 60 + (t.substring(14, 16).toIntOrNull() ?: 0) else return false
        val set = dev.settings
        return set.optString("night_en") == "1" && Proto.isNight(minute, set.optInt("night_from"), set.optInt("night_to"))
    }

    private fun showBrightness(v: Int) {
        brightnessLabel.text = getString(if (night()) R.string.brightness_night else R.string.brightness, v)
    }

    private fun render() {
        val s = state
        val set = dev.settings
        title.text = dev.name
        dot.background = look.round(if (s != null) look.accent else look.muted, 4)
        dot.contentDescription = getString(if (s != null) R.string.connected else R.string.not_connected)
        noteBox.visibility = if (problem == null) View.GONE else View.VISIBLE
        note.text = problem?.explain(this)
        val on = s != null
        preview.alpha = if (on) 1f else .4f
        for (v in listOf(rotate, brightness, timer.root, pomodoro.root, stopwatch.root)) enable(v, on)
        rotate.isChecked = set.optString("rot") == "1"
        due.removeAllViews()
        if (s == null) {
            timer.set(getString(R.string.timer), dev.seconds.toLong(), 0); timer.main.setText(R.string.start); timer.extra[0].visibility = View.GONE
            pomodoro.set(getString(R.string.pomodoro), 1500, 0); pomodoro.main.setText(R.string.start); pomodoro.extra.forEach { it.visibility = View.GONE }
            stopwatch.set(getString(R.string.stopwatch), 0, 0); stopwatch.main.setText(R.string.start); stopwatch.extra[0].visibility = View.GONE
            showBrightness(brightness.progress)
            return
        }

        val items = s.getJSONObject("reminders").getJSONArray("items")
        for (i in 0 until items.length()) {
            val r = items.getJSONObject(i)
            if (r.optLong("due") == 0L) continue
            val n = r.getInt("i")
            due.addView(look.card(false).apply {
                addView(look.label(set.optString("rm${n}_name"), face = look.bold), look.grow())
                addView(look.button(getString(R.string.done), Look.Kind.ALERT) { act { dev.post("/api/reminder", "i" to "$n") } }, look.wrap(8))
            }, look.wide(12))
        }

        val t = s.getJSONObject("timers").getJSONObject("timer")
        val planned = set.optString("tm_mode", "0") != "0"
        val alarm = t.getBoolean("alarm")
        val going = t.getBoolean("active")
        val paused = t.getBoolean("paused")
        fun name(key: String, default: Int) = set.optString(key).ifEmpty { getString(default) }
        timer.set(name("tm_name", R.string.timer) + when { alarm -> " · " + getString(R.string.timer_over); planned -> " · " + t.optString("status"); else -> "" },
            t.getLong("remaining"), if (going && !paused && !alarm) -1 else 0)
        timer.main.setText(when { alarm -> R.string.dismiss; going && !paused -> R.string.pause; paused -> R.string.resume; else -> R.string.start })
        timer.main.visibility = if (planned && !alarm) View.GONE else View.VISIBLE
        timer.extra[0].visibility = if (!planned && !alarm && (going || paused)) View.VISIBLE else View.GONE

        val p = s.getJSONObject("pomodoro")
        val phase = p.getInt("phase")
        val goes = p.getBoolean("running")
        val goal = p.optInt("goal")
        pomodoro.set(getString(R.string.pomodoro) + when (phase) { 0 -> ""; 1 -> " · " + getString(R.string.pomodoro_work); else -> " · " + getString(R.string.pomodoro_break) } +
            if (goal > 0) " · ${p.optInt("done")}/$goal" else "", p.getLong("remaining"), if (goes) -1 else 0)
        pomodoro.main.setText(if (goes) R.string.pause else if (phase != 0) R.string.resume else R.string.start)
        pomodoro.extra.forEach { it.visibility = if (phase != 0) View.VISIBLE else View.GONE }

        val w = s.getJSONObject("timers").getJSONObject("stopwatch")
        val manual = set.optString("sw_mode", "0") == "0"
        val counts = w.getBoolean("running")
        stopwatch.set(name("sw_name", R.string.stopwatch) + if (manual) "" else " · " + w.optString("status"), w.getLong("elapsed"), if (counts) 1 else if (w.optBoolean("waiting")) -1 else 0)
        stopwatch.main.setText(if (counts) R.string.pause else if (w.getBoolean("paused")) R.string.resume else R.string.start)
        stopwatch.main.visibility = if (manual) View.VISIBLE else View.GONE
        stopwatch.extra[0].visibility = if (manual && (counts || w.getBoolean("paused"))) View.VISIBLE else View.GONE

        if (!brightness.isPressed) brightness.progress = s.getInt("brightness_now")
        showBrightness(brightness.progress)
    }

    private fun enable(v: View, on: Boolean) {
        v.isEnabled = on
        v.alpha = if (on) 1f else .5f
        if (v is LinearLayout) children(v) { it.isEnabled = on }
    }

    private fun children(g: LinearLayout, f: (View) -> Unit) {
        for (i in 0 until g.childCount) g.getChildAt(i).let { f(it); if (it is LinearLayout) children(it, f) }
    }

    // ---------------------------------------------------------------- polecenia

    private fun act(done: () -> Unit = {}, work: () -> Unit) = dev.run(work) { r ->
        if (isDestroyed) return@run
        r.onSuccess { done() }.onFailure { problem = it; render() }
        pictureAt = 0
        poll()
    }

    private fun command(api: String, a: String) = act { dev.post("/api/$api", "a" to a) }

    private fun save(vararg fields: Pair<String, String>) = act { dev.save(fields.toList()); dev.loadSettings() }

    private fun setup(what: String, mode: Int? = null) {
        if (state == null) return
        startActivity(Intent(this, SetupActivity::class.java).putExtra(SetupActivity.WHAT, what).apply { if (mode != null) putExtra(SetupActivity.MODE, mode) })
    }

    private fun openDevices() = startActivity(Intent(this, DevicesActivity::class.java))

    private fun timerButton() {
        val t = state?.getJSONObject("timers")?.getJSONObject("timer") ?: return
        when {
            t.getBoolean("alarm") -> command("timer", "dismiss")
            t.getBoolean("active") && !t.getBoolean("paused") -> command("timer", "pause")
            else -> command("timer", "start")
        }
    }

    private fun startTimer(minutes: Int) {
        val work = { dev.startTimer(minutes * 60); dev.loadSettings() }
        var term = false  // termin mógł zostać przed chwilą ustawiony w panelu: bez pytania go nie kasujemy
        act({
            if (term) look.dialog(this).setMessage(R.string.timer_switch).setNegativeButton(R.string.cancel, null)
                .setPositiveButton(R.string.switch_mode) { _, _ -> act { work() } }.show()
        }) {
            term = dev.loadSettings().optString("tm_mode", "0") != "0"
            if (!term) work()
        }
    }

    private fun turn(step: Int) {
        val s = state ?: return
        val set = dev.settings
        val next = Proto.neighbour(Proto.order(set.optString("scr_order")), s.getInt("screen"), step) { set.optString("s${it}_en", "1") == "1" }
        s.put("screen", next)
        act { dev.post("/api/screen", "id" to "$next") }
    }

    private fun sendMessage() {
        val text = message.text.toString().trim()
        if (text.isEmpty()) return
        getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(message.windowToken, 0)
        act({ if (message.text.toString().trim() == text) message.text.clear() }) { dev.message(text) }
    }

    companion object {
        val PRESETS = listOf(5, 10, 15, 25, 45)
    }
}
