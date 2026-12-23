package io.github.matbar87.dayseemore

import android.annotation.SuppressLint
import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.view.View
import android.webkit.HttpAuthHandler
import android.webkit.JavascriptInterface
import android.webkit.ValueCallback
import android.webkit.WebChromeClient
import android.webkit.WebResourceError
import android.webkit.WebResourceRequest
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.Button
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast
import android.window.OnBackInvokedDispatcher
import org.json.JSONObject
import org.json.JSONTokener

/**
 * Panel urządzenia w oknie aplikacji. Dla kilku urządzeń naraz pokazuje panel pierwszego, a każdy zapis w nim
 * wysyła też do pozostałych: ustawienia wpisuje się raz.
 */
class PanelActivity : Activity() {
    private lateinit var look: Look
    private lateinit var web: WebView
    private lateinit var note: TextView
    private lateinit var status: TextView
    private lateinit var again: Button
    private var shown: Device? = null           // null = oryginalny firmware, sama strona
    private var others = emptyList<Device>()
    private val unsent = LinkedHashMap<Device, LinkedHashMap<String, String>>()
    private var sending = 0
    private var address = ""
    private var choosing: ValueCallback<Array<Uri>>? = null
    private var export = ""

    @SuppressLint("SetJavaScriptEnabled", "AddJavascriptInterface")  // tylko strona urządzenia; inne adresy otwiera przeglądarka
    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        val group = intent.getStringArrayExtra(IDS).orEmpty().map { Devices.of(this).get(it) }
        val dev = group.firstOrNull()
        shown = dev
        others = group.drop(1)
        look = Look(this, (dev ?: Device.of(this)).settings)
        val l = look
        note = l.label(getString(R.string.connecting), 16).apply { setPadding(l.dp(16), l.dp(24), l.dp(16), l.dp(24)) }
        status = l.label("", 13, l.muted)
        again = l.button(getString(R.string.retry), Look.Kind.ALERT) { unsent.keys.toList().forEach(::send) }.apply { visibility = View.GONE }
        web = WebView(this).apply {
            setBackgroundColor(l.bg)
            visibility = View.GONE
            settings.javaScriptEnabled = true
            settings.domStorageEnabled = true
            settings.allowFileAccess = false
            settings.allowContentAccess = true  // plik wybrany w panelu (kopia ustawień, firmware)
            webViewClient = Pages()
            webChromeClient = Chooser()
            if (dev != null) addJavascriptInterface(Bridge(), "DayseemoreApp")
            setDownloadListener { url, _, _, _, _ -> if (url.startsWith("blob:http://$address/")) saveBlob(url) }
        }
        val title = when {
            others.isNotEmpty() -> resources.getQuantityString(R.plurals.common_settings, group.size, group.size)
            else -> dev?.name ?: getString(R.string.stock_name)
        }
        val root = l.column().apply {
            addView(l.row().apply {
                setPadding(l.dp(4), l.dp(4), l.dp(16), l.dp(4))
                addView(l.icon(R.drawable.ic_prev, R.string.back) { finish() })
                addView(l.label(title, 17, face = l.bold), l.grow())
            })
            if (others.isNotEmpty()) addView(l.row().apply {
                setPadding(l.dp(16), 0, l.dp(16), l.dp(10))
                addView(status, l.grow())
                addView(again, l.wrap(12))
            })
            addView(note)
            addView(web, LinearLayout.LayoutParams(-1, 0, 1f))
        }
        setContentView(root)
        l.dress(this, root)
        showStatus()
        if (Build.VERSION.SDK_INT >= 33)
            onBackInvokedDispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT) { back() }
        if (dev == null) load(intent.getStringExtra(ADDRESS).orEmpty())
        else dev.run({ dev.find() }) { r ->
            if (!isDestroyed) r.onSuccess(::load).onFailure { note.text = it.explain(this) }
        }
    }

    private fun load(at: String) {
        address = at
        web.loadUrl("http://$at/")
    }

    private fun back() { if (web.canGoBack()) web.goBack() else finish() }

    @SuppressLint("GestureBackNavigation")  // Android 12 i starsze; nowsze: onBackInvokedDispatcher w onCreate
    @Deprecated("Android 12 i starsze")
    override fun onBackPressed() = back()

    override fun onDestroy() {
        web.destroy()
        super.onDestroy()
    }

    // ---------------------------------------------------------------- jedne ustawienia dla kilku urządzeń

    /** Panel zapisuje przez fetch() na /api/settings i wysyła tylko pola zapisywanej sekcji. Podglądy (nosave) pomijamy. */
    private inner class Bridge {
        @JavascriptInterface
        fun saved(form: String) {
            val fields = Proto.fields(form)
            if (fields.isEmpty() || fields.any { it.first == "nosave" }) return
            runOnUiThread {
                if (isDestroyed) return@runOnUiThread
                shown?.passwordChanged(fields)
                // Nazwa zostaje osobna: po niej urządzenia odróżnia sieć i ta aplikacja.
                val common = fields.filter { it.first != "hostname" }
                if (common.isEmpty()) return@runOnUiThread
                for (d in others) {
                    unsent.getOrPut(d) { LinkedHashMap() }.putAll(common)
                    send(d)
                }
            }
        }
    }

    private fun send(d: Device) {
        val fields = unsent.remove(d) ?: return
        sending++
        showStatus()
        d.run({ d.save(fields.toList()) }) { r ->
            sending--
            // Nieudane czekają na „Spróbuj ponownie”; nowsze wartości tych samych pól mają pierwszeństwo.
            if (r.isFailure) unsent[d] = LinkedHashMap(fields).apply { unsent[d]?.let(::putAll) }
            if (!isDestroyed) showStatus()
        }
        sent = true
    }

    private var sent = false

    private fun showStatus() {
        val failed = unsent.keys.joinToString { it.name }
        status.text = when {
            sending > 0 -> getString(R.string.common_sending)
            failed.isNotEmpty() -> getString(R.string.common_failed, failed)
            sent -> getString(R.string.common_saved)
            else -> getString(R.string.common_hint, (listOfNotNull(shown) + others).joinToString { it.name })
        }
        status.setTextColor(if (sending == 0 && failed.isNotEmpty()) look.warm else look.muted)
        again.visibility = if (sending == 0 && failed.isNotEmpty()) View.VISIBLE else View.GONE
    }

    // ---------------------------------------------------------------- strona

    private inner class Pages : WebViewClient() {
        private var tried = false
        private var failed = false

        override fun shouldOverrideUrlLoading(v: WebView, r: WebResourceRequest): Boolean {
            if (r.url.scheme == "http" && r.url.authority == address) return false
            if (r.url.scheme == "https" || r.url.scheme == "http")
                try { startActivity(Intent(Intent.ACTION_VIEW, r.url)) } catch (e: ActivityNotFoundException) { /* brak przeglądarki */ }
            return true
        }

        override fun onReceivedHttpAuthRequest(v: WebView, h: HttpAuthHandler, host: String, realm: String) {
            val dev = shown
            if (dev == null || host != address.substringBefore(':')) return h.cancel()
            if (!tried && dev.password.isNotEmpty()) {
                tried = true
                return h.proceed("admin", dev.password)
            }
            failed = true
            h.cancel()
            fail(getString(R.string.err_password))
            look.askPassword(this@PanelActivity, dev) { tried = false; failed = false; note.setText(R.string.connecting); web.reload() }
        }

        override fun onPageStarted(v: WebView, url: String, icon: android.graphics.Bitmap?) { failed = false }

        override fun onPageFinished(v: WebView, url: String) {
            if (failed) return
            tried = false
            if (shown != null) v.evaluateJavascript(HOOK, null)
            note.visibility = View.GONE
            web.visibility = View.VISIBLE
        }

        override fun onReceivedError(v: WebView, r: WebResourceRequest, e: WebResourceError) {
            if (!r.isForMainFrame) return
            failed = true
            fail(getString(R.string.err_not_found))
        }

        private fun fail(s: String) {
            note.text = s
            note.visibility = View.VISIBLE
            web.visibility = View.GONE
        }
    }

    private inner class Chooser : WebChromeClient() {  // okna confirm() i alert() pokazuje sam WebView
        override fun onShowFileChooser(v: WebView, cb: ValueCallback<Array<Uri>>, p: FileChooserParams): Boolean {
            choosing?.onReceiveValue(null)
            choosing = cb
            // Bez filtra typu: Android nie zna plików .bin.gz i by je wyszarzył.
            return open(Intent(Intent.ACTION_GET_CONTENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"), PICK) { choosing = null }
        }
    }

    private fun open(i: Intent, code: Int, failed: () -> Unit) = try {
        @Suppress("DEPRECATION") startActivityForResult(i, code)
        true
    } catch (e: ActivityNotFoundException) { failed(); false }

    /** Kopia ustawień powstaje w samym panelu (adres blob:), więc trzeba ją z niego odczytać. */
    private fun saveBlob(url: String) = web.evaluateJavascript(
        "(function(){var x=new XMLHttpRequest();x.open('GET',${JSONObject.quote(url)},false);x.send();return x.responseText})()"
    ) { r ->
        export = JSONTokener(r).nextValue() as? String ?: return@evaluateJavascript
        open(Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("application/json")
            .putExtra(Intent.EXTRA_TITLE, "smalltv-settings.json"), SAVE) {}
    }

    @Deprecated("wystarcza bez dodatkowych bibliotek")
    override fun onActivityResult(code: Int, result: Int, data: Intent?) {
        val uri = data?.data.takeIf { result == RESULT_OK }
        if (code == PICK) { choosing?.onReceiveValue(uri?.let { arrayOf(it) }); choosing = null }
        if (code == SAVE && uri != null) {
            val ok = runCatching { contentResolver.openOutputStream(uri)!!.use { it.write(export.toByteArray()) } }.isSuccess
            Toast.makeText(this, if (ok) R.string.saved else R.string.not_saved, Toast.LENGTH_SHORT).show()
        }
    }

    companion object {
        const val IDS = "ids"
        const val ADDRESS = "address"
        private const val PICK = 1
        private const val SAVE = 2

        /** Zgłasza aplikacji każdy udany zapis ustawień w panelu. */
        const val HOOK = "(function(){if(window.dsmHook)return;window.dsmHook=1;var f=window.fetch;window.fetch=function(u,o){" +
            "var p=f.apply(this,arguments);if(u==='/api/settings'&&o&&o.method==='POST'){var b=String(o.body);" +
            "p.then(function(r){if(r.ok)DayseemoreApp.saved(b)},function(){})}return p}})()"
    }
}
