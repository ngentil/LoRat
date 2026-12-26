package app.lorat;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RadialGradient;
import android.graphics.Shader;
import android.os.SystemClock;
import android.util.TypedValue;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.TextView;

/**
 * "What the light means": every status light pattern, animated exactly as the board shows it
 * (firmware/src/lorat.cpp, lightNow and lightShow), with what it means and what to do. Steady green is locked. Anything that moves isn't:
 * blue = looking, orange = lock dropped, purple = not set up, red = fault, white = traffic.
 * Self-contained (plain Android), so the rider app carries a copy of this file.
 */
final class Lights {
    private Lights() {}

    static final int GREEN = 0xFF22C55E, BLUE = 0xFF3B82F6, ORANGE = 0xFFF97316, PURPLE = 0xFFA855F7, RED = 0xFFEF4444, WHITE = 0xFFF1F5F9;

    /** What colour the light is at time t (ms), or 0 for off. */
    interface Pattern { int at(long t); }

    static final class Row {
        final String group, id, name, means;   // id = what the board calls it ("light" in its answers)
        final Pattern p;
        Row(String group, String id, String name, String means, Pattern p) {
            this.group = group; this.id = id; this.name = name; this.means = means; this.p = p;
        }
    }

    static Row row(String id) { for (Row r : ROWS) if (r.id.equals(id)) return r; return null; }

    private static boolean doubleFlash(long t, long period, long len) {
        long x = t % period;
        return x < len || (x >= 2 * len && x < 3 * len);
    }

    static final Row[] ROWS = {
        new Row("Locked", "locked", "Green, steady", "Locked. The two boards hear each other, both ways.",
                t -> GREEN),
        new Row(null, "msg", "White, quick flash", "A message just came in from the other board. It shows over the green, blue and orange ones.",
                t -> { long x = t % 2000; return x >= 1300 && x < 1450 ? WHITE : GREEN; }),
        new Row("Getting a lock", "looking", "Blue, 1 second on, 1 second off", "Looking for the other board. In slow mode this can take several minutes. "
                + "Check the other board has power, and is on the same channel and mode.",
                t -> t % 2000 < 1000 ? BLUE : 0),
        new Row(null, "half", "Blue and green in turn", "It has heard the other board, and is waiting for proof that the other board hears it. Nearly there.",
                t -> t % 1000 < 500 ? GREEN : BLUE),
        new Row(null, "dropped", "Orange, fast flashing", "The lock dropped, and it's trying to get it back. Check the other board has power and is in range.",
                t -> t % 300 < 150 ? ORANGE : 0),
        new Row(null, "restarting", "White, a short blink each second", "Counting down to a restart that the app or the other board asked for.",
                t -> t % 1000 < 300 ? WHITE : 0),
        new Row("Setting up", "unset", "Purple, 1 second on, 1 second off", "Not set up yet. Tap Set up this board in the app.",
                t -> t % 2000 < 1000 ? PURPLE : 0),
        new Row(null, "input", "Lights up with an input", "The app is watching this board's inputs while you set them up. It shows the colour of the one that's on.",
                t -> t % 3000 < 900 ? GREEN : 0),
        new Row(null, "find", "White, fast flashing", "Someone tapped Blink in the app to find this board. It stops by itself.",
                t -> t % 200 < 100 ? WHITE : 0),
        new Row("Needs a look", "radio", "Red, 1 second on, 1 second off", "The radio didn't start. Press RST. Still red? Reinstall the firmware. LoRat needs an ESP32-S3 N16R8.",
                t -> t % 2000 < 1000 ? RED : 0),
        new Row(null, "hot", "Red, double flash", "The chip is too hot, so it has stopped sending. Put it somewhere cooler, or turn the TX power down. It carries on by itself.",
                t -> doubleFlash(t, 2000, 150) ? RED : 0),
        new Row(null, "off", "No light", "No power, or the board is stuck in the chip's installer, which can happen when it gets power. Press RST. "
                + "Still nothing? Reinstall the firmware. The app also turns the light off for a moment during setup.",
                t -> 0),
    };

    /** An animated LED: a lit dot with a soft glow. */
    static final class LedView extends View {
        private final Pattern p;
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final float d;
        private final long start = SystemClock.uptimeMillis();

        LedView(Context c, Pattern p) {
            super(c);
            this.p = p;
            d = c.getResources().getDisplayMetrics().density;
        }

        @Override protected void onMeasure(int w, int h) {
            setMeasuredDimension((int) (48 * d), (int) (48 * d));
        }

        @Override protected void onDraw(Canvas cv) {
            long now = SystemClock.uptimeMillis() - start;
            int col = p.at(now);
            float cy = getHeight() / 2f, cx = getWidth() / 2f, r = 9 * d;
            if (col != 0) {
                paint.setShader(new RadialGradient(cx, cy, r * 2.4f, (col & 0x00FFFFFF) | 0x70000000, col & 0x00FFFFFF, Shader.TileMode.CLAMP));
                cv.drawCircle(cx, cy, r * 2.4f, paint);
                paint.setShader(null);
            }
            paint.setColor(col != 0 ? col : 0xFF2A2A2E);
            cv.drawCircle(cx, cy, r, paint);
            paint.setColor(0x55FFFFFF);
            cv.drawCircle(cx - r * 0.35f, cy - r * 0.35f, r * 0.28f, paint);
            postInvalidateOnAnimation();
        }
    }

    /** Fills `parent` with every pattern, sorted by whether anything needs doing. */
    static void fill(LinearLayout parent, int textColor, int dimColor) { fill(parent, textColor, dimColor, null); }

    /** The same, with the one the board is showing right now boxed and marked (null = not known). */
    static void fill(LinearLayout parent, int textColor, int dimColor, String now) { fill(parent, textColor, dimColor, now, "currently in this mode", null); }

    /** The same, with the box saying whose light it is (`label`), and a note under it (`extra`, or null). */
    static void fill(LinearLayout parent, int textColor, int dimColor, String now, String label, String extra) {
        Context c = parent.getContext();
        float d = c.getResources().getDisplayMetrics().density;
        for (Row r : ROWS) {
            if (r.group != null) {
                TextView g = text(c, r.group, 18, true, r.group.startsWith("Needs") ? 0xFFF0B35A : textColor);
                g.setPadding(0, (int) ((r == ROWS[0] ? 0 : 20) * d), 0, (int) (4 * d));
                parent.addView(g);
            }
            boolean it = r.id.equals(now);
            parent.addView(view(c, r, textColor, dimColor, it ? label : null, it ? extra : null));
        }
        TextView one = text(c, "Boards with a one-colour light use the same flashes: double flash = working, 1 second on and off = not set up, fast = lost its peer, three quick flashes = a peer hasn't come back, solid = failed.", 13, false, dimColor);
        one.setPadding(0, (int) (14 * d), 0, 0);
        parent.addView(one);
    }

    /** One pattern: the light, what you see, what it means. */
    static LinearLayout view(Context c, Row r, int textColor, int dimColor, boolean now) {
        return view(c, r, textColor, dimColor, now ? "currently in this mode" : null, null);
    }

    /** One pattern, boxed and marked with `label` when it's the one showing (null = not). */
    static LinearLayout view(Context c, Row r, int textColor, int dimColor, String label, String extra) {
        boolean now = label != null;
        float d = c.getResources().getDisplayMetrics().density;
        LinearLayout row = new LinearLayout(c);
        row.setPadding(0, (int) (7 * d), (int) (10 * d), (int) (9 * d));
        row.addView(new LedView(c, r.p));
        LinearLayout t = new LinearLayout(c);
        t.setOrientation(LinearLayout.VERTICAL);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1);
        lp.leftMargin = (int) (8 * d);
        lp.topMargin = (int) (3 * d);
        row.addView(t, lp);
        if (now) t.addView(text(c, label, 13, true, 0xFFF0C48A));
        t.addView(text(c, r.name, 16, true, textColor));
        t.addView(text(c, r.means, 14, false, dimColor));
        if (extra != null) t.addView(text(c, extra, 13, false, dimColor));
        if (now) {
            android.graphics.drawable.GradientDrawable box = new android.graphics.drawable.GradientDrawable();
            box.setColor(0x1AD9A35B);
            box.setCornerRadius(8 * d);
            box.setStroke((int) Math.max(1, d), 0xB3D9A35B);
            row.setBackground(box);
        }
        return row;
    }

    private static TextView text(Context c, String s, int sp, boolean bold, int color) {
        TextView t = new TextView(c);
        t.setText(s);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
        t.setTextColor(color);
        if (bold) t.setTypeface(android.graphics.Typeface.create("sans-serif-medium", android.graphics.Typeface.NORMAL));
        return t;
    }
}
