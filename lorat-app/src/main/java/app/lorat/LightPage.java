package app.lorat;

import android.view.View;
import android.widget.LinearLayout;
import android.widget.TextView;

import org.json.JSONObject;

/** What the board's status light means. With a board connected, it says which one it's showing right now. */
class LightPage extends LivePage {
    private volatile JSONObject me;
    private volatile boolean asked;

    LightPage(MainActivity a) { super(a); }

    @Override void build() {
        ((android.widget.ScrollView) a.page.getParent()).scrollTo(0, 0);
        final boolean board = a.info != null && a.node != null;
        a.title("What the light means");
        a.back(() -> { if (a.info != null && a.node != null) new BoardHome(a, BoardHome.TROUBLE).show(); else a.home(); });
        a.text(a.page, "Match the colour and the flash to the light on the board.", 14, false).setAlpha(0.75f);
        final TextView say = board ? a.text(a.page, "Asking the board what it's showing…", 13, false) : null;
        if (say != null) say.setTextColor(Cine.DIM);
        final LinearLayout all = a.card();
        Lights.fill(all, Cine.TEXT, Cine.DIM);
        if (!board) return;
        nightCard();
        final String[] shown = {"?"};
        every(200, () -> {
            JSONObject m = me;
            String now = m == null ? null : m.optString("light"), next = m == null ? "" : m.optString("light_next");
            String key = now + "|" + next + "|" + asked;
            if (key.equals(shown[0])) return;
            shown[0] = key;
            Lights.Row r = now == null ? null : Lights.row(now);
            // No card at the top: the board's light is the one boxed in the list, with its name.
            say.setVisibility(r == null ? View.VISIBLE : View.GONE);
            if (r == null) say.setText(!asked ? "Asking the board what it's showing…" : "Update this board's firmware to see what its light is showing right now.");
            String label, extra = null;
            if (m != null && m.optBoolean("no_light")) label = name() + " has no light. This is what it would be showing";
            else label = name() + " is showing this now";
            Lights.Row n = Lights.row(next);
            if (r != null && n != null) extra = "When the phone's gone and Bluetooth is off: " + n.name.toLowerCase(java.util.Locale.ROOT) + "."
                    + (next.equals("plain") ? " Encryption is off." : next.equals("missing") ? " A peer hasn't come back." : "");
            if (r != null && m.optBoolean("one_colour")) extra = (extra == null ? "" : extra + " ") + "Its light only has one colour, so go by the flash.";
            all.removeAllViews();
            Lights.fill(all, Cine.TEXT, Cine.DIM, r == null ? null : now, label, extra);
        });
        work(() -> {
            while (running) {
                try {
                    JSONObject r = a.node.poll(new JSONObject().put("cmd", "partners"), a.viaBle() ? 3000 : 1200), m = r == null ? null : r.optJSONObject("me");
                    if (r != null) { me = m != null && m.has("light") ? m : null; asked = true; }
                } catch (Exception ignored) {}
                for (int i = 0; i < 16 && running; i++) sleep(50);
            }
        });
    }

    /** When the board's light is dim. Older firmware doesn't say, and gets no card. */
    private void nightCard() {
        final JSONObject cfg = a.info.optJSONObject("config"), led = cfg == null ? null : cfg.optJSONObject("led");
        if (led == null || !led.has("night_from")) return;
        final int f0 = led.optInt("night_from"), t0 = led.optInt("night_to");
        final LinearLayout c = a.card();
        a.text(c, "Night light", 15, true);
        a.text(c, f0 == t0 ? "Always at full brightness." : "Dim from " + Rules.clock(f0) + " to " + Rules.clock(t0) + ". Give the same time twice to never dim it.", 13, false).setTextColor(Cine.DIM);
        a.text(c, "It needs the time, which this phone gives it each time you connect. Boards pass the time on to each other.", 13, false).setTextColor(Cine.DIM);
        final android.widget.EditText from = a.edit(c, Rules.clock(f0), "Dim from (like 8:00 PM)");
        final android.widget.EditText to = a.edit(c, Rules.clock(t0), "Until (like 7:00 AM)");
        a.button(c, "Save", v -> {
            final int f = Rules.parseClock(from.getText().toString()), t = Rules.parseClock(to.getText().toString());
            if (f < 0 || t < 0) { a.failed("Give the times like 8:00 PM."); return; }
            new Thread(() -> {
                String bad = null;
                try {
                    JSONObject r = a.node.send(new JSONObject().put("cmd", "light").put("night_from", f).put("night_to", t), 2000);
                    if (r == null || !r.optBoolean("ok")) bad = r == null ? "The board didn't answer. Try again." : r.optString("error", "The board didn't take it.");
                    else led.put("night_from", f).put("night_to", t);
                } catch (Exception x) { bad = x.getMessage(); }
                final String why = bad;
                ui.post(() -> { if (why != null) a.failed(why); else if (running) show(); });
            }).start();
        });
    }

    private String name() {
        String node = a.info.optString("node");
        JSONObject g = a.store.groupOf(node), b = g == null ? null : Store.boardIn(g, node);
        return b == null || b.optString("name").isEmpty() ? "Board " + node : b.optString("name");
    }
}
