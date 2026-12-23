package app.lorat;

import android.animation.ValueAnimator;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.location.Location;
import android.location.LocationManager;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.Spinner;
import android.widget.TextView;

import org.json.JSONObject;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * LoRat's own pages: the link (partners, signal, ping, status, time, roll call, messages, settings), the link, range and long tests,
 * the heat map, Compare with ESP-NOW, the loudness test, and the hold-to-accept pages (installing, letting LoRat switch outputs).
 * The board does the radio; these pages send it {"cmd":"lorat","do":...} over USB and read the answers.
 */
final class LoRat extends LivePage {
    static final String ONLY_N16R8 = LoRatText.ONLY_N16R8, GOING_BACK = LoRatText.GOING_BACK;

    static boolean running(JSONObject info) { return LoRatText.running(info); }

    static String otherFirmware(String fw) { return LoRatText.otherFirmware(fw); }

    /** The Board menu row's line. */
    static String line(JSONObject info) { return "Partners, signal, ping, messages and power"; }

    private static final int MAIN = 0, LINK = 1, RANGE = 2, LONG = 3, COMPARE = 4, LOUD = 5, WIPE = 6, SWITCH = 7;
    private int mode = MAIN;
    private Runnable afterWipe;
    private volatile JSONObject link;          // the board's "lorat" object, from {"cmd":"partners"}
    private volatile String said = "";          // the last tool's result, in words
    private volatile boolean toolBusy;
    private int pick;                           // which partner the tools talk to
    private final List<double[]> rows = new ArrayList<>();
    private volatile JSONObject runNow;

    LoRat(MainActivity a) { super(a); }

    void linkTest() { mode = LINK; show(); }

    void rangeTest() { a.withGps(() -> { mode = RANGE; show(); }); }

    void longTest() { mode = LONG; show(); }

    void compare() { mode = COMPARE; show(); }

    void loudness() { mode = LOUD; show(); }

    /** The red page before installing: hold for three seconds, then {@code go} runs. */
    void wipeWarning(Runnable go) { afterWipe = go; mode = WIPE; show(); }

    @Override
    void build() {
        switch (mode) {
            case LINK: buildLinkTest(); break;
            case RANGE: buildRun(true); break;
            case LONG: buildRun(false); break;
            case COMPARE: buildCompare(); break;
            case LOUD: buildLoudness(); break;
            case WIPE: buildWipe(); break;
            case SWITCH: buildSwitch(); break;
            default: buildMain(); break;
        }
    }

    // ================= talking to the board =================

    /** One-off jobs on the main page run beside its reading loop (work() would stop that). The board takes one command at a time. */
    private void bg(Runnable r) {
        new Thread(() -> { try { r.run(); } catch (Exception e) { said = "Stopped: " + e.getMessage(); toolBusy = false; } }).start();
    }

    private JSONObject cmd(String... kv) throws Exception {
        JSONObject c = new JSONObject();
        for (int i = 0; i + 1 < kv.length; i += 2) c.put(kv[i], kv[i + 1]);
        return c;
    }

    private JSONObject ask(JSONObject c, int ms) {
        try {
            JSONObject r = a.node.poll(c, ms);
            return r == null ? new JSONObject().put("error", "The board didn't answer") : r;
        } catch (Exception e) {
            try { return new JSONObject().put("error", "The board didn't answer: " + e.getMessage()); } catch (Exception x) { return null; }
        }
    }

    private static String err(JSONObject r) { return r == null ? "The board didn't answer" : r.optString("error"); }

    private String node() {
        String[] ps = LoRatText.partners(link);
        return ps.length == 0 ? "" : ps[Math.min(pick, ps.length - 1)];
    }

    private void readLink() {
        try {
            JSONObject r = ask(cmd("cmd", "partners"), 3000);
            if (r != null && r.optJSONObject("lorat") != null) link = r.optJSONObject("lorat");
        } catch (Exception ignored) {}
    }

    /** Sends one LoRat message and waits for how it ended. Runs on the worker. */
    private JSONObject tool(String what, String... extra) {
        try {
            JSONObject c = cmd("cmd", "lorat", "do", what);
            String n = node();
            if (!n.isEmpty()) c.put("node", n);
            for (int i = 0; i + 1 < extra.length; i += 2) c.put(extra[i], extra[i + 1]);
            JSONObject r = ask(c, 5000);
            if (!err(r).isEmpty()) return new JSONObject().put("error", err(r));
            boolean slow = link != null && link.optBoolean("slow");
            int most = slow ? 180 : 40;                                 // seconds: five tries and their gaps fit well inside this
            long until = System.currentTimeMillis() + most * 1000L;
            while (running && System.currentTimeMillis() < until) {
                sleep(300);
                JSONObject g = ask(cmd("cmd", "lorat", "do", "result"), slow ? 15000 : 4000);   // it can be busy reading a message
                if (!err(g).isEmpty()) return g;
                if (!g.optBoolean("waiting") && g.has("result")) return g;
            }
            return new JSONObject().put("error", "No result from the board in " + most + " seconds");
        } catch (Exception e) {
            try { return new JSONObject().put("error", String.valueOf(e.getMessage())); } catch (Exception x) { return null; }
        }
    }

    private void runTool(String label, String what, String... extra) {
        if (toolBusy) { a.toastPage("Wait for the last one to finish"); return; }
        toolBusy = true;
        said = label + ": sending…";
        bg(() -> {
            JSONObject r = tool(what, extra);
            said = label + ": " + (!err(r).isEmpty() ? err(r) : LoRatText.result(r));
            toolBusy = false;
            readLink();
        });
    }

    // ================= the main page =================

    private void buildMain() {
        a.title("LoRat");
        TextView top = a.text(a.card(), "Reading the board…", 14, false);
        a.sub("Partners");
        LinearLayout parts = a.card();
        TextView partsText = a.text(parts, "", 14, false);

        a.sub("Send");
        LinearLayout tools = a.card();
        TextView result = a.text(tools, "", 14, true);
        a.button(tools, "Ping", v -> runTool("Ping", "ping"));
        a.button(tools, "Signal both ways", v -> runTool("Signal", "signal"));
        a.button(tools, "Status", v -> runTool("Status", "status"));
        a.button(tools, "Time", v -> runTool("Time", "time"));
        a.button(tools, "Roll call", v -> rollCall());
        EditText msg = a.edit(tools, "", "A short message, up to 63 letters");
        a.button(tools, "Send the message", v -> {
            String t = msg.getText().toString().trim();
            if (t.isEmpty() || t.length() > 63) { a.toastPage("Type 1 to 63 letters"); return; }
            runTool("Message", "send", "text", t);
        });

        a.sub("Settings");
        LinearLayout set = a.list();
        a.row(set, "Power", "Starts low. Goes up 2 dB at a time, with a warning", v -> powerPage());
        a.row(set, "Speed", "Normal, or slow for more range. Both boards must match", v -> speedPage());
        a.row(set, "Listening gain", "How hard this board listens. Turn it down if the boards are close together", v -> gainPage());
        a.row(set, "Channel", "2402 to 2449 MHz, not near 2440", v -> channelPage());
        a.row(set, "Dummy messages", "Sends now and then when there's nothing to say, so quiet times don't stand out", v -> dummyPage());
        a.row(set, "Let LoRat switch outputs", "Off until you turn it on for this RX", v -> {
            if (link != null && link.optBoolean("switch")) a.confirm("Stop LoRat switching outputs?", "Its outputs go off and stay off.", () -> setLoRat("switch", false, null));
            else { mode = SWITCH; show(); }
        });
        a.row(set, "Loudness test", "Bench test 1, step by step", v -> loudness());
        a.row(set, "Share the board's numbers", "Partners, counters, how busy the chip is", v -> shareStats());
        a.back(a::boardPage);

        work(() -> { while (running) { readLink(); sleep(2000); } });
        every(500, () -> {
            JSONObject l = link;
            result.setText(said);
            if (l == null) return;
            String s = (l.optBoolean("radio") ? "Radio on" : l.optBoolean("psram") ? "The radio didn't start" : "No PSRAM: LoRat needs an ESP32-S3 N16R8")
                    + ". " + l.optLong("khz") / 1000.0 + " MHz, " + l.optInt("dbm") + " dBm" + (l.optInt("boost") > 0 ? " + boost " + l.optInt("boost") : "") + (l.optBoolean("slow") ? ", slow" : "") + ". Chip " + l.optInt("temp_x10") / 10.0 + " °C"
                    + (l.optBoolean("too_hot") ? ", too hot to send" : "") + ".\nSwitch outputs: " + (l.optBoolean("switch") ? "on" : "off")
                    + (l.optInt("would_have_switched") > 0 ? " (it would have switched " + l.optInt("would_have_switched") + " times)" : "")
                    + ". Dummy messages: " + (l.optInt("dummy_s") > 0 ? "every " + l.optInt("dummy_s") + " s or so" : "off") + ".";
            if (!l.optBoolean("set_up")) s += "\nNot set up with a partner yet. Set up a group from the home page.";
            top.setText(s);
            StringBuilder b = new StringBuilder();
            org.json.JSONArray ps = l.optJSONArray("partners");
            for (int i = 0; ps != null && i < ps.length(); i++) {
                JSONObject p = ps.optJSONObject(i);
                b.append(i == pick ? "▶ " : "").append(name(p.optString("node"))).append(": ").append(LoRatText.partner(p)).append("\n\n");
            }
            partsText.setText(b.length() == 0 ? "None yet" : b.toString().trim());
        });
        parts.setOnClickListener(v -> {
            String[] ps = LoRatText.partners(link);
            if (ps.length < 2) return;
            pick = (pick + 1) % ps.length;
            a.toastPage("Tools now talk to " + name(ps[pick]));
        });
    }

    private String name(String node) {
        JSONObject g = a.store.groupOf(node);
        JSONObject b = g == null ? null : Store.boardIn(g, node);
        String n = b == null ? "" : b.optString("name");
        return n.isEmpty() ? "Board " + node : n;
    }

    private void rollCall() {
        if (toolBusy) { a.toastPage("Wait for the last one to finish"); return; }
        toolBusy = true;
        said = "Roll call…";
        bg(() -> {
            String[] ps = LoRatText.partners(link);
            StringBuilder b = new StringBuilder("Roll call:");
            int keep = pick;
            for (int i = 0; i < ps.length && running; i++) {
                pick = i;
                JSONObject r = tool("ping");
                b.append("\n").append(name(ps[i])).append(": ").append(!err(r).isEmpty() ? err(r) : LoRatText.result(r));
                said = b.toString();
            }
            pick = keep;
            if (ps.length == 0) said = "Roll call: no partners yet";
            toolBusy = false;
        });
    }

    private void setLoRat(String key, Object value, Runnable then) {
        bg(() -> {
            try {
                JSONObject l = new JSONObject().put(key, value);
                if (key.equals("switch") && Boolean.TRUE.equals(value)) l.put("untested_ok", true);
                JSONObject r = ask(new JSONObject().put("cmd", "set").put("lorat", l), 5000);
                String e = err(r);
                if (r != null && r.optJSONObject("lorat") != null) link = r.optJSONObject("lorat");
                ui.post(() -> { if (!e.isEmpty()) a.failed(e); else { a.toastPage("Saved on the board"); if (then != null) then.run(); } });
            } catch (Exception e) { ui.post(() -> a.failed(String.valueOf(e.getMessage()))); }
        });
    }

    private void powerPage() {
        int now = link == null ? 0 : link.optInt("dbm");
        String[] items = new String[LoRatText.MAX_DBM / LoRatText.STEP_DBM + 1];
        for (int i = 0; i < items.length; i++) items[i] = (i * LoRatText.STEP_DBM) + " dBm" + (i * LoRatText.STEP_DBM == now ? " (now)" : "");
        new android.app.AlertDialog.Builder(a).setTitle("Power (now " + now + " dBm)").setItems(items, (d, w) -> {
            int to = w * LoRatText.STEP_DBM;
            if (to <= now) setLoRat("dbm", to, null);
            else if (to > now + LoRatText.STEP_DBM) a.toastPage("Go up one step at a time: " + (now + LoRatText.STEP_DBM) + " dBm next");
            else a.confirm("Turn the power up?", LoRatText.powerUp(now, to), () -> setLoRat("dbm", to, null));
        }).show();
    }

    private void speedPage() {
        boolean slow = link != null && link.optBoolean("slow");
        String[] items = {"Normal" + (slow ? "" : " (now)"), "Slow: more range" + (slow ? " (now)" : "")};
        new android.app.AlertDialog.Builder(a).setTitle("Speed").setItems(items, (d, w) -> {
            if (w == 0) setLoRat("slow", false, null);
            else a.confirm("Use slow mode?", "Every tone lasts four times as long, so a weaker signal gets through. A command and its answer take about 2 seconds, and messages can be up to 23 letters.\n\nSet the other board to slow too, or they won't hear each other. Pair them at normal speed first: a first pairing in slow mode can take many minutes.", () -> setLoRat("slow", true, null));
        }).show();
    }

    private void gainPage() {
        int now = link == null ? 60 : link.optInt("gain", 60);
        int[] g = {40, 50, 60, 70, 76};
        String[] items = {"40: boards in the same room", "50", "60: normal", "70", "76: the most, for long range"};
        for (int i = 0; i < g.length; i++) if (g[i] == now) items[i] += " (now)";
        new android.app.AlertDialog.Builder(a).setTitle("Listening gain (now " + now + ")").setItems(items, (d, w) -> setLoRat("gain", g[w], null)).show();
    }

    private void channelPage() {
        EditText e = new EditText(a);
        e.setInputType(android.text.InputType.TYPE_CLASS_NUMBER | android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
        e.setText(link == null ? "" : String.valueOf(link.optLong("khz") / 1000.0));
        new android.app.AlertDialog.Builder(a).setTitle("Channel in MHz").setMessage("Both boards of a pair must use the same channel. Change the TX first, then each RX.")
                .setView(e).setPositiveButton("Save", (d, w) -> {
                    long khz;
                    try { khz = Math.round(Double.parseDouble(e.getText().toString()) * 1000); } catch (Exception x) { a.failed("Type a number like 2410"); return; }
                    String why = LoRatText.freqWhy(khz);
                    if (why != null) { a.failed(why); return; }
                    setLoRat("khz", khz, null);
                }).setNegativeButton("Cancel", null).show();
    }

    private void dummyPage() {
        String[] items = {"Off", "About every 30 seconds", "About every minute", "About every 5 minutes"};
        int[] secs = {0, 30, 60, 300};
        new android.app.AlertDialog.Builder(a).setTitle("Dummy messages").setItems(items, (d, w) -> setLoRat("dummy_s", secs[w], null)).show();
    }

    private void shareStats() {
        bg(() -> {
            StringBuilder b = new StringBuilder();
            for (String c : new String[]{"info", "partners", "stats", "selftest"}) {
                try { b.append(c).append(": ").append(ask(cmd("cmd", c), 4000)).append("\n"); } catch (Exception ignored) {}
            }
            Map<String, byte[]> f = new LinkedHashMap<>();
            f.put("lorat-board.txt", b.toString().getBytes(StandardCharsets.UTF_8));
            ui.post(() -> a.shareFiles(f, "LoRat board numbers", "The board's numbers. No keys are in it."));
        });
    }

    // ================= link test =================

    private void buildLinkTest() {
        a.title("Link test");
        LinearLayout c = a.card();
        a.text(c, "Sends 20 pings to " + (node().isEmpty() ? "the partner" : name(node())) + ", one after another. Each ping gets up to five tries.", 14, false);
        TextView out = a.text(c, "", 15, true);
        a.mainButton(c, "Start", v -> work(() -> {
            if (link == null) readLink();
            int first = 0, five = 0, none = 0;
            long rtt = 0;
            for (int i = 0; i < 20 && running; i++) {
                JSONObject r = tool("ping");
                if (!err(r).isEmpty()) { said = err(r); break; }
                if (r.optBoolean("answered")) { five++; if (r.optInt("tries") <= 1) first++; rtt += r.optInt("rtt_ms"); } else none++;
                int n = i + 1;
                said = n + " of 20 sent.\n" + first + " answered first try (" + LoRatText.pct(first, n) + "%)\n" + five + " answered within five tries ("
                        + LoRatText.pct(five, n) + "%)\n" + none + " " + LoRatText.NO_ANSWER.toLowerCase() + (five > 0 ? "\nRound trip " + rtt / five + " ms on average" : "");
            }
            readLink();
        }));
        a.back(a::boardPage);
        every(500, () -> out.setText(said));
    }

    // ================= range and long tests, heat map =================

    private void buildRun(boolean range) {
        String what = range ? "range" : "long";
        a.title(range ? "Range test" : "Long test");
        LinearLayout c = a.card();
        a.text(c, range ? "Walk away from the other board with the phone and this board. It pings every 1.5 seconds and keeps a row with GPS each time. It stops after 10 minutes."
                : "Leave both boards where they'll be used. This board pings every 30 seconds for as long as you pick.", 14, false);
        TextView out = a.text(c, "", 15, true);
        HeatMap map = range ? new HeatMap(a) : null;
        if (map != null) c.addView(map, new LinearLayout.LayoutParams(-1, 280 * a.dp));
        Spinner hours = range ? null : a.spinner(c, Arrays.asList("1 hour", "4 hours", "8 hours", "24 hours"), 1);
        a.mainButton(c, "Start", v -> {
            int minutes = range ? 10 : new int[]{60, 240, 480, 1440}[hours.getSelectedItemPosition()];
            work(() -> {
                try {
                    if (link == null) readLink();
                    JSONObject s = new JSONObject().put("cmd", "lorat").put("do", what).put("start", true).put("minutes", minutes)
                            .put("every_ms", range ? 1500 : 30000);
                    if (!node().isEmpty()) s.put("node", node());
                    JSONObject r = ask(s, 3000);
                    if (!err(r).isEmpty()) { said = err(r); return; }
                    rows.clear();
                    long t0 = System.currentTimeMillis();
                    int lastSent = -1;
                    while (running) {
                        sleep(1000);
                        JSONObject g = ask(new JSONObject().put("cmd", "lorat").put("do", what), 2000);
                        if (!err(g).isEmpty()) continue;
                        runNow = g;
                        if (range && g.optInt("sent") != lastSent) {
                            lastSent = g.optInt("sent");
                            Location f = fix();
                            rows.add(new double[]{System.currentTimeMillis() - t0, f == null ? 0 : f.getLatitude(), f == null ? 0 : f.getLongitude(),
                                    g.optInt("sent"), g.optInt("first_try"), g.optInt("after_5"), g.optInt("no_answer"), g.optInt("snr_x2") / 2.0});
                        }
                        if (!g.optBoolean("running")) break;
                    }
                    if (range) saveRange();
                } catch (Exception e) { said = String.valueOf(e.getMessage()); }
            });
        });
        a.button(c, "Stop", v -> work(() -> {
            try { runNow = ask(new JSONObject().put("cmd", "lorat").put("do", what).put("stop", true), 3000); } catch (Exception ignored) {}
        }));
        if (range) a.button(c, "Share the rows", v -> {
            Map<String, byte[]> f = new LinkedHashMap<>();
            f.put("lorat-range.csv", LoRatText.csv(rows).getBytes(StandardCharsets.UTF_8));
            a.shareFiles(f, "LoRat range test", "Rows from a LoRat range test.");
        });
        a.back(a::boardPage);
        every(1000, () -> {
            JSONObject g = runNow;
            out.setText(g == null ? said : (g.optBoolean("running") ? "Running. " : "Stopped. ") + LoRatText.run(g));
            if (map != null) map.set(rows);
        });
    }

    private Location fix() {
        try {
            LocationManager lm = (LocationManager) a.getSystemService(Context.LOCATION_SERVICE);
            return lm.getLastKnownLocation(LocationManager.GPS_PROVIDER);
        } catch (SecurityException | NullPointerException e) { return null; }
    }

    /** Keeps the last range test's numbers for Compare with ESP-NOW. */
    private void saveRange() {
        if (rows.isEmpty()) return;
        double[] last = rows.get(rows.size() - 1), first = rows.get(0);
        float far = 0;
        for (double[] r : rows) {
            if (r[1] == 0 || first[1] == 0) continue;
            float[] d = new float[1];
            Location.distanceBetween(first[1], first[2], r[1], r[2], d);
            if (d[0] > far) far = d[0];
        }
        try {
            JSONObject l = new JSONObject().put("r0", Math.round(far)).put("r1", LoRatText.pct((int) last[4], (int) last[3]))
                    .put("r2", LoRatText.pct((int) last[5], (int) last[3])).put("r3", runNow == null ? "" : String.valueOf(runNow.optInt("rtt_ms_avg")));
            a.settings.edit().putString("lorat_last_range", l.toString()).apply();
        } catch (Exception ignored) {}
    }

    /** Where each ping was sent from, as dots: green answered first try, amber within five, red no answer. No street map under it. */
    static final class HeatMap extends View {
        private List<double[]> pts = new ArrayList<>();
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);

        HeatMap(Context c) { super(c); }

        void set(List<double[]> rows) { pts = new ArrayList<>(rows); invalidate(); }

        @Override
        protected void onDraw(Canvas c) {
            p.setColor(Cine.LINE);
            c.drawRect(0, 0, getWidth(), getHeight(), p);
            double minLat = 1e9, maxLat = -1e9, minLon = 1e9, maxLon = -1e9;
            for (double[] r : pts) if (r[1] != 0) { minLat = Math.min(minLat, r[1]); maxLat = Math.max(maxLat, r[1]); minLon = Math.min(minLon, r[2]); maxLon = Math.max(maxLon, r[2]); }
            if (minLat > maxLat) { p.setColor(Cine.DIM); p.setTextSize(36); c.drawText("No GPS fixes yet", 24, getHeight() / 2f, p); return; }
            double span = Math.max(Math.max(maxLat - minLat, maxLon - minLon), 1e-5);
            double[] prev = null;
            for (double[] r : pts) {
                if (r[1] == 0) continue;
                int col = 0xFF3FC1A8;
                if (prev != null) {
                    if (r[6] > prev[6]) col = 0xFFE2382C;
                    else if (r[4] == prev[4]) col = 0xFFD9A35B;
                }
                prev = r;
                float x = (float) (20 + (r[2] - minLon) / span * (getWidth() - 40)), y = (float) (getHeight() - 20 - (r[1] - minLat) / span * (getHeight() - 40));
                p.setColor(col);
                c.drawCircle(x, y, 9, p);
            }
        }
    }

    // ================= compare with ESP-NOW =================

    private void buildCompare() {
        a.title("Compare with ESP-NOW");
        LinearLayout c = a.card();
        a.text(c, "Do the same walk with the Ratcomms app's range test and with LoRat's, then type both in here. Nothing here is sent anywhere.", 14, false);
        JSONObject e = load("lorat_cmp_espnow"), l = load("lorat_cmp_lorat");
        TextView sum = a.text(c, "", 15, true);
        a.sub("ESP-NOW (from the Ratcomms app)");
        LinearLayout ce = a.card();
        EditText[] ee = fields(ce, e);
        a.sub("LoRat");
        LinearLayout cl = a.card();
        EditText[] le = fields(cl, l);
        a.button(cl, "Fill in from my last LoRat range test", v -> {
            JSONObject r = load("lorat_last_range");
            for (int i = 0; i < 4; i++) if (!r.optString("r" + i).isEmpty()) le[i].setText(r.optString("r" + i));
        });
        Runnable show = () -> {
            StringBuilder b = new StringBuilder();
            JSONObject e2 = read(ee), l2 = read(le);
            for (int i = 0; i < LoRatText.COMPARE_ROWS.length; i++) b.append(LoRatText.compareLine(e2, l2, i)).append("\n");
            sum.setText(b.toString().trim());
        };
        show.run();
        a.mainButton(a.page, "Save", v -> {
            a.settings.edit().putString("lorat_cmp_espnow", read(ee).toString()).putString("lorat_cmp_lorat", read(le).toString()).apply();
            show.run();
            a.toastPage("Saved on this phone");
        });
        a.back(a::boardPage);
    }

    private JSONObject load(String k) {
        try { return new JSONObject(a.settings.getString(k, "{}")); } catch (Exception x) { return new JSONObject(); }
    }

    private EditText[] fields(LinearLayout c, JSONObject o) {
        EditText[] r = new EditText[LoRatText.COMPARE_ROWS.length];
        for (int i = 0; i < r.length; i++) {
            a.text(c, LoRatText.COMPARE_ROWS[i], 13, false);
            r[i] = a.edit(c, o.optString("r" + i), "");
        }
        return r;
    }

    private static JSONObject read(EditText[] f) {
        JSONObject o = new JSONObject();
        for (int i = 0; i < f.length; i++) try { o.put("r" + i, f[i].getText().toString().trim()); } catch (Exception ignored) {}
        return o;
    }

    // ================= the loudness test (bench test 1) =================

    private final List<String> loud = new ArrayList<>();

    private void buildLoudness() {
        a.title("Loudness test");
        LinearLayout c = a.card();
        a.text(c, "Bench test 1, step by step: how loud LoRat's tone is. The full method is in docs/experiments/01-tone-power.md. "
                + "Results stay on this phone until you share them. They aren't written into the test page: that's for you to do.", 14, false);
        a.text(c, "1. Put two boards 2 m apart and don't move them. Set Listening gain to 40 on the one that listens, and leave it there.\n"
                + "2. Plug in the board that listens. Tap Read the noise with nothing sending.\n"
                + "3. Plug in the board that sends. Tap Find the strongest setting, then Use it. Then send a 2-second tone.\n"
                + "4. The listener remembers the loudest steady sound since you last read it. So read it once to clear it, send one tone, then read it again. It needs its own power, or a second phone on it.\n"
                + "5. Wi-Fi packets: LoRat can't send them. Use Espressif's cert_test for that step, as the test page says.\n"
                + "6. Do it ten times, swapping which goes first. Then swap the boards' jobs.", 14, false);
        TextView out = mono(c);
        a.button(c, "Read the noise", v -> loudStep("noise", () -> ask(cmdQuiet("measure"), 3000)));
        a.button(c, "Read loudness", v -> loudStep("loudness", () -> ask(cmdQuiet("measure"), 3000)));
        a.button(c, "Send a 2-second tone", v -> loudStep("tone", () -> { readLink(); return tone(); }));
        LinearLayout b = a.card();
        a.text(b, "Find the strongest setting. The board sends 25 short tones, each a step stronger than the last, and reads its own power sensor for each one. It takes a few seconds.\n\n"
                + "Steps 0 to 20 dBm are what Espressif's own test can do. Boost 1 to 10 goes past that: first the amplifier, then driving it harder. The last four use the radio's own Wi-Fi and Bluetooth power settings. "
                + "The sensor shows which is stronger, not milliwatts.\n\n"
                + "Spare board only. Boost could wear out the radio or change it for good.", 14, false);
        a.button(b, "Find the strongest setting", v -> a.confirm("Send 25 tones, up to full boost?", "Only do this on a spare board. Boost could wear out the radio or change it for good.",
                () -> loudStep("strongest", () -> { JSONObject r = null; try { r = ask(new JSONObject().put("cmd", "lorat").put("do", "strongest"), 20000); } catch (Exception ignored) {} strongest = r; return r; })));
        a.button(b, "Use it for tones and messages", v -> {
            JSONObject r = strongest;
            if (r == null || !r.has("best_dbm")) { a.toastPage("Find the strongest setting first"); return; }
            a.confirm("Use " + LoRatText.power(r.optInt("best_dbm"), r.optInt("best_boost")) + "?", "Every message this board sends will use it, until you change it. Watch the chip's temperature on the LoRat page.",
                    () -> usePower(r.optInt("best_dbm"), r.optInt("best_boost")));
        });
        a.button(b, "Back to low power, boost off", v -> usePower(0, 0));
        a.button(c, "Share the readings", v -> {
            Map<String, byte[]> f = new LinkedHashMap<>();
            f.put("lorat-loudness.csv", ("time_ms,step,answer\n" + String.join("\n", loud) + "\n").getBytes(StandardCharsets.UTF_8));
            a.shareFiles(f, "LoRat loudness test", "Readings from LoRat's loudness test.");
        });
        a.back(a::boardPage);
        every(500, () -> out.setText(said));
    }

    private volatile JSONObject strongest;   // what the last search found

    private void usePower(int dbm, int boost) {
        bg(() -> {
            try {
                JSONObject r = ask(new JSONObject().put("cmd", "set").put("lorat", new JSONObject().put("dbm", dbm).put("boost", boost)), 5000);
                String e = err(r);
                if (r != null && r.optJSONObject("lorat") != null) link = r.optJSONObject("lorat");
                ui.post(() -> { if (!e.isEmpty()) a.failed(e); else a.toastPage("This board now sends at " + LoRatText.power(dbm, boost)); });
            } catch (Exception e) { ui.post(() -> a.failed(String.valueOf(e.getMessage()))); }
        });
    }

    /** A 2-second tone at the power this board is set to. */
    private JSONObject tone() {
        JSONObject l = link;
        try { return ask(new JSONObject().put("cmd", "lorat").put("do", "tone").put("ms", 2000).put("boost", l == null ? 0 : l.optInt("boost")), 6000); } catch (Exception e) { return null; }
    }

    private JSONObject cmdQuiet(String what) {
        try { return new JSONObject().put("cmd", "lorat").put("do", what); } catch (Exception e) { return null; }
    }

    private interface Step { JSONObject run(); }

    private void loudStep(String what, Step s) {
        work(() -> {
            JSONObject r = s.run();
            String line = System.currentTimeMillis() + "," + what + ",\"" + String.valueOf(r).replace("\"", "'") + "\"";
            loud.add(line);
            int lv = r == null ? 0 : r.optInt("loudest", 0);
            String db = lv > 0 ? String.format(java.util.Locale.US, "%.1f dB (only for comparing readings on this board)\n", 20 * Math.log10(lv)) : "";
            if (r != null && r.optJSONArray("sensor") != null) db = LoRatText.strongest(r);
            said = db + what + ": " + (r == null ? "no answer" : !err(r).isEmpty() ? err(r) : r.toString()) + "\n" + loud.size() + " readings kept";
        });
    }

    // ================= hold-to-accept pages =================

    private void buildWipe() {
        a.title(LoRatText.WIPE_TITLE);
        LinearLayout c = a.card();
        c.setBackground(Cine.box(0xFF2A0A08, 0xFFE2382C, 6 * a.dp, Math.max(1, a.dp)));
        a.text(c, LoRatText.WIPE, 15, false);
        a.text(c, ONLY_N16R8, 13, false).setTextColor(Cine.DIM);
        hold("Hold for 3 seconds to wipe and install", "Wipe the board and install LoRat?", LoRatText.WIPE, () -> { if (afterWipe != null) afterWipe.run(); });
        a.back("Cancel", a::home);
    }

    private void buildSwitch() {
        a.title(LoRatText.SWITCH_TITLE);
        LinearLayout c = a.card();
        c.setBackground(Cine.box(0xFF2A0A08, 0xFFE2382C, 6 * a.dp, Math.max(1, a.dp)));
        a.text(c, LoRatText.SWITCH, 15, false);
        hold("Hold for 3 seconds to turn it on", LoRatText.SWITCH_TITLE, LoRatText.SWITCH, () -> setLoRat("switch", true, () -> { mode = MAIN; show(); }));
        a.back("Cancel", () -> { mode = MAIN; show(); });
    }

    /** A red button that has to be held for three seconds. Letting go early starts again. TalkBack users get a question instead. */
    private void hold(String idle, String askTitle, String askText, Runnable accept) {
        final TextView b = new TextView(a);
        b.setText(idle);
        b.setTextSize(16);
        b.setTextColor(0xFFFFFFFF);
        b.setTypeface(android.graphics.Typeface.DEFAULT_BOLD);
        b.setGravity(Gravity.CENTER);
        final android.graphics.drawable.ClipDrawable fill = new android.graphics.drawable.ClipDrawable(Cine.box(0xFFE2382C, 0, 4 * a.dp, 0), Gravity.START,
                android.graphics.drawable.ClipDrawable.HORIZONTAL);
        b.setBackground(new android.graphics.drawable.LayerDrawable(new android.graphics.drawable.Drawable[]{Cine.box(0xFF4D0803, 0xFFFFFFFF, 4 * a.dp, 2 * a.dp), fill}));
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(-1, 66 * a.dp);
        lp.setMargins(0, 7 * a.dp, 0, 7 * a.dp);
        a.page.addView(b, lp);
        final Runnable done = () -> { if (b.isAttachedToWindow()) accept.run(); };
        final ValueAnimator va = ValueAnimator.ofInt(0, 10000);
        va.setDuration(3000);
        va.setInterpolator(null);
        va.addUpdateListener(x -> fill.setLevel((int) x.getAnimatedValue()));
        b.setOnTouchListener((v, e) -> {
            int k = e.getActionMasked();
            if (k == MotionEvent.ACTION_DOWN) {
                v.getParent().requestDisallowInterceptTouchEvent(true);
                b.setText("Keep holding…");
                va.start();
                ui.postDelayed(done, 3000);   // not the animation's end: phones can have animations switched off
            } else if (k == MotionEvent.ACTION_UP || k == MotionEvent.ACTION_CANCEL) {
                ui.removeCallbacks(done);
                va.cancel();
                fill.setLevel(0);
                b.setText(idle);
            }
            return true;
        });
        b.setOnClickListener(v -> a.confirm(askTitle, askText, accept));
    }
}
