package io.github.matbar87.dayseemore

import android.app.Notification
import android.app.NotificationManager
import android.content.Context
import android.content.pm.PackageManager
import android.os.SystemClock
import android.service.notification.NotificationListenerService
import android.service.notification.StatusBarNotification
import java.util.concurrent.atomic.AtomicInteger

/** Wybór użytkownika: czy i z których aplikacji pokazywać powiadomienia. Domyślnie nic nie jest wysyłane. */
class NotifyChoice(c: Context) {
    private val prefs = c.getSharedPreferences("notify", Context.MODE_PRIVATE)
    var on: Boolean
        get() = prefs.getBoolean("on", false)
        set(v) = prefs.edit().putBoolean("on", v).apply()
    var senderOnly: Boolean
        get() = prefs.getBoolean("sender_only", false)
        set(v) = prefs.edit().putBoolean("sender_only", v).apply()
    var apps: Set<String>
        get() = prefs.getStringSet("apps", emptySet())!!.toSet()
        set(v) = prefs.edit().putStringSet("apps", v).apply()
}

/** Pokazuje na ekranie urządzenia powiadomienia z wybranych aplikacji. */
class PhoneNotify : NotificationListenerService() {
    private val waiting = AtomicInteger()
    private val recent = HashMap<String, Long>()

    override fun onNotificationPosted(n: StatusBarNotification, ranking: RankingMap) {
        val choice = NotifyChoice(this)
        if (!choice.on || n.packageName !in choice.apps) return
        val what = n.notification
        val call = what.category == Notification.CATEGORY_CALL
        if (n.isOngoing && !call) return
        if (what.flags and (Notification.FLAG_GROUP_SUMMARY or Notification.FLAG_LOCAL_ONLY) != 0) return
        if (what.visibility == Notification.VISIBILITY_SECRET) return
        // Ciche i zatrzymane przez „Nie przeszkadzać” zostają tylko w telefonie.
        val rank = Ranking()
        if (ranking.getRanking(n.key, rank) && (rank.importance < NotificationManager.IMPORTANCE_DEFAULT || !rank.matchesInterruptionFilter())) return

        val title = what.extras.getCharSequence(Notification.EXTRA_TITLE)?.toString().orEmpty()
        val text = what.extras.getCharSequence(Notification.EXTRA_TEXT)?.toString().orEmpty()
        if (title.isBlank() && text.isBlank()) return
        if (Proto.looksLikeCode("$title $text ${what.extras.getCharSequence(Notification.EXTRA_BIG_TEXT) ?: ""}")) return

        // Aplikacje często wystawiają to samo powiadomienie kilka razy z rzędu.
        val now = SystemClock.elapsedRealtime()
        recent.values.removeAll { now - it > 120_000 }
        if (recent.put("${n.packageName}|$title|$text", now) != null) return
        if (waiting.get() >= 3) return

        val from = appName(n.packageName)
        val dev = Device.of(this)
        waiting.incrementAndGet()
        dev.run({
            when {
                choice.senderOnly || text.isBlank() -> dev.forward("", title.ifBlank { from }, from, SECONDS)
                title.isBlank() -> dev.forward("", text, from, SECONDS)
                else -> dev.forward(title, text, from, SECONDS)
            }
        }) { waiting.decrementAndGet() }  // poza domem po prostu się nie uda
    }

    private fun appName(pkg: String) = try {
        packageManager.getApplicationLabel(packageManager.getApplicationInfo(pkg, 0)).toString()
    } catch (e: PackageManager.NameNotFoundException) { "" }

    companion object { private const val SECONDS = 20 }
}
