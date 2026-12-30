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
 * the heat map, the loudness test, and the hold-to-accept pages (installing, letting LoRat switch outputs).
 * The board does the radio; these pages send it {"cmd":"lorat","do":...} over USB and read the answers.
 */
final class LoRat extends LivePage {
    static final String ONLY_N16R8 = LoRatText.ONLY_N16R8, GOING_BACK = LoRatText.GOING_BACK;

    static boolean running(JSONObject info) { return LoRatText.running(info); }

    static String otherFirmware(String fw) { return LoRatText.otherFirmware(fw); }

    /** The Board menu row's line. */
    static String line(JSONObject info) { return "Signal, range tests and how it's doing"; }

    private static final int MAIN = 0, RANGE = 2, LONG = 3, LOUD = 5, WIPE = 6, SWITCH = 7, PILOT = 8, SETTINGS = 9, ADVANCED = 10, ASK = 11;
    private int mode = MAIN;
    private Runnable afterWipe;
    volatile JSONObject link;          // the board's "lorat" object, from {"cmd":"partners"}
    private volatile String said = "";          // the last tool's result, in words
    private volatile boolean toolBusy;
    private int pick;                           // which partner the tools talk to
    private final List<double[]> rows = new ArrayList<>();
    private volatile JSONObject runNow;
    volatile StringBuilder tape;               // while a link test runs: what the app asked and the board answered

    LoRat(MainActivity a) { super(a); }

    LivePage owner;                             // the link test uses these tools from a page of its own

    @Override boolean on() { return owner == null ? running : owner.on(); }

    void rangeTest() { if (LinkCheck.inUse(a)) return; a.withGps(() -> { mode = RANGE; show(); }); }

    void longTest() { if (LinkCheck.inUse(a)) return; mode = LONG; show(); }

    void loudness() { if (LinkCheck.inUse(a)) return; mode = LOUD; show(); }

    /** The red page before installing: hold for three seconds, then {@code go} runs. */
    void wipeWarning(Runnable go) { afterWipe = go; mode = WIPE; show(); }

    @Override
    void build() {
        switch (mode) {
            case RANGE: buildRun(true); break;
            case LONG: buildRun(false); break;
            case LOUD: buildLoudness(); break;
            case PILOT: buildPilot(); break;
            case WIPE: buildWipe(); break;
            case SWITCH: buildSwitch(); break;
            case SETTINGS: buildSettings(); break;
            case ADVANCED: buildAdvanced(); break;
            case ASK: buildAsk(); break;
            default: buildMain(); break;
        }
    }

    // ================= talking to the board =================

    /** One-off jobs on the main page run beside its reading loop (work() would stop that). The board takes one command at a time. */
    private void bg(Runnable r) {
        new Thread(() -> { try { r.run(); } catch (Exception e) { said = "Stopped: " + e.getMessage(); toolBusy = false; } }).start();
    }

    JSONObject cmd(String... kv) throws Exception {
        JSONObject c = new JSONObject();
        for (int i = 0; i + 1 < kv.length; i += 2) c.put(kv[i], kv[i + 1]);
        return c;
    }

    JSONObject ask(JSONObject c, int ms) {
        JSONObject r;
        try {
            r = a.node.poll(c, ms);
            if (r == null) r = new JSONObject().put("error", "The board didn't answer");
        } catch (Exception e) {
            try { r = new JSONObject().put("error", "The board didn't answer: " + e.getMessage()); } catch (Exception x) { return null; }
        }
        StringBuilder t = tape;
        if (t != null && !r.optBoolean("waiting")) synchronized (t) {   // a link test is running: keep everything, but not "still waiting"
            String at = new java.text.SimpleDateFormat("HH:mm:ss.SSS", java.util.Locale.ROOT).format(new java.util.Date());
            t.append(at).append("  > ").append(Trace.mask(c.toString())).append("\n").append(at).append("  < ").append(Trace.mask(r.toString())).append("\n");
        }
        return r;
    }

    static String err(JSONObject r) { return r == null ? "The board didn't answer" : r.optString("error"); }

    String node() {
        String[] ps = LoRatText.partners(link);
        return ps.length == 0 ? "" : ps[Math.min(pick, ps.length - 1)];
    }

    /** The tools talk to this peer from now on. */
    void aim(String node) {
        String[] ps = LoRatText.partners(link);
        for (int i = 0; i < ps.length; i++) if (ps[i].equals(node)) pick = i;
    }

    void readLink() {
        try {
            JSONObject r = ask(cmd("cmd", "partners"), 3000);
            if (r != null && r.optJSONObject("lorat") != null) link = r.optJSONObject("lorat");
        } catch (Exception ignored) {}
    }

    /** Sends one LoRat message and waits for how it ended. Runs on the worker. */
    JSONObject tool(String what, String... extra) {
        try {
            JSONObject c = cmd("cmd", "lorat", "do", what);
            String n = node();
            if (!n.isEmpty()) c.put("node", n);
            for (int i = 0; i + 1 < extra.length; i += 2)
                c.put(extra[i], what.equals("levels") || extra[i].equals("scratch") ? (Object) Integer.valueOf(extra[i + 1]) : extra[i + 1]);
            JSONObject r = ask(c, 5000);
            if (!err(r).isEmpty()) return new JSONObject().put("error", err(r));
            boolean slow = link != null && link.optBoolean("slow");
            int most = slow ? 180 : 40;                                 // seconds: five tries and their gaps fit well inside this
            long until = System.currentTimeMillis() + most * 1000L;
            while (on() && System.currentTimeMillis() < until) {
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
        if (LinkCheck.inUse(a)) return;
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

    /** Open one of the parts of what used to be one long page. */
    void settings() { mode = SETTINGS; show(); }

    private void buildMain() {
        a.title(Screens.LINK);
        TextView top = a.text(a.card(), "Reading the board…", 14, false);
        LinearLayout parts = a.card();
        TextView partsText = a.text(parts, "", 14, false);
        LinearLayout l = a.list();
        if (a.store.groupOf(a.info.optString("node")) != null) a.row(l, Screens.LINK_TEST, LinkCheck.LINE, v -> LinkCheck.open(a));
        a.row(l, "Ask the other board", "Ping, signal, temperature, power, clock", v -> { mode = ASK; show(); });
        a.row(l, "Reports", "Everything the other boards can say, by itself every 15 minutes if you like", v -> new ReportsPage(a).show());
        a.row(l, Screens.RANGE, "Walk away with one board and see how far it gets", v -> rangeTest());
        a.row(l, Screens.LONG, "A message every 30 seconds, for hours", v -> longTest());
        a.row(l, Screens.STATS, "Everything the board has counted", v -> new StatsPage(a).show());
        a.row(l, UpdateText.ROW, "New firmware for the other board, from the TX. No cable", v -> { if (!LinkCheck.inUse(a)) new UpdatePage(a).show(); });
        words("What the words mean", LoRatText.LINK_WORDS);
        a.back(a::boardPage);
        watch(top, partsText, parts);
    }

    private void buildAsk() {
        a.title("Ask the other board");
        LinearLayout tools = a.card();
        TextView result = a.text(tools, "", 14, true);
        String[][] all = {{"Ping", "ping", LoRatText.PING}, {"Signal both ways", "signal", LoRatText.SIGNAL}, {"Status", "status", LoRatText.STATUS},
                {"Health", "health", LoRatText.HEALTH}, {"Its power and gain", "levels", LoRatText.LEVELS}, {"Time", "time", LoRatText.TIME}};
        LinearLayout l = a.list();
        for (String[] t : all) a.row(l, t[0], first(t[2]), v -> runTool(t[0], t[1]));
        a.row(l, "Roll call", first(LoRatText.ROLL), v -> rollCall());
        a.back(this::main);
        work(() -> { while (running) { readLink(); sleep(2000); } });
        every(500, () -> result.setText(said.isEmpty() ? "Pick one. The answer shows here." : said));
    }

    /** A description's first sentence: the rest is in the docs. */
    private static String first(String s) { int i = s.indexOf(". "); return i < 0 ? s : s.substring(0, i); }

    private void buildSettings() {
        a.title(Screens.SETUP);
        TextView now = a.text(a.card(), "Reading the board…", 14, false);
        LinearLayout set = a.list();
        a.row(set, "TX power", "How hard this board sends", v -> powerPage());
        a.row(set, "RX gain", "How much it turns up what it hears. Start at 40", v -> gainPage());
        a.row(set, "Mode", "Normal or slow. Slow reaches further but takes longer", v -> speedPage());
        a.row(set, "The other board's power and gain", "Changed over LoRat. Goes back by itself if the link fails", v -> theirLevels());
        a.row(set, "Restart", "The other board, this one or both", v -> restartPage(false));
        if (!ChatText.on(a.info)) a.row(set, "Let LoRat switch outputs", "Off until you turn it on here", v -> {
            if (link != null && link.optBoolean("switch")) a.confirm("Stop LoRat switching outputs?", "Its outputs go off and stay off.", () -> setLoRat("switch", false, null));
            else { mode = SWITCH; show(); }
        });
        LinearLayout b = a.list();
        boolean chat = ChatText.on(a.info);
        if (a.store.groupOf(a.info.optString("node")) != null)
            a.row(b, chat ? "Change its name" : Screens.REWIRE, chat ? "What this board is called" : "Change what's plugged in and what it does", v -> a.askLive(() -> BoardHome.setUp(a)));
        a.row(b, Screens.BOARD, "Firmware, backup, setup, wipe", v -> new BoardHome(a, BoardHome.BOARD).show());
        a.row(b, "Advanced", "Channel, pilot carrier, first lock and lab tests", v -> { mode = ADVANCED; show(); });
        a.back(a::boardPage);
        watch(now, null, null);
    }

    private void buildAdvanced() {
        a.title("Advanced");
        LinearLayout set = a.list();
        a.row(set, "Channel", "2402 to 2449 MHz. Both boards must match", v -> channelPage());
        a.row(set, "Automatic power and gain", "Leave it off for now: it can take too loud for too quiet", v -> autoPage());
        a.row(set, "Start from scratch", "Forgets the frequencies and restarts, to time a first lock", v -> restartPage(true));
        a.row(set, "Pilot carrier", "Watch two boards find each other, live", v -> { if (LinkCheck.inUse(a)) return; mode = PILOT; show(); });
        a.row(set, "Signal report", "Measure a steady tone between two boards", v -> loudness());
        a.row(set, "Dummy messages", "Sends now and then, so quiet times don't stand out", v -> dummyPage());
        a.row(set, "Share the board's numbers", "Everything it has counted. No keys are in it", v -> shareStats());
        a.row(set, Screens.TOOLS, Screens.toolsLine(false), v -> new BoardHome(a, BoardHome.TOOLS).show());
        a.back(this::settings);
        watch(null, null, null);
    }

    /** Keeps a page's numbers fresh, and tells a TX about its RXs. Any of the three can be null. */
    private void watch(TextView top, TextView partsText, View parts) {
        work(() -> { LinkCheck.tellPeers(this); while (running) { readLink(); sleep(2000); } });
        every(500, () -> {
            JSONObject l = link;
            if (l == null) return;
            String s = (l.optBoolean("radio") ? "Radio on" : l.optBoolean("psram") ? "The radio didn't start" : "No PSRAM: LoRat needs an ESP32-S3 N16R8")
                    + ". " + l.optLong("khz") / 1000.0 + " MHz, " + l.optInt("dbm") + " dBm" + (l.optInt("boost") > 0 ? " + boost " + l.optInt("boost") : "") + (l.optBoolean("slow") ? ", slow" : "") + ". Chip " + l.optInt("temp_x10") / 10.0 + " °C"
                    + LoRatText.auto(l)
                    + (l.has("trial_s") ? ". A peer changed the power or gain: on trial, " + l.optInt("trial_s") + " s left" : "")
                    + (l.optBoolean("too_hot") ? ", too hot to send" : "") + ".\nSwitch outputs: " + (l.optBoolean("switch") ? "on" : "off")
                    + (l.optInt("would_have_switched") > 0 ? " (it would have switched " + l.optInt("would_have_switched") + " times)" : "")
                    + ". Dummy messages: " + (l.optInt("dummy_s") > 0 ? "every " + l.optInt("dummy_s") + " s or so" : "off") + ".";
            if (!l.optBoolean("set_up")) s += "\nNot set up with a peer yet. Set it up from the home page.";
            if (!said.isEmpty()) s += "\n\n" + said;
            if (top != null) top.setText(s);
            if (partsText == null) return;
            StringBuilder b = new StringBuilder();
            org.json.JSONArray ps = l.optJSONArray("partners");
            for (int i = 0; ps != null && i < ps.length(); i++) {
                JSONObject p = ps.optJSONObject(i);
                b.append(i == pick ? "▶ " : "").append(name(p.optString("node"))).append(": ").append(LoRatText.partner(p)).append("\n\n");
            }
            partsText.setText(b.length() == 0 ? "None yet" : b.toString().trim());
        });
        if (parts != null) parts.setOnClickListener(v -> {
            String[] ps = LoRatText.partners(link);
            if (ps.length < 2) return;
            pick = (pick + 1) % ps.length;
            a.toastPage("Tools now talk to " + name(ps[pick]));
        });
    }

    String name(String node) {
        JSONObject g = a.store.groupOf(node);
        JSONObject b = g == null ? null : Store.boardIn(g, node);
        String n = b == null ? "" : b.optString("name");
        return n.isEmpty() ? "Board " + node : n;
    }

    // ================= the pilot carrier =================

    private void buildPilot() {
        a.title("Pilot carrier");
        LinearLayout c = a.card();
        c.setPadding(0, 0, 0, 14 * a.dp);
        PilotView art = new PilotView(a);
        c.addView(art, new LinearLayout.LayoutParams(-1, -2));
        LinearLayout in = new LinearLayout(a);
        in.setOrientation(LinearLayout.VERTICAL);
        in.setPadding(18 * a.dp, 10 * a.dp, 18 * a.dp, 0);
        c.addView(in);
        TextView doing = a.text(in, "Reading the board…", 16, true);
        TextView freqs = a.text(in, "", 12, false);
        freqs.setTypeface(Cine.MONO);
        a.button(in, "Start", v -> pilot(false));
        a.button(in, "Stop", v -> pilot(true));
        about(in, "Start it on both boards. Each one forgets where its peer was, so it's a fair test. It stops by itself after 10 minutes. The time that counts is on the board you started last.");
        words("What you're looking at", LoRatText.PILOT_WORDS);
        a.back(this::main);
        work(() -> { LinkCheck.tellPeers(this); while (running) { readLink(); JSONObject q = link == null ? null : link.optJSONObject("pilot"); sleep(q != null && q.optBoolean("on") ? 800 : 2000); } });
        JSONObject[] last = new JSONObject[1];
        every(200, () -> {
            JSONObject l = link, q = l == null ? null : l.optJSONObject("pilot");
            if (l == null || q == last[0] && q != null) return;
            last[0] = q;
            art.set(LoRatText.pilotState(q));
            doing.setText(q == null ? "Not ready: " + (l.optBoolean("radio") ? "this board isn't set up with a peer yet" : "the radio isn't on") : LoRatText.pilot(q));
            freqs.setText(LoRatText.pilotFreqs(q));
        });
    }

    private void main() { mode = MAIN; show(); }

    private void pilot(boolean stop) {
        if (LinkCheck.inUse(a)) return;
        if (toolBusy) { a.toastPage("Wait for the last one to finish"); return; }
        bg(() -> {
            JSONObject r = null;
            try { JSONObject c = cmd("cmd", "lorat", "do", "pilot"); if (stop) c.put("stop", 1); r = ask(c, 5000); } catch (Exception ignored) {}
            String e = err(r);
            if (r != null && r.optJSONObject("lorat") != null) link = r.optJSONObject("lorat");
            ui.post(() -> { if (!e.isEmpty()) a.failed(e); else a.toastPage(stop ? "Stopped" : "Started. Now start it on the other board"); });
        });
    }

    /** What something is, in small print under it. */
    private void about(LinearLayout parent, String s) {
        TextView t = a.text(parent, s, 13, false);
        t.setTextColor(Cine.DIM);
        t.setPadding(0, 0, 0, 10 * a.dp);
    }

    /** A card of words and what they mean. */
    private void words(String title, String[][] list) {
        a.sub(title);
        LinearLayout c = a.card();
        for (String[] w : list) { a.text(c, w[0], 14, true); about(c, w[1]); }
    }

    private void rollCall() {
        if (LinkCheck.inUse(a)) return;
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
            if (ps.length == 0) said = "Roll call: no peers yet";
            toolBusy = false;
        });
    }

    private void setLoRat(String key, Object value, Runnable then) {
        if (LinkCheck.inUse(a)) return;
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
        String[] items = new String[LoRatText.MAX_DBM + 1];
        for (int i = 0; i < items.length; i++) items[i] = i + " dBm" + (i == now ? " (now)" : "");
        new android.app.AlertDialog.Builder(a).setTitle("TX power (now " + now + " dBm)").setItems(items, (d, w) -> {
            int to = w;
            if (to <= now) setLoRat("dbm", to, null);
            else if (to > now + LoRatText.STEP_DBM) a.toastPage("Go up 2 dB at a time at most: " + (now + LoRatText.STEP_DBM) + " dBm next");
            else a.confirm("Turn the power up?", LoRatText.powerUp(now, to), () -> setLoRat("dbm", to, null));
        }).show();
    }

    private void speedPage() {
        boolean slow = link != null && link.optBoolean("slow");
        String[] items = {"Normal mode" + (slow ? "" : " (now)"), "Slow mode: more range" + (slow ? " (now)" : "")};
        new android.app.AlertDialog.Builder(a).setTitle("Mode").setItems(items, (d, w) -> {
            if (w == 0) setLoRat("slow", false, null);
            else a.confirm("Use slow mode?", "Every tone lasts four times as long, so a weaker signal gets through. A command and its answer take about 2 seconds, and messages can be up to 23 letters.\n\nSet the other board to slow too, or they won't hear each other. Let them lock on to each other in normal mode first: that takes about a minute or two. In slow mode it's more like 4 to 10 minutes.", () -> setLoRat("slow", true, null));
        }).show();
    }

    private void gainPage() {
        int now = link == null ? LoRatText.USUAL_GAIN : link.optInt("gain", LoRatText.USUAL_GAIN);
        String[] items = LoRatText.gains(now);
        new android.app.AlertDialog.Builder(a).setTitle("RX gain (now " + now + ")").setItems(items, (d, w) -> setLoRat("gain", LoRatText.MIN_GAIN + w, null)).show();
    }

    private void autoPage() {
        int now = link == null ? 0 : link.optInt("auto");
        String[] items = {"Off", "Watch: change nothing, only log it", "On: never above the TX power you've set"};
        items[Math.max(0, Math.min(2, now))] += " (now)";
        new android.app.AlertDialog.Builder(a).setTitle("Automatic power and gain").setItems(items, (d, w) -> setLoRat("auto", w, null)).show();
    }

    /** Asks the peer what it has now, then offers the changes it would take. */
    private void theirLevels() {
        if (LinkCheck.inUse(a)) return;
        if (toolBusy) { a.toastPage("Wait for the last one to finish"); return; }
        toolBusy = true;
        said = "Power and gain: asking the other board…";
        a.toastPage("Asking the other board first");
        bg(() -> {
            JSONObject r = tool("levels");
            said = "Power and gain: " + (!err(r).isEmpty() ? err(r) : LoRatText.result(r));
            toolBusy = false;
            if (r != null && r.has("their_gain")) a.runOnUiThread(() -> { if (on()) theirChoice(r.optInt("their_power_dbm"), r.optInt("their_boost"), r.optInt("their_gain")); });
        });
    }

    private void theirChoice(int dbm, int boost, int gain) {
        List<String> items = new ArrayList<>();
        List<Runnable> go = new ArrayList<>();
        int up = Math.min(LoRatText.MAX_DBM, dbm + LoRatText.STEP_DBM);
        if (up > dbm) { items.add("TX power up to " + up + " dBm"); go.add(() -> a.confirm("Turn the other board's power up?", LoRatText.powerUp(dbm, up), () -> setTheirs("dbm", up))); }
        if (up > dbm + 1) { items.add(0, "TX power up to " + (dbm + 1) + " dBm"); go.add(0, () -> a.confirm("Turn the other board's power up?", LoRatText.powerUp(dbm, dbm + 1), () -> setTheirs("dbm", dbm + 1))); }
        for (int d : new int[]{dbm - 1, dbm - LoRatText.STEP_DBM, 10, 4, 0})
            if (d >= 0 && d < dbm && !items.contains("TX power down to " + d + " dBm")) { items.add("TX power down to " + d + " dBm"); go.add(() -> setTheirs("dbm", d)); }
        for (int g : new java.util.TreeSet<>(java.util.Arrays.asList(gain - 5, gain - 1, gain + 1, gain + 5, LoRatText.USUAL_GAIN)))
            if (g != gain && g >= LoRatText.MIN_GAIN && g <= LoRatText.MAX_GAIN) { items.add("RX gain " + g); go.add(() -> setTheirs("gain", g)); }
        new android.app.AlertDialog.Builder(a).setTitle("The other board: " + LoRatText.power(dbm, boost) + ", RX gain " + gain)
                .setItems(items.toArray(new String[0]), (d, w) -> go.get(w).run()).show();
    }

    private void setTheirs(String key, int value) { runTool("Power and gain", "levels", key, String.valueOf(value)); }

    private void restartPage(boolean scratch) {
        if (LinkCheck.inUse(a)) return;
        String[] items = {"Both boards", "The other board", "This board"}, who = {"both", "peer", "me"};
        String title = scratch ? "Start from scratch" : "Restart";
        new android.app.AlertDialog.Builder(a).setTitle(title).setItems(items, (d, w) ->
                a.confirm(title + ": " + items[w].toLowerCase(java.util.Locale.ROOT) + "?", LoRatText.restartSays(scratch, w), () -> restart(who[w], scratch))).show();
    }

    private void restart(String who, boolean scratch) {
        if (scratch) runTool("Start from scratch", "restart", "who", who, "scratch", "1");
        else runTool("Restart", "restart", "who", who);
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
            try { b.append("auto: ").append(ask(cmd("cmd", "lorat", "do", "auto"), 4000)).append("\n"); } catch (Exception ignored) {}
            Map<String, byte[]> f = new LinkedHashMap<>();
            f.put("lorat-board.txt", b.toString().getBytes(StandardCharsets.UTF_8));
            ui.post(() -> a.shareFiles(f, "LoRat board numbers", "The board's numbers. No keys are in it."));
        });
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
        if (range) about(c, "On the map, green answered first try, amber within five, and red didn't answer.");
        words("What the words mean", LoRatText.TEST_WORDS);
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

    // ================= the loudness test (bench test 1) =================

    private final List<String> loud = new ArrayList<>();

    private void buildLoudness() {
        a.title("Signal report");
        LinearLayout c = a.card();
        a.text(c, "Bench test 1, step by step: how strong LoRat's tone is. The full method is in docs/experiments/01-tone-power.md. "
                + "Results stay on this phone until you share them. They aren't written into the test page: that's for you to do.", 14, false);
        a.text(c, "1. Put two boards 2 m apart and don't move them. Set RX gain to 40 on the RX, the one that listens, and leave it there.\n"
                + "2. Plug in the RX. Tap Read the noise with nothing sending.\n"
                + "3. Plug in the TX. Tap Find the strongest setting, then Use it. Then send a 2-second tone.\n"
                + "4. Tap Take a reading once on the RX: it listens for a tone for a minute and sends nothing meanwhile. Send one tone from the TX, then tap Take a reading again. The RX needs its own power, or a second phone on it.\nIt shows the tone's SNR and CFO. It picks out a steady tone, so Wi-Fi shouldn't fool it\n"
                + "5. Wi-Fi packets: LoRat can't send them. Use Espressif's cert_test for that step, as the test page says.\n"
                + "6. Do it ten times, swapping which goes first. Then swap the boards' jobs.", 14, false);
        TextView out = mono(c);
        a.button(c, "Read the noise", v -> loudStep("noise", () -> ask(cmdQuiet("measure"), 3000)));
        a.button(c, "Take a reading", v -> loudStep("loudness", () -> ask(cmdQuiet("measure"), 3000)));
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
            f.put("lorat-signal-report.csv", ("time_ms,step,answer\n" + String.join("\n", loud) + "\n").getBytes(StandardCharsets.UTF_8));
            a.shareFiles(f, "LoRat signal report", "Readings from LoRat's signal report (bench test 1).");
        });
        words("What the words mean", LoRatText.LOUD_WORDS);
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
            String db = r != null && r.has("listening") ? LoRatText.loudness(r) + "\n\n" : "";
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
