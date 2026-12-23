package io.github.matbar87.dayseemore

import android.app.Activity
import android.content.ComponentName
import android.content.Intent
import android.graphics.drawable.Drawable
import android.os.Build
import android.os.Bundle
import android.provider.Settings
import android.view.View
import android.view.ViewGroup
import android.widget.BaseAdapter
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ListView
import android.widget.Switch
import android.widget.TextView

/** Wybór aplikacji, których powiadomienia trafiają na ekran urządzenia. */
class NotifyActivity : Activity() {
    private class App(val pkg: String, val name: String, val icon: Drawable)

    private lateinit var look: Look
    private lateinit var choice: NotifyChoice
    private lateinit var on: Switch
    private lateinit var hint: TextView
    private var apps = emptyList<App>()

    /** Odczyt z ustawień systemu: gotowa funkcja do tego jest dopiero od Androida 8.1. */
    private fun allowed() = Settings.Secure.getString(contentResolver, "enabled_notification_listeners").orEmpty()
        .split(':').any { ComponentName.unflattenFromString(it) == ComponentName(this, PhoneNotify::class.java) }

    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        choice = NotifyChoice(this)
        look = Look(this, Device.of(this).settings)
        val l = look
        on = l.toggle().apply {
            setOnClickListener {
                choice.on = isChecked
                if (isChecked && !allowed()) askAccess()
                refresh()
            }
        }
        val sender = l.toggle().apply { isChecked = choice.senderOnly; setOnClickListener { choice.senderOnly = isChecked } }
        hint = l.label("", 14, l.muted)
        val head = l.column().apply {
            setPadding(0, 0, 0, l.dp(8))
            addView(l.row().apply {
                addView(l.icon(R.drawable.ic_prev, R.string.back) { finish() })
                addView(l.label(getString(R.string.notifications), 18, face = l.bold), l.grow())
            })
            addView(l.card().apply {
                setPadding(l.dp(16), l.dp(4), l.dp(16), l.dp(4))
                addView(l.toggleRow(getString(R.string.notify_on), on))
                addView(l.toggleRow(getString(R.string.notify_sender), sender))
            }, l.wide(8))
            addView(hint, l.wide(12).apply { leftMargin = l.dp(4); rightMargin = l.dp(4) })
            addView(l.label(getString(R.string.notify_apps), 15, face = l.bold), l.wide(20).apply { leftMargin = l.dp(4) })
        }
        val list = ListView(this).apply {
            divider = null
            clipToPadding = false
            setPadding(l.dp(16), l.dp(8), l.dp(16), l.dp(16))
            addHeaderView(head, null, false)
            adapter = rows
            selector = android.graphics.drawable.ColorDrawable(0)
        }
        val root = LinearLayout(this).apply { addView(list, LinearLayout.LayoutParams(-1, -1)) }
        setContentView(root)
        l.dress(this, root)

        val chosen = choice.apps
        Thread {
            val found = packageManager.queryIntentActivities(Intent(Intent.ACTION_MAIN).addCategory(Intent.CATEGORY_LAUNCHER), 0)
                .map { it.activityInfo.applicationInfo }.distinctBy { it.packageName }.filter { it.packageName != packageName }
                .map { App(it.packageName, packageManager.getApplicationLabel(it).toString(), packageManager.getApplicationIcon(it)) }
                .sortedWith(compareBy({ it.pkg !in chosen }, { it.name.lowercase() }))
            runOnUiThread { apps = found; rows.notifyDataSetChanged() }
        }.start()
    }

    override fun onResume() {
        super.onResume()
        refresh()
    }

    private fun refresh() {
        on.isChecked = choice.on
        hint.setText(if (choice.on && !allowed()) R.string.notify_no_access else R.string.notify_hint)
        hint.setTextColor(if (choice.on && !allowed()) look.warm else look.muted)
        hint.setOnClickListener(if (choice.on && !allowed()) View.OnClickListener { askAccess() } else null)
    }

    private fun askAccess() {
        val me = ComponentName(this, PhoneNotify::class.java)
        val detail = if (Build.VERSION.SDK_INT >= 30) Intent(Settings.ACTION_NOTIFICATION_LISTENER_DETAIL_SETTINGS)
            .putExtra(Settings.EXTRA_NOTIFICATION_LISTENER_COMPONENT_NAME, me.flattenToString()) else null
        for (i in listOfNotNull(detail, Intent(Settings.ACTION_NOTIFICATION_LISTENER_SETTINGS)))
            try { return startActivity(i) } catch (e: android.content.ActivityNotFoundException) { continue }
    }

    private val rows = object : BaseAdapter() {
        override fun getCount() = apps.size
        override fun getItem(i: Int) = apps[i]
        override fun getItemId(i: Int) = i.toLong()
        override fun getView(i: Int, old: View?, parent: ViewGroup): View {
            val app = apps[i]
            val row = old as LinearLayout? ?: look.row().apply {
                setPadding(look.dp(4), look.dp(4), look.dp(4), look.dp(4))
                addView(ImageView(context), LinearLayout.LayoutParams(look.dp(36), look.dp(36)))
                addView(look.label("").apply { importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO }, look.grow().apply { leftMargin = look.dp(12) })
                addView(look.toggle())
            }
            (row.getChildAt(0) as ImageView).setImageDrawable(app.icon)
            (row.getChildAt(1) as TextView).text = app.name
            val sw = row.getChildAt(2) as Switch
            sw.contentDescription = app.name
            sw.isChecked = app.pkg in choice.apps
            sw.setOnClickListener { choice.apps = if (sw.isChecked) choice.apps + app.pkg else choice.apps - app.pkg }
            row.setOnClickListener { sw.performClick() }
            return row
        }
    }
}
