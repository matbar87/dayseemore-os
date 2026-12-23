package io.github.matbar87.dayseemore

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RectF
import android.view.GestureDetector
import android.view.MotionEvent
import android.view.View

/** Podgląd ekranu urządzenia w czarnej ramce. Przesunięcie palcem w bok zmienia ekran. */
@SuppressLint("ViewConstructor")
class Preview(context: Context, private val look: Look, private val turn: (Int) -> Unit) : View(context) {
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
    private var bitmap: Bitmap? = null
    private val box = RectF()

    fun show(p: Proto.Picture) {
        val old = bitmap
        bitmap = Bitmap.createBitmap(p.argb, p.width, p.height, Bitmap.Config.ARGB_8888)
        if (old?.height != p.height) requestLayout()
        invalidate()
    }

    /** Obraz ma proporcje widocznej części ekranu (bez linii zasłoniętych przez obudowę). */
    override fun onMeasure(w: Int, h: Int) {
        val side = minOf(MeasureSpec.getSize(w), look.dp(264))
        val edges = 2 * look.dp(EDGE)
        val p = bitmap
        setMeasuredDimension(side, if (p == null) side else edges + (side - edges) * p.height / p.width)
    }

    override fun onDraw(canvas: Canvas) {
        val edge = look.dp(EDGE).toFloat()
        box.set(0f, 0f, width.toFloat(), height.toFloat())
        paint.color = Color.BLACK
        canvas.drawRoundRect(box, look.dp(20).toFloat(), look.dp(20).toFloat(), paint)
        box.inset(edge, edge)
        bitmap?.let { canvas.drawBitmap(it, null, box, paint) }
    }

    private val gestures = GestureDetector(context, object : GestureDetector.SimpleOnGestureListener() {
        override fun onDown(e: MotionEvent) = true
        override fun onFling(a: MotionEvent?, b: MotionEvent, vx: Float, vy: Float): Boolean {
            if (Math.abs(vx) < Math.abs(vy)) return false
            turn(if (vx < 0) 1 else -1)
            return true
        }
    })

    @SuppressLint("ClickableViewAccessibility")  // to samo robią przyciski obok podglądu
    override fun onTouchEvent(e: MotionEvent): Boolean = gestures.onTouchEvent(e) || super.onTouchEvent(e)

    private companion object { const val EDGE = 10 }
}
