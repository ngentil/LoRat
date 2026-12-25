package app.lorat;

import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.TextView;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.Date;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;

/**
 * The link test: one tap, then it does everything by itself on the board that's plugged in, asks for the other one, and carries on there.
 * Each step ticks off as it's done. The last 10 reports stay on the phone, to share or compare (LinkReport has the words and sums).
 */
final class LinkCheck extends LivePage implements MainActivity.Guide {
    static final String LINE = "One tap: locks, pings and checks both boards, ticks each step off, and writes the report";

    private final LoRat l;
    private JSONObject report;                     // the one on screen
    private volatile boolean testing;
    private volatile String say = "";
    private boolean comparing;
    private final Set<Long> left = new HashSet<>();   // reports unticked on the comparing page

    private LinkCheck(MainActivity a) { super(a); l = new LoRat(a); l.owner = this; }

    // ================= the test carries on while other pages are open =================

    private static LinkCheck current;          // the one running, or finished and not looked at yet
    private volatile boolean go;               // cleared to stop the test
    private volatile boolean unseen;           // it finished while another page was open
    private volatile boolean more;             // and the other board is next
    private volatile Node with;                // the connection it began on: another one means the board was unplugged

    static final String WAIT = "The link test is using this board. Stop it first, or wait for it to finish.";

    /** Opens the page: the test that's running (or just finished), or a new one. UI thread. */
    static void open(MainActivity a) {
        LinkCheck c = current;
        if (c == null || c.a != a || !(c.testing || c.unseen)) c = current = new LinkCheck(a);
        if (c.unseen && c.more && c.plugged().equals(c.lastNode())) { a.guide = c; c.say = c.waitingFor(); }
        c.unseen = false;
        c.comparing = false;
        c.show();
    }

    static boolean busy() { LinkCheck c = current; return c != null && c.testing; }

    /** True, and says so, while a test is running: for anything that would upset it. */
    static boolean inUse(MainActivity a) { if (!busy()) return false; a.toastPage(WAIT); return true; }

    /** A line under the title of every other page while a test runs, or once it has finished. Tap it to go back to the test. */
    static void banner(MainActivity a) {
        final LinkCheck c = current;
        if (c == null || c.a != a || a.live == c || !(c.testing || c.unseen)) return;
        final TextView t = a.text(a.page, "", 14, true);
        t.setTextColor(MainActivity.AMBER_TEXT);
        t.setPadding(0, 0, 0, 14 * a.dp);
        t.setOnClickListener(v -> open(a));
        final Runnable tick = new Runnable() {
            @Override public void run() {
                t.setKeepScreenOn(c.testing);
                t.setText(c.line());
                if (c.testing && !a.isDestroyed()) t.postDelayed(() -> { if (t.isAttachedToWindow()) this.run(); }, 1000);
            }
        };
        tick.run();
    }

    private String line() {
        if (!testing) return (say.startsWith("Stopped") ? "Link test stopped" : "Link test finished") + ". Tap to see it";
        try {
            JSONObject[] rs = LinkReport.runs(report);
            JSONArray st = rs[rs.length - 1].getJSONArray("steps");
            for (int i = 0; i < st.length(); i++) {
                JSONObject s = st.getJSONObject(i);
                if (s.optString("state").equals(LinkReport.NOW)) return "Link test running: " + s.optString("title") + (s.optString("detail").isEmpty() ? "" : ", " + s.optString("detail"));
            }
        } catch (Exception ignored) {}
        return "Link test running";
    }

    private String lastNode() {
        JSONObject[] rs = report == null ? new JSONObject[0] : LinkReport.runs(report);
        return rs.length == 0 ? "" : rs[rs.length - 1].optString("node");
    }

    @Override boolean on() { return go && a.node == with && with != null && !a.isDestroyed(); }

    // ================= a TX is told about its RXs =================

    /** A TX is set up before its RXs are, so it's told about them the next time it's plugged in. Says what it did, or null. Off the UI thread. */
    static String tellPeers(LoRat l) {
        try {
            JSONObject info = l.a.info, cf = info == null ? null : info.optJSONObject("config"), lo = cf == null ? null : cf.optJSONObject("lorat");
            if (lo == null) return null;
            String node = info.optString("node");
            JSONObject g = l.a.store.groupOf(node);
            JSONArray all = LoRatText.peersToTell(g, node, lo.optJSONArray("peers"));
            if (all == null) {
                note(l, g, node, lo.optJSONArray("peers"));
                return null;
            }
            // "rules" changes only what it's given: the board keeps its key, its inputs and everything else
            JSONObject r = l.ask(new JSONObject().put("cmd", "rules").put("lorat", new JSONObject().put("peers", all)), 5000);
            if (!LoRat.err(r).isEmpty()) return "couldn't tell it about its RX: " + LoRat.err(r);
            lo.put("peers", all);
            note(l, g, node, all);
            List<String> names = new ArrayList<>();
            for (int i = 0; i < all.length(); i++) names.add(l.name(all.optString(i)));
            return "told it about " + String.join(", ", names);
        } catch (Exception e) { return "couldn't tell it about its RX: " + e.getMessage(); }
    }

    /** Remembers which RXs a TX knows about, so an RX can say when its TX has to be plugged in first. */
    private static void note(LoRat l, JSONObject g, String node, JSONArray peers) throws Exception {
        JSONObject rec = g == null ? null : Store.boardIn(g, node), st = rec == null ? null : rec.optJSONObject("setup");
        if (st == null || peers == null || !"tx".equals(st.optString("side")) || peers.toString().equals(String.valueOf(st.optJSONArray("told")))) return;
        st.put("told", peers);
        l.a.store.putBoard(g.optString("id"), rec);
    }

    // ================= the reports on the phone =================

    private static File dir(MainActivity a) { File d = new File(a.getFilesDir(), "link-tests"); d.mkdirs(); return d; }

    private static String read(File f) {
        try (FileInputStream i = new FileInputStream(f)) {
            ByteArrayOutputStream o = new ByteArrayOutputStream();
            byte[] b = new byte[16384];
            for (int n; (n = i.read(b)) > 0; ) o.write(b, 0, n);
            return new String(o.toByteArray(), StandardCharsets.UTF_8);
        } catch (Exception e) { return ""; }
    }

    private void write(File f, String s) {
        File t = new File(f.getPath() + ".new");
        try (FileOutputStream o = new FileOutputStream(t)) { o.write(s.getBytes(StandardCharsets.UTF_8)); }
        catch (Exception e) { say = "Couldn't save the report on the phone: " + e.getMessage(); return; }
        if (!t.renameTo(f)) say = "Couldn't save the report on the phone";
    }

    /** Newest first. */
    private List<JSONObject> kept() {
        File[] fs = dir(a).listFiles((d, n) -> n.endsWith(".json"));
        List<JSONObject> r = new ArrayList<>();
        if (fs == null) return r;
        Arrays.sort(fs, (x, y) -> y.getName().compareTo(x.getName()));
        for (File f : fs) try { r.add(new JSONObject(read(f))); } catch (Exception ignored) {}
        return r;
    }

    private File file(JSONObject r, String end) { return new File(dir(a), String.format(Locale.ROOT, "%015d%s", r.optLong("at"), end)); }

    private void keep() {
        write(file(report, ".json"), report.toString());
        List<JSONObject> all = kept();
        for (int i = LinkReport.KEEP; i < all.size(); i++) { file(all.get(i), ".json").delete(); file(all.get(i), ".log").delete(); }
    }

    private static String clock(String how) { return new java.text.SimpleDateFormat(how, Locale.ENGLISH).format(new Date()); }

    // ================= the page =================

    @Override void build() { if (comparing) buildCompare(); else buildTest(); }

    private String plugged() { return a.info == null ? "" : a.info.optString("node"); }

    private void buildTest() {
        a.title("Link test");
        if (report == null) { List<JSONObject> k = kept(); if (!k.isEmpty()) report = k.get(0); }
        final String node = plugged();
        final JSONObject group = node.isEmpty() ? null : a.store.groupOf(node);
        final boolean second = LinkReport.second(report, node, System.currentTimeMillis());
        final boolean needTx = !second && LoRatText.txNotTold(group, node);

        LinearLayout c = a.card();
        c.setKeepScreenOn(true);
        TextView top = a.text(c, "", 16, true);
        TextView detail = a.text(c, "", 14, false);
        EditText where = a.edit(c, "", "Where are they? Like: same room");
        if (second) where.setText(report.optString("note"));
        String start = second ? "Carry on with this board" : "Start the test";
        android.widget.Button go = a.button(c, start, v -> { if (!testing) begin(where.getText().toString().trim()); });
        if (node.isEmpty() || needTx) go.setVisibility(android.view.View.GONE);
        android.widget.Button halt = a.button(c, "Stop the test", v -> { this.go = false; say = "Stopping…"; });
        TextView leave = a.text(c, "You can use the other menus while it runs. It carries on.", 13, false);
        leave.setTextColor(Cine.DIM);

        if (needTx) {
            a.guide = this; wantTx = true;                    // the TX carries on from here by itself
            say = "Plug the TX in. It was set up before this RX was, so it has to be told about it. The test then starts by itself.\nLeave this RX on its own power.";
        } else if (node.isEmpty()) say = a.guide == this ? waitingFor() : "Plug a board in to start.";
        else if (!testing && say.isEmpty()) say = second ? "" : "Both boards need their own power, so they stay on when you swap the phone over. Start with either one.";

        a.sub("Steps");
        LinearLayout sc = a.card();
        TextView steps = a.text(sc, "", 15, false);
        steps.setLineSpacing(7 * a.dp, 1f);

        LinearLayout m = a.list();
        a.row(m, "Share the report", "This report, how it compares, and the earlier ones with their raw logs, all in one file", v -> share());
        a.row(m, "Compare", "The last " + LinkReport.KEEP + " side by side, or just the ones you tick", v -> { if (testing) { a.toastPage("Wait for the test to finish"); return; } comparing = true; show(); });
        a.sub("What the words mean");
        LinearLayout w = a.card();
        for (String[] x : LoRatText.REPORT_WORDS) { a.text(w, x[0], 14, true); a.text(w, x[1], 13, false).setTextColor(Cine.DIM); }
        a.back(this::leave);

        every(250, () -> {
            JSONObject r = report;
            JSONObject[] runs = r == null ? new JSONObject[0] : LinkReport.runs(r);
            go.setVisibility(testing || plugged().isEmpty() || needTx ? android.view.View.GONE : android.view.View.VISIBLE);
            halt.setVisibility(testing ? android.view.View.VISIBLE : android.view.View.GONE);
            leave.setVisibility(testing ? android.view.View.VISIBLE : android.view.View.GONE);
            top.setText(testing ? "Testing " + (runs.length == 0 ? "" : runs[runs.length - 1].optString("name")) : node.isEmpty() || needTx || a.guide == this ? "Next board" : r != null && LinkReport.finished(r) ? "Done" : "Ready");
            detail.setText(say);
            android.text.SpannableStringBuilder b = new android.text.SpannableStringBuilder();
            for (JSONObject x : runs) steps(b, x);
            if (b.length() == 0) try { JSONObject x = new JSONObject().put("name", "").put("steps", LinkReport.steps(false)); steps(b, x); } catch (Exception ignored) {}
            steps.setText(b);
        });
        if (auto) { auto = false; if (!node.isEmpty() && !needTx) begin(where.getText().toString().trim()); }
    }

    private boolean wantTx;    // an RX's TX has to be told about it before anything else
    private boolean auto;      // the board that was asked for has been plugged in: carry straight on

    /** One board's steps, with a mark in front of each: done, failed, in progress, still to come. */
    private void steps(android.text.SpannableStringBuilder b, JSONObject run) {
        if (b.length() > 0) b.append("\n");
        if (!run.optString("name").isEmpty()) put(b, run.optString("name") + "\n", Cine.TEXT);
        JSONArray st = run.optJSONArray("steps");
        for (int i = 0; st != null && i < st.length(); i++) {
            JSONObject s = st.optJSONObject(i);
            String is = s.optString("state"), d = s.optString("detail");
            int col = is.equals(LinkReport.OK) ? 0xFF7FD08A : is.equals(LinkReport.BAD) ? 0xFFFF9D7A : is.equals(LinkReport.NOW) ? Cine.AMBER : Cine.DIM;
            String mark = is.equals(LinkReport.NOW) ? new String[]{"◐", "◓", "◑", "◒"}[(int) (System.currentTimeMillis() / 250 % 4)] : LinkReport.mark(is);
            put(b, mark + "  ", col);
            put(b, s.optString("title"), is.equals(LinkReport.WAIT) || is.equals(LinkReport.SKIP) ? Cine.DIM : Cine.TEXT);
            if (!d.isEmpty()) put(b, "  " + d, is.equals(LinkReport.BAD) ? col : Cine.DIM);
            b.append("\n");
        }
    }

    private static void put(android.text.SpannableStringBuilder b, String s, int colour) {
        int at = b.length();
        b.append(s);
        b.setSpan(new android.text.style.ForegroundColorSpan(colour), at, b.length(), android.text.Spanned.SPAN_EXCLUSIVE_EXCLUSIVE);
    }

    private String waitingFor() {
        if (wantTx) return "Plug the TX in. It carries on by itself.\nLeave the RX on its own power.";
        JSONObject[] r = report == null ? new JSONObject[0] : LinkReport.runs(report);
        if (r.length == 1 && r[0].optString("ended").equals("done")) return "Now plug in " + l.name(r[0].optString("peer")) + ". It carries on by itself.\nLeave " + r[0].optString("name") + " on its own power.";
        return "Plug the TX in. It carries on by itself.";
    }

    private void leave() {
        if (a.guide == this) a.guide = null;
        if (a.info != null) a.boardPage(); else a.home();
    }

    // ---- plugging and unplugging, while it's waiting for the other board ----

    @Override public void unplugged() { say = ""; show(); }

    @Override public void arrived() {
        String node = plugged();
        boolean asked = LinkReport.second(report, node, System.currentTimeMillis());
        JSONObject[] r = report == null ? new JSONObject[0] : LinkReport.runs(report);
        if (!asked && !wantTx && r.length == 1 && node.equals(r[0].optString("node")) && r[0].optString("ended").equals("done")) { say = "That's the same board again. Plug in " + l.name(r[0].optString("peer")) + "."; show(); return; }
        if (a.store.groupOf(node) == null) { a.guide = null; a.boardPage(); return; }     // not one of theirs
        auto = !LoRatText.txNotTold(a.store.groupOf(node), node) || asked;
        say = "";
        show();
    }

    // ================= the test =================

    private void begin(String note) {
        final boolean second = LinkReport.second(report, plugged(), System.currentTimeMillis());
        if (a.guide == this) a.guide = null;
        wantTx = false;
        try {
            if (!second) report = LinkReport.fresh(System.currentTimeMillis(), clock("d MMM yyyy, HH:mm"));
            if (!note.isEmpty() || !second) report.put("note", note);
        } catch (Exception ignored) {}
        with = a.node;
        go = true;
        testing = true;
        more = unseen = false;
        say = "";
        new Thread(() -> run(second)).start();     // not work(): that stops when the page is left
    }

    private static final String STOPPED = "it was stopped, or the board was unplugged";

    /** Leaves the rest of the test to the finally in run(). */
    private static final class Stop extends Exception { Stop(String why) { super(why); } }

    private void now(JSONObject run, String id, String detail) { LinkReport.set(run, id, LinkReport.NOW, detail); }

    private JSONObject cmd(String... kv) throws Exception { return l.cmd(kv); }

    /** One board, start to finish. On the worker. It carries on when the page is left. Stopping it, or unplugging the board, keeps what it had. */
    private void run(boolean second) {
        StringBuilder tape = new StringBuilder();
        l.tape = tape;
        JSONObject run = new JSONObject();
        String ended = STOPPED;
        try {
            run.put("when", clock("d MMM yyyy, HH:mm")).put("node", plugged()).put("name", l.name(plugged())).put("second", second).put("steps", LinkReport.steps(second)).put("pings", new JSONArray());
            report.getJSONArray("runs").put(run);

            // 1. the board itself
            now(run, LinkReport.CHECK, "");
            String told = tellPeers(l);
            JSONObject info = l.ask(cmd("cmd", "info"), 4000);
            run.put("info", info);
            l.link = null;
            l.readLink();
            if (l.link != null) run.put("link0", l.link);
            run.put("stats0", l.ask(cmd("cmd", "stats"), 4000));
            String to = l.node();
            if (second) to = LinkReport.runs(report)[0].optString("node");           // a TX can have several RXs: the one just tested
            run.put("peer", to);
            String no = LinkReport.cant(l.link);
            if (!no.isEmpty()) throw new Stop(told != null && told.startsWith("couldn't") ? told : no);
            JSONObject self = l.ask(cmd("cmd", "selftest"), 8000);
            boolean pass = self.optBoolean("pass");
            LinkReport.set(run, LinkReport.CHECK, pass ? LinkReport.OK : LinkReport.BAD, pass ? info.optString("fw").replace("lorat ", "firmware ") + (told == null ? "" : ", " + told) : self.optString("detail", LoRat.err(self)));
            l.aim(to);
            boolean slow = l.link.optBoolean("slow");

            // 2. locking on
            boolean locked = false;
            if (second) {
                long armed = LinkReport.runs(report)[0].optLong("armed_at");
                if (armed == 0 || System.currentTimeMillis() - armed > LinkReport.ARMED_MS)
                    LinkReport.set(run, LinkReport.PILOT, LinkReport.SKIP, armed == 0 ? "the first board's wasn't on" : "too long since the first board");
                else locked = pilot(run, to, slow);
            }
            if (locked) LinkReport.set(run, LinkReport.SCAN, LinkReport.SKIP, "not needed");
            else locked = scan(run, to, slow);

            if (locked) {
                // 3. pings
                int none = 0;
                for (int i = 0; i < LinkReport.PINGS && on(); i++) {
                    now(run, LinkReport.PING, i + " of " + LinkReport.PINGS + (none > 0 ? ", " + none + " not answered" : ""));
                    JSONObject r = send(slow, "ping");
                    if (!LoRat.err(r).isEmpty()) throw new Stop("a ping couldn't be sent: " + LoRat.err(r));
                    run.getJSONArray("pings").put(r);
                    if (!r.optBoolean("answered")) { none++; relock(run, to, slow); }
                }
                alive();
                LinkReport.set(run, LinkReport.PING, none <= LinkReport.PINGS / 10 ? LinkReport.OK : LinkReport.BAD, LinkReport.pingWords(run));

                // 4. the signal, each way
                now(run, LinkReport.SIGNAL, "");
                JSONObject s = send(slow, "signal");
                run.put("signal", s);
                l.readLink();
                JSONObject p = LinkReport.peer(l.link, to);
                LinkReport.set(run, LinkReport.SIGNAL, s.has("their_dbm") ? LinkReport.OK : LinkReport.BAD, s.has("their_dbm") && p != null
                        ? "SNR " + LoRatText.snr(p.optInt("snr_x2")) + " here, " + LoRatText.snr(s.optInt("their_snr_x2")) + " there" : "no answer");

                // 5. some words
                now(run, LinkReport.TEXT, "");
                if (!s.optBoolean("answered")) relock(run, to, slow);
                JSONObject t = send(slow, "send", "text", "link test");
                LinkReport.set(run, LinkReport.TEXT, t.optBoolean("answered") ? LinkReport.OK : LinkReport.BAD, t.optBoolean("answered") ? "\"link test\" got there" : LoRat.err(t).isEmpty() ? "no answer" : LoRat.err(t));
            } else for (String k : new String[]{LinkReport.PING, LinkReport.SIGNAL, LinkReport.TEXT}) LinkReport.set(run, k, LinkReport.SKIP, "no lock");

            // 6. how the board coped
            now(run, LinkReport.COPED, "");
            l.readLink();
            if (l.link != null) run.put("link1", l.link);
            JSONObject st = l.ask(cmd("cmd", "stats"), 4000), ch = st.optJSONObject("chip"), c0 = run.getJSONObject("stats0").optJSONObject("chip");
            run.put("stats1", st);
            alive();
            if (ch == null) LinkReport.set(run, LinkReport.COPED, LinkReport.BAD, "no numbers from the board");
            else {
                long lost = ch.optLong("lost_samples") - (c0 == null ? 0 : c0.optLong("lost_samples"));
                boolean ok = ch.optInt("core0_busy_pct") < 100 && ch.optInt("core1_busy_pct") < 100 && !l.link.optBoolean("too_hot");
                LinkReport.set(run, LinkReport.COPED, ok ? LinkReport.OK : LinkReport.BAD, "busiest core " + Math.max(ch.optInt("core0_busy_pct"), ch.optInt("core1_busy_pct")) + "%, "
                        + l.link.optInt("temp_x10") / 10.0 + " °C, " + Math.max(0, lost) + " samples lost");
            }

            // 7. the first board leaves its pilot carrier on for the second one to find
            if (!second) {
                now(run, LinkReport.ARM, "");
                JSONObject r = l.ask(cmd("cmd", "lorat", "do", "pilot"), 5000);
                boolean on = LoRat.err(r).isEmpty();
                if (on) run.put("armed_at", System.currentTimeMillis());
                LinkReport.set(run, LinkReport.ARM, on ? LinkReport.OK : LinkReport.BAD, on ? "on for 10 minutes" : LoRat.err(r));
            }
            ended = "done";
        } catch (Stop e) { ended = e.getMessage(); }
        catch (Exception e) { if (on()) ended = String.valueOf(e.getMessage()); }
        finally {
            l.tape = null;
            LinkReport.close(run, ended);
            try { run.put("ended", ended).put("done_at", System.currentTimeMillis()); } catch (Exception ignored) {}
            synchronized (tape) { write(file(report, ".log"), read(file(report, ".log")) + "\n--- " + run.optString("name") + ", " + run.optString("when") + "\n" + tape); }
            keep();
            final boolean done = ended.equals("done");
            more = done && !second;
            say = !done ? "Stopped: " + ended + "." : more ? "" : "Both boards are done. Share the report, or compare it with the ones before.";
            unseen = true;                             // before testing, so the line on the other pages never drops out
            testing = false;
            ui.post(() -> { if (a.live == this) { unseen = false; if (more) { a.guide = this; say = waitingFor(); } } });
        }
    }

    private void alive() throws Stop { if (!on()) throw new Stop(STOPPED); }

    /**
     * A message, once the board is free to send it. It sends some of its own: a time check straight after a lock, for one. Until that's done it
     * turns ours down, which says nothing about the link.
     */
    private JSONObject send(boolean slow, String what, String... extra) throws Exception {
        long t0 = System.currentTimeMillis();
        while (true) {
            JSONObject r = l.tool(what, extra);
            alive();
            if (!LinkReport.busy(LoRat.err(r)) || System.currentTimeMillis() - t0 > LinkReport.busyS(slow) * 1000L) return r;
            sleep(1500);
        }
    }

    /** A message with no answer in five tries ends the session, so the boards lock again before the next one. */
    private void relock(JSONObject run, String to, boolean slow) throws Exception {
        long t0 = System.currentTimeMillis();
        for (boolean first = true; ; first = false) {
            l.readLink();
            alive();
            if (LinkReport.locked(LinkReport.peer(l.link, to))) return;
            if (first) run.put("lock_drops", run.optInt("lock_drops") + 1);
            if (System.currentTimeMillis() - t0 > LinkReport.relockS(slow) * 1000L) throw new Stop("the lock was lost, and didn't come back in " + LinkReport.relockS(slow) / 60 + " minutes");
            sleep(1500);
        }
    }

    private boolean scan(JSONObject run, String to, boolean slow) throws Exception {
        long t0 = System.currentTimeMillis();
        for (boolean first = true; ; first = false) {
            alive();
            if (!first) l.readLink();
            JSONObject p = LinkReport.peer(l.link, to);
            long ms = System.currentTimeMillis() - t0;
            if (LinkReport.locked(p)) {
                run.put("locked", true).put("locked_ms", ms).put("already", first);
                LinkReport.set(run, LinkReport.SCAN, LinkReport.OK, (first ? "already locked" : Math.max(1, ms / 1000) + " s") + ", CFO " + LoRatText.khz(p.optInt("xtal_hz")));
                return true;
            }
            if (ms > LinkReport.scanS(slow) * 1000L) { LinkReport.set(run, LinkReport.SCAN, LinkReport.BAD, LinkReport.noLock(p, LinkReport.scanS(slow) / 60)); return false; }
            now(run, LinkReport.SCAN, ms / 1000 + " s" + (p != null && p.has("search_of") ? ", place " + p.optInt("search_at") + " of " + p.optInt("search_of") : ""));
            sleep(1500);
        }
    }

    private boolean pilot(JSONObject run, String to, boolean slow) throws Exception {
        now(run, LinkReport.PILOT, "");
        run.put("pilot_try", true);
        JSONObject r = l.ask(cmd("cmd", "lorat", "do", "pilot"), 5000);
        if (!LoRat.err(r).isEmpty()) { LinkReport.set(run, LinkReport.PILOT, LinkReport.BAD, LoRat.err(r)); return false; }
        long t0 = System.currentTimeMillis();
        while (true) {
            sleep(1000);
            alive();
            l.readLink();
            JSONObject p = LinkReport.peer(l.link, to), q = l.link == null ? null : l.link.optJSONObject("pilot");
            long ms = System.currentTimeMillis() - t0;
            if (LinkReport.locked(p)) {
                int took = q != null && q.optInt("took_ms") > 0 ? q.optInt("took_ms") : (int) ms;
                run.put("locked", true).put("pilot_ms", took);
                LinkReport.set(run, LinkReport.PILOT, LinkReport.OK, Math.max(1, Math.round(took / 1000f)) + " s, CFO " + LoRatText.khz(p.optInt("xtal_hz")));
                return true;
            }
            if (ms > LinkReport.pilotS(slow) * 1000L) {
                l.ask(new JSONObject().put("cmd", "lorat").put("do", "pilot").put("stop", 1), 5000);
                LinkReport.set(run, LinkReport.PILOT, LinkReport.BAD, "no lock in " + LinkReport.pilotS(slow) / 60 + " minutes. Did the first board stay powered?");
                return false;
            }
            now(run, LinkReport.PILOT, ms / 1000 + " s" + (q != null && q.optInt("tones") > 0 ? ", carrier heard" : ""));
        }
    }

    // ================= sharing and comparing =================

    private void share() {
        if (testing) { a.toastPage("Wait for the test to finish"); return; }
        if (report == null) { a.toastPage("Run a test first"); return; }
        List<JSONObject> older = new ArrayList<>();
        for (JSONObject r : kept()) if (r.optLong("at") < report.optLong("at")) older.add(r);
        String v;
        try { v = a.getPackageManager().getPackageInfo(a.getPackageName(), 0).versionName; } catch (Exception e) { v = "?"; }
        StringBuilder logs = new StringBuilder(read(file(report, ".log")));
        for (JSONObject r : older) logs.append("\n\n===== an earlier test, ").append(r.optString("when")).append(" =====\n").append(LinkReport.text(r, new ArrayList<>(), read(file(r, ".log")), v));
        String words = LinkReport.text(report, older, logs.toString(), v);
        a.shareFiles(Collections.singletonMap("LoRat link test report.txt", words.getBytes(StandardCharsets.UTF_8)), "LoRat link test report", "The report first, then the raw log. No keys are in it.");
    }

    private void buildCompare() {
        a.title("Compare link tests");
        final List<JSONObject> all = kept();
        a.back(() -> { comparing = false; show(); });
        if (all.size() < 2) { a.text(a.card(), all.isEmpty() ? "No link tests yet." : "There's only one so far. Run another and it can be compared.", 15, false); return; }
        LinearLayout pick = a.card();
        a.text(pick, "Tick two or more. The newest is first.", 14, false);
        List<CheckBox> boxes = new ArrayList<>();
        for (JSONObject r : all) boxes.add(a.check(pick, r.optString("when") + (r.optString("note").isEmpty() ? "" : ", " + r.optString("note")), !left.contains(r.optLong("at"))));
        LinearLayout ac = a.card();
        TextView title = a.text(ac, "", 16, true);
        TextView words = a.text(ac, "", 15, false);
        LinearLayout tc = a.card();
        HorizontalScrollView hs = new HorizontalScrollView(a);
        TextView table = new TextView(a);
        table.setTypeface(Cine.MONO);
        table.setTextSize(12);
        table.setTextColor(0xFFC9C5BE);
        table.setHorizontallyScrolling(true);
        hs.addView(table);
        tc.addView(hs);
        a.text(tc, "Slide it sideways for the older ones.", 12, false).setTextColor(Cine.DIM);
        Runnable draw = () -> {
            List<JSONObject> on = new ArrayList<>();
            left.clear();
            for (int i = 0; i < all.size(); i++) if (boxes.get(i).isChecked()) on.add(all.get(i)); else left.add(all.get(i).optLong("at"));
            if (on.size() < 2) { title.setText(""); words.setText("Tick at least two."); table.setText(""); return; }
            title.setText("The newest against " + (on.size() == 2 ? "the other" : "the one before"));
            words.setText("•  " + String.join("\n•  ", LinkReport.against(on.get(0), on.get(1))));
            table.setText(LinkReport.table(on));
        };
        for (CheckBox b : boxes) b.setOnCheckedChangeListener((x, y) -> draw.run());
        draw.run();
    }
}
