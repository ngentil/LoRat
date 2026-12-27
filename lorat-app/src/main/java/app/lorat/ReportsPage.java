package app.lorat;

import android.widget.LinearLayout;
import android.widget.TextView;

import org.json.JSONArray;
import org.json.JSONObject;

/** Full reports: everything each peer can say about itself, asked for over LoRat every so often. The board does the asking and keeps a day of them. */
final class ReportsPage extends LivePage {
    private static final int MOST = 4;                       // a TX has up to 4 RXs
    private volatile JSONObject last;
    private final JSONObject[] days = new JSONObject[MOST];
    private volatile String err;
    private volatile JSONObject todo;                        // a question to send next

    ReportsPage(MainActivity a) { super(a); }

    @Override void build() {
        ((android.widget.ScrollView) a.page.getParent()).scrollTo(0, 0);
        a.title("Reports");
        TextView top = a.text(a.card(), "Reading the board…", 14, false);
        LinearLayout[] cards = new LinearLayout[MOST];
        TextView[] names = new TextView[MOST], now = new TextView[MOST], day = new TextView[MOST];
        for (int i = 0; i < MOST; i++) {
            cards[i] = a.card();
            names[i] = a.text(cards[i], "", 16, true); now[i] = a.text(cards[i], "", 14, false); day[i] = a.text(cards[i], "", 14, false);
            cards[i].setVisibility(android.view.View.GONE);
        }
        LinearLayout l = a.list();
        a.row(l, "Ask now", "One from every board that's locked. Slow mode takes about half a minute each", v -> put(false, 0));
        a.row(l, "How often", "Off, or every 15 minutes to every 4 hours", v -> often());
        a.back(() -> new LoRat(a).show());
        work(() -> {
            long next = 0;
            while (running) {
                JSONObject q = todo;
                if (q != null || System.currentTimeMillis() >= next) {
                    todo = null;
                    try {
                        if (q != null) { JSONObject r = a.node.send(q, 5000); check(r); }
                        JSONObject r = a.node.send(new JSONObject().put("cmd", "lorat").put("do", "reports"), 5000);
                        if (check(r)) {
                            JSONArray b = r.optJSONArray("boards");
                            for (int i = 0; b != null && i < b.length() && i < MOST; i++)
                                days[i] = b.optJSONObject(i).optInt("kept") < 2 ? null
                                        : a.node.send(new JSONObject().put("cmd", "lorat").put("do", "reports").put("day", true).put("node", b.optJSONObject(i).optString("node")), 5000);
                            last = r;
                        }
                    } catch (Exception e) { err = String.valueOf(e.getMessage()); }
                    next = System.currentTimeMillis() + 5000;
                }
                sleep(100);
            }
        });
        every(500, () -> {
            JSONObject r = last;
            if (r == null) { if (err != null) top.setText(err); return; }
            int m = r.optInt("every_min");
            top.setText((m > 0 ? "This board asks every " + every(m) : "Off. Nothing is asked for unless you tap Ask now")
                    + (r.optBoolean("asking") ? ". Asking now…" : r.has("next_s") ? ". Next in " + LoRatText.took(r.optLong("next_s")) : "") + (err != null ? "\n" + err : ""));
            JSONArray b = r.optJSONArray("boards");
            for (int i = 0; i < MOST; i++) {
                JSONObject x = b == null ? null : b.optJSONObject(i);
                cards[i].setVisibility(x == null ? android.view.View.GONE : android.view.View.VISIBLE);
                if (x == null) continue;
                names[i].setText(name(x.optString("node")));
                now[i].setText(LoRatText.report(x, m));
                String d = LoRatText.reportDay(days[i]);
                day[i].setText(d.isEmpty() ? "" : "\n" + d);
            }
        });
    }

    private static String every(int m) { return m % 60 == 0 ? m == 60 ? "hour" : m / 60 + " hours" : m + " minutes"; }

    private boolean check(JSONObject r) {
        if (r == null) { err = "No answer from the board."; return false; }
        if (!r.optBoolean("ok")) { String e = r.optString("error"); err = e.contains("do is") || e.contains("unknown") ? "This board needs newer firmware for reports" : e; return false; }
        err = null;
        return true;
    }

    private void put(boolean set, int min) {
        if (LinkCheck.inUse(a)) return;
        try {
            todo = set ? new JSONObject().put("cmd", "set").put("lorat", new JSONObject().put("report_min", min))
                    : new JSONObject().put("cmd", "lorat").put("do", "reports").put("now", true);
        } catch (Exception e) { err = e.getMessage(); }
    }

    private void often() {
        int[] min = {0, 15, 30, 60, 240};
        String[] items = {"Off", "Every 15 minutes", "Every 30 minutes", "Every hour", "Every 4 hours"};
        new android.app.AlertDialog.Builder(a).setTitle("Ask every board for a report").setItems(items, (d, w) -> put(true, min[w])).show();
    }

    private String name(String nid) {
        JSONObject g = a.store.groupOf(nid), bd = g == null ? null : Store.boardIn(g, nid);
        return bd != null ? bd.optString("name") : nid;
    }
}
