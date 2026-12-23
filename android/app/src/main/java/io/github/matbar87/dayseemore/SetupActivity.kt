package io.github.matbar87.dayseemore

import android.app.Activity
import android.app.DatePickerDialog
import android.app.TimePickerDialog
import android.os.Build
import android.os.Bundle
import android.text.InputFilter
import android.text.InputType
import android.text.format.DateFormat
import android.view.ContextThemeWrapper
import android.view.Gravity
import android.view.View
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.NumberPicker
import android.widget.ScrollView
import android.widget.TextView
import org.json.JSONObject
import java.time.LocalDateTime
import java.time.format.DateTimeFormatter
import java.time.format.FormatStyle

/** Ustawienia minutnika, stopera albo Pomodoro: te same pola co w panelu, ale pod jednym dotknięciem na pulpicie. */
class SetupActivity : Activity() {
    private lateinit var look: Look
    private lateinit var dev: Device
    private lateinit var body: LinearLayout
    private lateinit var bar: LinearLayout
    private lateinit var note: TextView
    private var busy = false

    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        dev = Device.of(this)
        look = Look(this, dev.settings)
        val l = look
        note = l.label("", 14, l.muted)
        body = l.column()
        bar = l.row().apply { setPadding(l.dp(16), l.dp(8), l.dp(16), l.dp(12)) }
        val page = l.column().apply {
            setPadding(l.dp(16), l.dp(8), l.dp(16), l.dp(16))
            addView(l.row().apply {
                addView(l.icon(R.drawable.ic_prev, R.string.back) { finish() })
                addView(l.label(getString(title()), 18, face = l.bold), l.grow())
            })
            addView(note, l.wide(8).apply { leftMargin = l.dp(4); rightMargin = l.dp(4) })
            addView(body, l.wide())
        }
        val root = l.column().apply {
            addView(ScrollView(context).apply { addView(page) }, LinearLayout.LayoutParams(-1, 0, 1f))
            addView(bar, l.wide())
        }
        setContentView(root)
        l.dress(this, root)
        load()
    }

    private val what get() = intent.getStringExtra(WHAT)
    private fun title() = when (what) { POMODORO -> R.string.pomodoro; STOPWATCH -> R.string.stopwatch; else -> R.string.timer }

    /** Aktualne wartości z urządzenia: mogły się zmienić w panelu. */
    private fun load() {
        say(getString(R.string.connecting))
        bar.removeAllViews()
        dev.run({ dev.loadSettings() to dev.state() }) { r ->
            if (isDestroyed) return@run
            r.onSuccess { (set, state) ->
                say("")
                when (what) { POMODORO -> pomodoro(set, state); STOPWATCH -> stopwatch(set); else -> timer(set) }
            }.onFailure {
                say(it.explain(this), true)
                bar.addView(look.button(getString(R.string.retry), Look.Kind.MAIN) { load() }, look.grow())
            }
        }
    }

    private fun say(s: String, warn: Boolean = false) {
        note.text = s
        note.setTextColor(if (warn) look.warm else look.muted)
        note.visibility = if (s.isEmpty()) View.GONE else View.VISIBLE
    }

    // ---------------------------------------------------------------- minutnik

    private fun timer(set: JSONObject) {
        val l = look
        var mode = if (intent.hasExtra(MODE)) intent.getIntExtra(MODE, 0) else set.optInt("tm_mode")
        val length = Length(set.optInt("tm_dur", 600))
        val term = Term(set.optString("tm_at"), set.optInt("tm_rep"), false)
        val name = field(R.string.name_on_screen, set.optString("tm_name"), R.string.timer)
        val alarm = choice(R.string.alarm_for, ALARMS.withValue(set.optInt("alarm_sec", 60)), set.optInt("alarm_sec", 60), ::seconds)
        val about = l.label("", 14, l.muted)
        val start = l.button(getString(R.string.start), Look.Kind.MAIN) {
            save(length.fields() ?: return@button, listOf("tm_mode" to "0"), name.fields("tm_name"), alarm.fields("alarm_sec")) { dev.startTimer(length.seconds, it) }
        }
        val keep = l.button(getString(R.string.save), Look.Kind.OUTLINE) {
            val time = if (mode == 1) emptyList() else length.fields() ?: return@button
            val at = if (mode == 0) emptyList() else term.fields("tm") ?: return@button
            save(time, at, listOf("tm_mode" to "$mode"), name.fields("tm_name"), alarm.fields("alarm_sec")) { dev.save(it) }
        }
        fun show(m: Int) {
            mode = m
            about.setText(when (m) { 1 -> R.string.timer_about_until; 2 -> R.string.timer_about_planned; else -> R.string.timer_about })
            length.view.visibility = if (m == 1) View.GONE else View.VISIBLE
            term.view.visibility = if (m == 0) View.GONE else View.VISIBLE
            term.title.setText(if (m == 2) R.string.starts_at else R.string.until)
            buttons(keep, start.takeIf { m == 0 })
        }
        body.removeAllViews()
        body.addView(segments(listOf(R.string.mode_countdown, R.string.mode_until, R.string.mode_planned), mode, ::show), l.wide(8))
        body.addView(about, l.wide(12).apply { leftMargin = l.dp(4); rightMargin = l.dp(4) })
        body.addView(length.view, l.wide(12))
        body.addView(term.view, l.wide(12))
        body.addView(l.card().apply { addView(name.view); addView(alarm.view, l.wide(4)) }, l.wide(12))
        show(mode)
    }

    // ---------------------------------------------------------------- stoper

    private fun stopwatch(set: JSONObject) {
        val l = look
        var mode = set.optInt("sw_mode")
        val term = Term(set.optString("sw_at"), set.optInt("sw_rep"), true)
        val name = field(R.string.name_on_screen, set.optString("sw_name"), R.string.stopwatch)
        val about = l.label("", 14, l.muted)
        fun fields() = listOf("sw_mode" to "$mode") + name.fields("sw_name")
        val start = l.button(getString(R.string.start), Look.Kind.MAIN) { save(fields()) { dev.save(it); dev.post("/api/stopwatch", "a" to "start") } }
        val keep = l.button(getString(R.string.save), Look.Kind.OUTLINE) {
            save(fields(), if (mode == 1) term.fields("sw") ?: return@button else emptyList()) { dev.save(it) }
        }
        fun show(m: Int) {
            mode = m
            about.setText(if (m == 1) R.string.stopwatch_about_since else R.string.stopwatch_about)
            term.view.visibility = if (m == 1) View.VISIBLE else View.GONE
            buttons(keep, start.takeIf { m == 0 })
        }
        term.title.setText(R.string.counts_from)
        body.removeAllViews()
        body.addView(segments(listOf(R.string.mode_manual, R.string.mode_since), mode, ::show), l.wide(8))
        body.addView(about, l.wide(12).apply { leftMargin = l.dp(4); rightMargin = l.dp(4) })
        body.addView(term.view, l.wide(12))
        body.addView(l.card().apply { addView(name.view) }, l.wide(12))
        show(mode)
    }

    // ---------------------------------------------------------------- Pomodoro

    private fun pomodoro(set: JSONObject, state: JSONObject) {
        val l = look
        val work = Stepper(R.string.pomodoro_work, set.optInt("pomo_work", 25), 1..180, 5, ::minutes)
        val rest = Stepper(R.string.pomodoro_break, set.optInt("pomo_break", 5), 1..60, 1, ::minutes)
        val long = Stepper(R.string.long_break, set.optInt("pomo_long", 15), 1..90, 5, ::minutes)
        val every = Stepper(R.string.long_break_every, set.optInt("pomo_every", 4), 0..12, 1) { if (it == 0) getString(R.string.never) else sessions(it) }
        val goal = Stepper(R.string.daily_goal, set.optInt("pomo_goal", 4), 0..24, 1) { if (it == 0) getString(R.string.no_goal) else sessions(it) }
        val auto = l.toggle().apply { isChecked = set.optString("pomo_auto") == "1" }
        val going = state.getJSONObject("pomodoro").getInt("phase") != 0
        if (going) say(getString(R.string.pomodoro_going), true)
        fun fields() = listOf("pomo_work" to work, "pomo_break" to rest, "pomo_long" to long, "pomo_every" to every, "pomo_goal" to goal)
            .map { (k, s) -> k to "${s.value}" } + ("pomo_auto" to if (auto.isChecked) "1" else "0")

        body.removeAllViews()
        body.addView(l.row().apply {
            for ((i, p) in listOf(Triple(25, 5, 15), Triple(50, 10, 20)).withIndex())
                addView(l.button("${p.first} / ${p.second}", Look.Kind.OUTLINE) { work.value = p.first; rest.value = p.second; long.value = p.third }.apply {
                    contentDescription = getString(R.string.preset_about, minutes(p.first), minutes(p.second))
                }, l.grow().apply { if (i > 0) leftMargin = l.dp(8) })
        }, l.wide(12))
        body.addView(l.card().apply { for (s in listOf(work, rest, long)) addView(s.view) }, l.wide(12))
        body.addView(l.card().apply { addView(every.view); addView(goal.view); addView(l.toggleRow(getString(R.string.next_phase_auto), auto)) }, l.wide(12))
        buttons(
            l.button(getString(R.string.save), Look.Kind.OUTLINE) { save(fields()) { dev.save(it) } },
            l.button(getString(if (going) R.string.start_again else R.string.start), Look.Kind.MAIN) {
                save(fields()) {
                    dev.save(it)
                    if (going) dev.post("/api/pomodoro", "a" to "reset")
                    dev.post("/api/pomodoro", "a" to "start")
                }
            })
    }

    // ---------------------------------------------------------------- zapis

    /** „Zapisz” obok „Start”; samo „Zapisz” jest głównym przyciskiem. */
    private fun buttons(save: Button, start: Button?) {
        bar.removeAllViews()
        if (start == null) look.paint(save, Look.Kind.MAIN) else look.paint(save, Look.Kind.OUTLINE)
        bar.addView(save, look.grow())
        if (start != null) bar.addView(start, look.grow().apply { leftMargin = look.dp(12) })
    }

    private fun save(vararg parts: List<Pair<String, String>>, work: (List<Pair<String, String>>) -> Unit) {
        if (busy) return
        busy = true
        bar.alpha = .5f
        val fields = parts.flatMap { it }
        dev.run({ work(fields) }) { r ->
            if (isDestroyed) return@run
            busy = false
            bar.alpha = 1f
            r.onSuccess { finish() }.onFailure { say(it.explain(this), true) }  // pulpit sam odczyta nowe wartości
        }
    }

    // ---------------------------------------------------------------- elementy

    private fun minutes(n: Int) = getString(R.string.n_min, n)
    private fun sessions(n: Int) = resources.getQuantityString(R.plurals.sessions, n, n)
    private fun seconds(n: Int) = if (n >= 60 && n % 60 == 0) minutes(n / 60) else getString(R.string.n_sec, n)
    private fun List<Int>.withValue(v: Int) = (this + v).distinct().sorted()

    private fun segments(names: List<Int>, start: Int, pick: (Int) -> Unit) = look.row().apply {
        background = look.round(look.card, 22)
        val all = ArrayList<Button>()
        fun mark(on: Int) = all.forEachIndexed { i, b ->
            look.paint(b, if (i == on) Look.Kind.MAIN else Look.Kind.PLAIN)
            b.isSelected = i == on
        }
        names.forEachIndexed { i, n ->
            all += look.button(getString(n), Look.Kind.PLAIN) { mark(i); pick(i) }.apply { textSize = 14f; setPadding(look.dp(4), look.dp(4), look.dp(4), look.dp(4)) }
            addView(all[i], look.grow())
        }
        mark(start.coerceIn(names.indices))
    }

    /** Wiersz: opis i przycisk z aktualną wartością. */
    private inner class Row(name: Int, click: () -> Unit) {
        val value: Button = look.button("", Look.Kind.CHIP, click)
        val view: LinearLayout = look.row().apply { minimumHeight = look.dp(52); addView(look.label(getString(name)), look.grow()); addView(value, look.wrap(8)) }
    }

    private inner class Field(val view: View, val input: EditText) {
        fun fields(key: String) = listOf(key to input.text.toString().trim())
    }

    private fun field(name: Int, value: String, hint: Int): Field {
        val input = EditText(this).apply {
            setText(value)
            setHint(hint)
            background = look.round(look.bg, 12)
            typeface = look.medium
            textSize = 16f
            setTextColor(look.text)
            setHintTextColor(look.muted)
            isSingleLine = true
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_CAP_SENTENCES
            filters = arrayOf(InputFilter.LengthFilter(24))
            minHeight = look.dp(48)
            setPadding(look.dp(12), look.dp(8), look.dp(12), look.dp(8))
            contentDescription = getString(name)
        }
        return Field(look.column().apply { addView(look.label(getString(name), 14, look.muted)); addView(input, look.wide(6)) }, input)
    }

    private inner class Choice(name: Int, options: List<Int>, var value: Int, val text: (Int) -> String, change: () -> Unit = {}) {
        private val row: Row = Row(name) {
            look.dialog(this@SetupActivity).setTitle(name).setSingleChoiceItems(options.map(text).toTypedArray(), options.indexOf(value)) { d, i ->
                value = options[i]
                draw()
                change()
                d.dismiss()
            }.show()
        }
        val view get() = row.view
        init { draw() }
        private fun draw() { row.value.text = text(value) }
        fun fields(key: String) = listOf(key to "$value")
    }

    private fun choice(name: Int, options: List<Int>, value: Int, text: (Int) -> String) = Choice(name, options, value, text)

    /** Liczba z przyciskami − i + (przytrzymanie zmienia dalej); dotknięcie liczby pozwala ją wpisać. */
    private inner class Stepper(name: Int, start: Int, private val range: IntRange, private val step: Int, private val text: (Int) -> String) {
        private val shown: Button = look.button("", Look.Kind.PLAIN) {
            look.ask(this@SetupActivity, getString(name), name, "$value", InputType.TYPE_CLASS_NUMBER) { s -> s.trim().toIntOrNull()?.let { value = it } }
        }.apply { setPadding(0, 0, 0, 0); textSize = 16f }
        var value = start
            set(v) { field = v.coerceIn(range); shown.text = text(field) }
        val view: LinearLayout = look.row().apply {
            minimumHeight = look.dp(52)
            addView(look.label(getString(name)), look.grow())
            addView(change("−", R.string.less, name, false))
            addView(shown, LinearLayout.LayoutParams(look.dp(84), look.dp(44)))
            addView(change("+", R.string.more_of, name, true))
        }
        init { value = start }

        private fun change(sign: String, about: Int, name: Int, up: Boolean): Button {
            val b = look.button(sign, Look.Kind.CHIP) { value = Proto.step(value, up, step) }
            b.textSize = 20f
            b.setPadding(0, 0, 0, 0)
            b.contentDescription = getString(about, getString(name))
            b.layoutParams = LinearLayout.LayoutParams(look.dp(44), look.dp(44))
            b.setOnLongClickListener {
                object : Runnable {
                    override fun run() { if (b.isPressed) { value = Proto.step(value, up, step); b.postDelayed(this, 120) } }
                }.run()
                true
            }
            return b
        }
    }

    /** Czas trwania: godziny, minuty i sekundy na obracanych listach. */
    private inner class Length(start: Int) {
        private val wheels = listOf(R.string.hours to 99, R.string.minutes to 59, R.string.seconds to 59).mapIndexed { i, (name, max) ->
            NumberPicker(ContextThemeWrapper(this@SetupActivity, look.dialogTheme)).apply {
                minValue = 0
                maxValue = max
                value = listOf(start / 3600, start / 60 % 60, start % 60)[i].coerceIn(0, max)
                setFormatter { "%02d".format(it) }
                contentDescription = getString(name)
                if (Build.VERSION.SDK_INT >= 29) { setTextColor(look.text); textSize = look.sp(24) }
            }
        }
        val view: LinearLayout = look.card(false).apply {
            wheels.zip(listOf(R.string.hours, R.string.minutes, R.string.seconds)).forEach { (w, name) ->
                addView(look.column().apply {
                    gravity = Gravity.CENTER_HORIZONTAL
                    addView(look.label(getString(name), 14, look.muted).apply { gravity = Gravity.CENTER_HORIZONTAL })
                    addView(w, look.wrap(top = 4))
                }, look.grow())
            }
        }
        val seconds get() = wheels[0].value * 3600 + wheels[1].value * 60 + wheels[2].value

        /** null = nie ustawiono czasu. */
        fun fields(): List<Pair<String, String>>? {
            wheels.forEach { it.clearFocus() }  // zatwierdza liczbę wpisywaną z klawiatury
            if (seconds == 0) { say(getString(R.string.err_no_time), true); return null }
            return listOf("tm_dur" to "$seconds")
        }
    }

    /** Termin z powtarzaniem. */
    private inner class Term(at: String, repeat: Int, private val past: Boolean) {
        private var time: LocalDateTime = Proto.term(at, repeat, past, LocalDateTime.now())
        val title: TextView = look.label("", 14, look.muted)
        private val date: Row = Row(R.string.date) {
            DatePickerDialog(this@SetupActivity, look.dialogTheme, { _, y, m, d -> time = time.withDayOfMonth(1).withYear(y).withMonth(m + 1).withDayOfMonth(d); draw() },
                time.year, time.monthValue - 1, time.dayOfMonth).show()
        }
        private val hour: Row = Row(R.string.hour) {
            TimePickerDialog(this@SetupActivity, look.dialogTheme, { _, h, m -> time = time.withHour(h).withMinute(m); draw() },
                time.hour, time.minute, DateFormat.is24HourFormat(this@SetupActivity)).show()
        }
        private val every = Choice(R.string.repeat, REPEATS.indices.toList(), repeat.coerceIn(REPEATS.indices), { getString(REPEATS[it]) }) { draw() }
        val view: LinearLayout = look.card().apply { addView(title); addView(date.view, look.wide(4)); addView(hour.view); addView(every.view) }
        init { draw() }

        private fun draw() {
            date.view.visibility = if (Proto.hourOnly(every.value)) View.GONE else View.VISIBLE
            date.value.text = time.format(DateTimeFormatter.ofLocalizedDate(FormatStyle.MEDIUM))
            hour.value.text = DateFormat.getTimeFormat(this@SetupActivity).format(java.util.Date.from(time.atZone(java.time.ZoneId.systemDefault()).toInstant()))
        }

        /** null = jednorazowy termin, który już minął. */
        fun fields(prefix: String): List<Pair<String, String>>? {
            val now = LocalDateTime.now()
            val t = if (Proto.hourOnly(every.value)) Proto.firstDay(time, past, now) else time
            if (!past && every.value == 0 && !t.isAfter(now)) { say(getString(R.string.err_past), true); return null }
            return listOf("${prefix}_at" to t.format(Proto.AT), "${prefix}_rep" to "${every.value}")
        }
    }

    companion object {
        const val WHAT = "what"
        const val MODE = "mode"
        const val TIMER = "timer"
        const val STOPWATCH = "stopwatch"
        const val POMODORO = "pomodoro"
        private val ALARMS = listOf(10, 30, 60, 120, 300, 600)
        private val REPEATS = listOf(R.string.rep_once, R.string.rep_daily, R.string.rep_workdays, R.string.rep_weekly, R.string.rep_monthly, R.string.rep_yearly)
    }
}
