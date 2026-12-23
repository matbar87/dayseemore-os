package io.github.matbar87.dayseemore

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import android.text.InputType
import android.view.Gravity
import android.view.View
import android.widget.Button
import android.widget.CheckBox
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast

/** Lista urządzeń w sieci: wybór tego na pulpicie, panel każdego z nich i wspólne ustawienia dla zaznaczonych. */
class DevicesActivity : Activity() {
    private enum class State { WAIT, ONLINE, LOCKED, OFFLINE }

    private lateinit var look: Look
    private lateinit var devices: Devices
    private val states = HashMap<String, State>()
    private val chosen = LinkedHashSet<String>()
    private val stock = LinkedHashMap<String, Found>()  // oryginalny firmware: adres -> co odpowiedziało
    private var searching = false
    private var searches = 0

    private lateinit var status: TextView
    private lateinit var again: Button
    private lateinit var list: LinearLayout
    private lateinit var common: Button

    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        devices = Devices.of(this)
        look = Look(this, devices.current.settings)
        saved?.getStringArrayList("chosen")?.let(chosen::addAll)
        val l = look
        status = l.label("", 14, l.muted)
        again = l.button(getString(R.string.search_again), Look.Kind.OUTLINE) { search() }
        list = l.column()
        common = l.button("", Look.Kind.MAIN) { openPanel(devices.all.filter { it.id in chosen }) }
        val page = l.column().apply {
            setPadding(l.dp(16), l.dp(8), l.dp(16), l.dp(24))
            addView(l.row().apply {
                addView(l.icon(R.drawable.ic_prev, R.string.back) { finish() })
                addView(l.label(getString(R.string.devices), 18, face = l.bold), l.grow())
            })
            addView(l.row().apply { addView(status, l.grow()); addView(again, l.wrap(8)) }, l.wide(8).apply { leftMargin = l.dp(4) })
            addView(list, l.wide(4))
            addView(l.button(getString(R.string.add_by_address), Look.Kind.OUTLINE) { askAddress() }, l.wide(16))
        }
        val root = l.column().apply {
            addView(ScrollView(context).apply { addView(page) }, LinearLayout.LayoutParams(-1, 0, 1f))
            addView(common, l.wide(8).apply { leftMargin = l.dp(16); rightMargin = l.dp(16); bottomMargin = l.dp(12) })
        }
        setContentView(root)
        l.dress(this, root)
        draw()
        search()
    }

    override fun onSaveInstanceState(out: Bundle) {
        super.onSaveInstanceState(out)
        out.putStringArrayList("chosen", ArrayList(chosen))
    }

    // ---------------------------------------------------------------- szukanie

    private fun search() {
        if (searching) return
        searching = true
        val run = ++searches
        stock.clear()
        devices.all.forEach { states[it.id] = State.WAIT }
        draw()
        Thread {
            val net = Search.homeNetwork(this)
            if (net != null) Search.scan(net, Search.addresses(this, net)) { f -> runOnUiThread { if (run == searches) found(net, f) } }
            runOnUiThread {
                if (isDestroyed || run != searches) return@runOnUiThread
                searching = false
                // Znane, których nie było pod żadnym adresem: ostatnia próba po nazwie.
                devices.all.filter { states[it.id] == State.WAIT }.forEach(::check)
                noWifi = net == null
                draw()
                // Pierwsze uruchomienie i tylko jedno urządzenie: nie ma czego wybierać.
                if (first && devices.all.size == 1 && stock.isEmpty()) pick(devices.all[0])
            }
        }.start()
    }

    private var noWifi = false
    private val first by lazy { intent.getBooleanExtra(FIRST, false) }

    private fun found(net: android.net.Network?, f: Found): Device? {
        if (isDestroyed) return null
        if (f.id == null) { stock[f.address] = f; draw(); return null }
        val d = devices.add(f.id)
        d.seen(net, f)
        check(d)
        draw()
        return d
    }

    /** Pobiera nazwę i kolory; przy okazji wiadomo, czy pasuje hasło. */
    private fun check(d: Device) = d.run({ d.loadSettings() }) { r ->
        if (isDestroyed) return@run
        states[d.id] = when {
            r.isSuccess -> State.ONLINE
            (r.exceptionOrNull() as? LinkError)?.kind == LinkError.Kind.PASSWORD -> State.LOCKED
            else -> State.OFFLINE
        }
        draw()
    }

    private fun askAddress() = look.ask(this, getString(R.string.add_by_address), R.string.address_hint, "", InputType.TYPE_TEXT_VARIATION_URI) { text ->
        val host = text.trim().removePrefix("http://").trimEnd('/')
        if (host.isEmpty()) return@ask
        Thread {
            val net = Search.homeNetwork(this)
            val f = Search.resolve(net, host).firstNotNullOfOrNull { Device.link(net).identify(it) }
            runOnUiThread { if (f != null) found(net, f) else Toast.makeText(this, R.string.err_no_device_there, Toast.LENGTH_LONG).show() }
        }.start()
    }

    // ---------------------------------------------------------------- lista

    private fun draw() {
        val all = devices.all
        chosen.retainAll(all.map { it.id }.toSet())
        status.text = when {
            searching -> getString(R.string.searching)
            noWifi -> getString(R.string.err_no_wifi)
            all.isEmpty() && stock.isEmpty() -> getString(R.string.nothing_found)
            else -> resources.getQuantityString(R.plurals.devices_found, all.size + stock.size, all.size + stock.size)
        }
        again.visibility = if (searching) View.GONE else View.VISIBLE
        list.removeAllViews()
        val several = all.size > 1
        if (several) list.addView(look.row().apply {
            val every = box(getString(R.string.select_all), chosen.size == all.size) { on ->
                chosen.clear()
                if (on) chosen.addAll(all.map { it.id })
                draw()
            }
            addView(every)
            addView(look.label(getString(R.string.select_all)).apply { setOnClickListener { every.performClick() } }, look.grow().apply { leftMargin = look.dp(4) })
        }, look.wide(8).apply { leftMargin = look.dp(8) })
        for (d in all) list.addView(row(d, several), look.wide(8))
        for (f in stock.values) list.addView(look.card(false).apply {
            setPadding(look.dp(16), look.dp(8), look.dp(4), look.dp(8))
            addView(texts(getString(R.string.stock_name), "${f.address} · ${getString(R.string.stock_firmware, f.version)}"), look.grow())
            addView(look.icon(R.drawable.ic_tune, R.string.panel) { startActivity(Intent(context, PanelActivity::class.java).putExtra(PanelActivity.ADDRESS, f.address)) })
        }, look.wide(8))
        common.visibility = if (several) View.VISIBLE else View.GONE
        common.isEnabled = chosen.isNotEmpty()
        common.alpha = if (chosen.isEmpty()) .5f else 1f
        common.text = if (chosen.isEmpty()) getString(R.string.common_none)
            else resources.getQuantityString(R.plurals.common_settings, chosen.size, chosen.size)
    }

    private fun box(name: String, on: Boolean, change: (Boolean) -> Unit) = CheckBox(this).apply {
        isChecked = on
        contentDescription = name
        minWidth = look.dp(40)
        minHeight = look.dp(48)
        buttonTintList = android.content.res.ColorStateList(arrayOf(intArrayOf(android.R.attr.state_checked), intArrayOf()), intArrayOf(look.accent, look.muted))
        setOnClickListener { change(isChecked) }
    }

    private fun texts(name: String, more: String, color: Int = look.muted) = look.column().apply {
        gravity = Gravity.CENTER_VERTICAL
        addView(look.label(name, 16, face = look.bold))
        addView(look.label(more, 13, color), look.wrap(top = 2))
    }

    private fun row(d: Device, several: Boolean) = look.card(false).apply {
        setPadding(look.dp(if (several) 8 else 16), look.dp(8), look.dp(4), look.dp(8))
        if (devices.current.id == d.id) background = look.round(look.card, 18, look.accent)
        if (several) addView(box(d.name, d.id in chosen) { on -> if (on) chosen.add(d.id) else chosen.remove(d.id); draw() })
        val (more, color) = when (states[d.id] ?: State.WAIT) {
            State.WAIT -> d.ip to look.muted
            State.ONLINE -> (if (Proto.atLeast(d.version, 0, 7)) "${d.ip} · ${d.version}" else "${d.ip} · ${getString(R.string.old_version, d.version)}") to look.muted
            State.LOCKED -> getString(R.string.needs_password) to look.warm
            State.OFFLINE -> getString(R.string.not_answering) to look.warm
        }
        addView(texts(d.name, more, color).apply {
            minimumHeight = look.dp(48)
            setOnClickListener { if (states[d.id] == State.LOCKED) look.askPassword(this@DevicesActivity, d) { check(d) } else pick(d) }
        }, look.grow())
        addView(look.icon(R.drawable.ic_tune, R.string.panel) { openPanel(listOf(d)) })
        addView(look.icon(R.drawable.ic_more, R.string.more) { menu(d) })
    }

    private fun menu(d: Device) {
        look.dialog(this).setTitle(d.name)
            .setItems(arrayOf(getString(R.string.change_password), getString(R.string.remove))) { _, i ->
                if (i == 0) look.askPassword(this, d) { check(d) } else { devices.remove(d); draw() }
            }.show()
    }

    private fun pick(d: Device) {
        devices.current = d
        finish()
    }

    private fun openPanel(list: List<Device>) {
        if (list.isEmpty()) return
        // Panel pokazuje wartości pierwszego: najlepiej tego z pulpitu, a jeśli milczy, dowolnego, które odpowiada.
        val sorted = list.sortedBy { (if (states[it.id] == State.OFFLINE) 2 else 0) + if (it.id == devices.current.id) 0 else 1 }
        startActivity(Intent(this, PanelActivity::class.java).putExtra(PanelActivity.IDS, sorted.map { it.id }.toTypedArray()))
    }

    companion object { const val FIRST = "first" }
}
