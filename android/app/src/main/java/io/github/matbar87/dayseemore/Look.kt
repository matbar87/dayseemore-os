package io.github.matbar87.dayseemore

import android.app.Activity
import android.app.AlertDialog
import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.LayerDrawable
import android.graphics.drawable.RippleDrawable
import android.graphics.drawable.StateListDrawable
import android.os.Build
import android.text.InputType
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.widget.Button
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.ImageButton
import android.widget.LinearLayout
import android.widget.Switch
import android.widget.TextView

/** Wygląd aplikacji: kolory z motywu ustawionego w urządzeniu i kilka elementów, z których złożone są ekrany. */
class Look(private val c: Context, colors: org.json.JSONObject) {
    private fun color(o: org.json.JSONObject, key: String, default: String) =
        try { Color.parseColor(o.optString(key, default)) } catch (e: IllegalArgumentException) { Color.parseColor(default) }

    val bg = color(colors, "c_bg", "#0B1220")
    val card = color(colors, "c_card", "#17223A")
    val text = color(colors, "c_text", "#F1F5F9")
    val muted = color(colors, "c_muted", "#8A9BB8")
    val accent = color(colors, "c_accent", "#7DD3FC")
    val warm = color(colors, "c_warm", "#FB923C")
    private val palette = listOf(bg, card, text, muted, accent, warm)
    val light = Proto.onColor(bg) != Color.WHITE

    fun sameAs(o: Look) = palette == o.palette

    val medium: Typeface = c.resources.getFont(R.font.barlow_medium)
    val bold: Typeface = c.resources.getFont(R.font.barlow_semibold)

    fun dp(v: Number) = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v.toFloat(), c.resources.displayMetrics).toInt()

    fun round(color: Int, radius: Number, stroke: Int? = null) = GradientDrawable().apply {
        setColor(color)
        cornerRadius = dp(radius).toFloat()
        if (stroke != null) setStroke(dp(1.5), stroke)
    }

    private fun pressable(d: GradientDrawable, on: Int) =
        RippleDrawable(ColorStateList.valueOf(on and 0xFFFFFF or 0x33000000), d, null)

    fun label(s: CharSequence, size: Number = 15, color: Int = text, face: Typeface = medium) = TextView(c).apply {
        text = s
        setTextSize(TypedValue.COMPLEX_UNIT_SP, size.toFloat())
        setTextColor(color)
        typeface = face
        includeFontPadding = false
        setLineSpacing(0f, 1.15f)
    }

    fun digits(size: Number) = label("", size, face = bold).apply { fontFeatureSettings = "tnum"; maxLines = 1 }

    fun sp(v: Number) = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, v.toFloat(), c.resources.displayMetrics)

    enum class Kind { MAIN, OUTLINE, CHIP, ALERT, PLAIN }

    fun button(s: CharSequence, kind: Kind, click: () -> Unit) = Button(c).apply {
        text = s
        isAllCaps = false
        stateListAnimator = null
        typeface = bold
        includeFontPadding = false
        setTextSize(TypedValue.COMPLEX_UNIT_SP, 15f)
        minWidth = 0; minimumWidth = 0
        minHeight = dp(44); minimumHeight = dp(44)
        setPadding(dp(16), dp(6), dp(16), dp(6))
        paint(this, kind)
        setOnClickListener { click() }
    }

    fun paint(b: Button, kind: Kind) {
        val back = when (kind) { Kind.MAIN -> accent; Kind.ALERT -> warm; Kind.CHIP -> bg; Kind.OUTLINE, Kind.PLAIN -> Color.TRANSPARENT }
        val on = when (kind) { Kind.MAIN, Kind.ALERT -> Proto.onColor(back); else -> text }
        b.setTextColor(on)
        b.background = pressable(round(back, 22, if (kind == Kind.OUTLINE) muted else null), on)
    }

    fun icon(res: Int, description: Int, click: () -> Unit) = ImageButton(c).apply {
        setImageResource(res)
        imageTintList = ColorStateList.valueOf(this@Look.text)
        contentDescription = c.getString(description)
        background = pressable(round(Color.TRANSPARENT, 24), this@Look.text)
        layoutParams = LinearLayout.LayoutParams(dp(48), dp(48))
        setOnClickListener { click() }
    }

    @Suppress("DEPRECATION", "UseSwitchCompatOrMaterialCode")
    fun toggle(): Switch = Switch(c).apply {
        fun states(on: android.graphics.drawable.Drawable, off: android.graphics.drawable.Drawable) = StateListDrawable().apply {
            addState(intArrayOf(android.R.attr.state_checked), on)
            addState(intArrayOf(), off)
        }
        // LayerDrawable, nie InsetDrawable: tego drugiego Switch „prostuje” o margines i kółko wychodzi za duże.
        fun thumb(color: Int) = LayerDrawable(arrayOf(round(color, 9).apply { setSize(dp(18), dp(18)) })).apply { setLayerInset(0, dp(4), dp(4), dp(4), dp(4)) }
        thumbDrawable = states(thumb(Proto.onColor(accent)), thumb(muted))
        trackDrawable = states(round(accent, 13).apply { setSize(dp(46), dp(26)) }, round(bg, 13, muted).apply { setSize(dp(46), dp(26)) })
        switchMinWidth = dp(46)
        background = null
        text = null
        minHeight = dp(44)
    }

    /** Wiersz: opis i przełącznik; dotknięcie całego wiersza przełącza. */
    fun toggleRow(s: CharSequence, sw: Switch): LinearLayout = row().apply {
        addView(label(s).apply { importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO }, grow())
        sw.contentDescription = s
        addView(sw)
        setOnClickListener { if (sw.isEnabled) sw.performClick() }
        importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO
    }

    fun row() = LinearLayout(c).apply { gravity = Gravity.CENTER_VERTICAL }
    fun column() = LinearLayout(c).apply { orientation = LinearLayout.VERTICAL }
    fun card(vertical: Boolean = true) = (if (vertical) column() else row()).apply {
        background = round(card, 18)
        setPadding(dp(16), dp(12), dp(16), dp(12))
    }

    fun grow() = LinearLayout.LayoutParams(0, WRAP_CONTENT, 1f)
    fun wide(top: Int = 0) = LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT).apply { topMargin = dp(top) }
    fun wrap(left: Int = 0, top: Int = 0) = LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply { leftMargin = dp(left); topMargin = dp(top) }

    /** Kolory pasków systemowych i odsunięcie treści od nich, wycięcia i klawiatury. */
    @Suppress("DEPRECATION")
    fun dress(a: Activity, root: View) {
        val w = a.window
        w.decorView.setBackgroundColor(bg)
        root.setBackgroundColor(bg)
        if (Build.VERSION.SDK_INT < 35) { w.statusBarColor = bg; w.navigationBarColor = bg }
        if (Build.VERSION.SDK_INT >= 30) {
            w.setDecorFitsSystemWindows(false)
            val bars = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS or WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS
            w.decorView.windowInsetsController?.setSystemBarsAppearance(if (light) bars else 0, bars)
            root.setOnApplyWindowInsetsListener { v, i ->
                val p = i.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout() or WindowInsets.Type.ime())
                v.setPadding(p.left, p.top, p.right, p.bottom)
                WindowInsets.CONSUMED
            }
        } else {
            w.decorView.systemUiVisibility = if (light) View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR or View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR else 0
            root.fitsSystemWindows = true
        }
    }

    val dialogTheme = if (light) android.R.style.Theme_DeviceDefault_Light_Dialog_Alert else android.R.style.Theme_DeviceDefault_Dialog_Alert

    fun dialog(a: Activity): AlertDialog.Builder = AlertDialog.Builder(a, dialogTheme)

    /** Okno z jednym polem tekstowym. */
    fun ask(a: Activity, title: CharSequence, hint: Int, value: String, type: Int, done: (String) -> Unit) {
        val d = dialog(a).setTitle(title)
        val input = EditText(d.context).apply { inputType = if (type == InputType.TYPE_CLASS_NUMBER) type else InputType.TYPE_CLASS_TEXT or type; setHint(hint); setText(value); isSingleLine = true }
        val box = FrameLayout(d.context).apply { setPadding(dp(20), dp(8), dp(20), 0); addView(input) }
        d.setView(box).setNegativeButton(R.string.cancel, null).setPositiveButton(R.string.save) { _, _ -> done(input.text.toString()) }.show()
    }

    fun askPassword(a: Activity, dev: Device, done: () -> Unit) =
        ask(a, a.getString(R.string.password_for, dev.name), R.string.device_password, dev.password, InputType.TYPE_TEXT_VARIATION_PASSWORD) {
            dev.password = it
            done()
        }
}
