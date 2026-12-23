package io.github.matbar87.dayseemore

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import android.view.WindowManager
import android.widget.Toast

/** Polecenia bez otwierania aplikacji: „Udostępnij → Na ekran”, zaznaczony tekst i skróty pod ikoną. */
class ShareActivity : Activity() {
    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        window.addFlags(WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE or WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE)
        if (saved != null) return finish()  // po obrocie ekranu nie wysyłamy drugi raz
        val dev = Device.of(this)
        val work: () -> Int? = when (intent.action) {
            Intent.ACTION_SEND, Intent.ACTION_PROCESS_TEXT -> {
                val extra = if (intent.action == Intent.ACTION_SEND) Intent.EXTRA_TEXT else Intent.EXTRA_PROCESS_TEXT
                val text = intent.getCharSequenceExtra(extra)?.toString()?.trim().orEmpty()
                if (text.isEmpty()) return finish();
                { dev.message(text, seconds = 60); R.string.sent }
            }
            TIMER -> {
                // Termin mógł zostać ustawiony w panelu: zmienia się go w aplikacji, po pytaniu.
                { if (dev.loadSettings().optString("tm_mode", "0") != "0") null else { dev.startTimer(dev.seconds); R.string.timer_started } }
            }
            POMODORO -> { { dev.post("/api/pomodoro", "a" to "start"); R.string.pomodoro_started } }
            else -> return finish()
        }
        dev.run(work) { r ->
            r.onSuccess { if (it == null) openApp() else say(getString(it)) }.onFailure { say(it.explain(this)) }
            finish()
        }
    }

    private fun openApp() {
        startActivity(Intent(this, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
        finish()
    }

    private fun say(s: String) = Toast.makeText(applicationContext, s, Toast.LENGTH_SHORT).show()

    companion object {
        const val TIMER = "io.github.matbar87.dayseemore.TIMER"
        const val POMODORO = "io.github.matbar87.dayseemore.POMODORO"
    }
}
