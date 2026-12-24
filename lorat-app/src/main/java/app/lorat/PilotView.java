package app.lorat;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.os.SystemClock;
import android.view.View;

/** PilotArt on the screen, moving. */
final class PilotView extends View implements PilotArt.Pen {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path path = new Path();
    private final float d;
    private PilotArt.State state = new PilotArt.State();
    private long at;           // when state was read
    private Canvas cv;

    PilotView(Context c) {
        super(c);
        d = c.getResources().getDisplayMetrics().density;
        setContentDescription("A lighthouse. Its beam sweeps while the board looks for its partner, and stops on the other lighthouse once it hears it.");
    }

    void set(PilotArt.State s) { state = s; at = SystemClock.uptimeMillis(); invalidate(); }

    @Override protected void onMeasure(int w, int h) { setMeasuredDimension(MeasureSpec.getSize(w), Math.round(PilotArt.HEIGHT * d)); }

    @Override protected void onDraw(Canvas c) {
        cv = c;
        long now = SystemClock.uptimeMillis(), gone = now - at;
        PilotArt.State s = state;
        long sent = s.sentAgo, tone = s.toneAgo;
        s.sentAgo = sent + gone; s.toneAgo = tone + gone;      // time goes on between readings
        c.save();
        c.clipRect(0, 0, getWidth(), getHeight());
        c.scale(d, d);
        PilotArt.draw(this, getWidth() / d, now, s);
        c.restore();
        s.sentAgo = sent; s.toneAgo = tone;
        postInvalidateDelayed(33);
    }

    @Override public void line(float x1, float y1, float x2, float y2, float wide, int colour) {
        paint.setStyle(Paint.Style.STROKE); paint.setStrokeWidth(wide); paint.setColor(colour);
        cv.drawLine(x1, y1, x2, y2, paint);
    }

    @Override public void circle(float x, float y, float r, float wide, int colour) {
        paint.setStyle(wide > 0 ? Paint.Style.STROKE : Paint.Style.FILL); paint.setStrokeWidth(wide); paint.setColor(colour);
        cv.drawCircle(x, y, r, paint);
    }

    @Override public void shape(int colour, float... xy) {
        path.rewind();
        path.moveTo(xy[0], xy[1]);
        for (int i = 2; i < xy.length; i += 2) path.lineTo(xy[i], xy[i + 1]);
        path.close();
        paint.setStyle(Paint.Style.FILL); paint.setColor(colour);
        cv.drawPath(path, paint);
    }

    @Override public void text(String s, float x, float y, float size, int align, int colour) {
        paint.setStyle(Paint.Style.FILL); paint.setColor(colour); paint.setTextSize(size); paint.setTypeface(Cine.MONO);
        paint.setTextAlign(align < 0 ? Paint.Align.LEFT : align > 0 ? Paint.Align.RIGHT : Paint.Align.CENTER);
        cv.drawText(s, x, y, paint);
    }
}
