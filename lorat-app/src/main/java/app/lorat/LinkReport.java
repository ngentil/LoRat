package app.lorat;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * A link test report: what one test found on each board, in words, and how it compares with the ones before.
 * Kept as JSON: {"at","when","note","runs":[{"when","node","name","peer","second","steps":[{"id","title","state","detail"}],"info","link0",
 * "stats0","link1","stats1","locked","locked_ms","already","pilot_try","pilot_ms","pings":[...],"signal","armed_at","ended"}]}.
 * No Android in it, so the PC tests run it (pctest/LinkReportTest).
 */
final class LinkReport {
    private LinkReport() {}

    static final int PINGS = 20, KEEP = 10;
    static final String WAIT = "wait", NOW = "now", OK = "ok", BAD = "bad", SKIP = "skip";
    static final String CHECK = "check", SCAN = "scan", PILOT = "pilot", PING = "ping", SIGNAL = "signal", TEXT = "text", COPED = "coped", ARM = "arm";

    /** How long to wait for a lock. The longest seen on simulated boards: a scan 4 minutes, 11 in slow mode. A pilot carrier 86 s, 138 in slow mode. */
    static int scanS(boolean slow) { return slow ? 900 : 600; }
    static int pilotS(boolean slow) { return slow ? 300 : 180; }
    /** How long the board may be busy with messages of its own before a test gives up: its time check, or five tries at finding its peer again. */
    static int busyS(boolean slow) { return slow ? 180 : 60; }
    /** How long to wait for a lock that was lost. Both boards know where the other is by then, so it's quicker than the first time. */
    static int relockS(boolean slow) { return slow ? 600 : 180; }
    /** The board is sending something else, so it turned this down (startTool in lorat.cpp). */
    static boolean busy(String err) { return err.startsWith("A message is still going out"); }
    /** A pilot carrier runs for 10 minutes. After this long there isn't enough of the first board's left to try it. */
    static final long ARMED_MS = 8 * 60000L;

    static JSONObject fresh(long at, String when) {
        try { return new JSONObject().put("at", at).put("when", when).put("runs", new JSONArray()); } catch (JSONException e) { throw new IllegalStateException(e); }
    }

    // ---- the steps ----

    /** The first board scans, then leaves its pilot carrier on. The second one locks on to that. */
    static JSONArray steps(boolean second) throws JSONException {
        String[][] s = second
                ? new String[][]{{CHECK, "Check the board"}, {PILOT, "Lock by pilot carrier"}, {SCAN, "Lock by scan"}, {PING, PINGS + " pings"}, {SIGNAL, "Signal both ways"}, {TEXT, "A short message"}, {COPED, "How the board coped"}}
                : new String[][]{{CHECK, "Check the board"}, {SCAN, "Lock by scan"}, {PING, PINGS + " pings"}, {SIGNAL, "Signal both ways"}, {TEXT, "A short message"}, {COPED, "How the board coped"}, {ARM, "Leave the pilot carrier on"}};
        JSONArray a = new JSONArray();
        for (String[] x : s) a.put(new JSONObject().put("id", x[0]).put("title", x[1]).put("state", WAIT));
        return a;
    }

    static void set(JSONObject run, String id, String state, String detail) {
        JSONArray a = run.optJSONArray("steps");
        for (int i = 0; a != null && i < a.length(); i++) {
            JSONObject s = a.optJSONObject(i);
            if (!s.optString("id").equals(id)) continue;
            try { s.put("state", state).put("detail", detail); } catch (JSONException ignored) {}
        }
    }

    /** Whatever hasn't been done when a run stops: the one in progress failed, the rest were never tried. */
    static void close(JSONObject run, String why) {
        JSONArray a = run.optJSONArray("steps");
        for (int i = 0; a != null && i < a.length(); i++) {
            JSONObject s = a.optJSONObject(i);
            String st = s.optString("state");
            try {
                if (st.equals(NOW)) s.put("state", BAD).put("detail", why);
                else if (st.equals(WAIT)) s.put("state", SKIP).put("detail", "not reached");
            } catch (JSONException ignored) {}
        }
    }

    static String mark(String state) {
        switch (state) { case OK: return "✓"; case BAD: return "✗"; case SKIP: return "–"; case NOW: return "▸"; default: return "○"; }
    }

    private static int count(JSONObject run, String state) {
        JSONArray a = run.optJSONArray("steps");
        int n = 0;
        for (int i = 0; a != null && i < a.length(); i++) if (a.optJSONObject(i).optString("state").equals(state)) n++;
        return n;
    }

    /** The second board of this report: another board, plugged in after the first one's run, and the one the first was talking to. */
    static boolean second(JSONObject report, String node, long now) {
        JSONArray r = report == null ? null : report.optJSONArray("runs");
        return r != null && r.length() == 1 && !node.isEmpty() && node.equals(r.optJSONObject(0).optString("peer")) && now - r.optJSONObject(0).optLong("done_at", report.optLong("at")) < 3600000L;
    }

    static boolean finished(JSONObject report) { JSONArray r = report.optJSONArray("runs"); return r != null && r.length() >= 2; }

    // ---- what the board says ----

    static JSONObject peer(JSONObject link, String node) {
        JSONArray ps = link == null ? null : link.optJSONArray("partners");
        for (int i = 0; ps != null && i < ps.length(); i++) if (node.equals(ps.optJSONObject(i).optString("node"))) return ps.optJSONObject(i);
        return null;
    }

    static boolean locked(JSONObject peer) { return peer != null && peer.optBoolean("session") && peer.optBoolean("reached"); }

    /** It has read a message from the peer, but nothing has shown that the peer can read this board's. Half a lock. */
    static boolean oneWay(JSONObject peer) { return peer != null && !locked(peer) && peer.optInt("heard_s_ago", -1) >= 0; }

    static String noLock(JSONObject peer, int minutes) {
        return oneWay(peer) ? "one way only in " + minutes + " minutes. This board has heard its peer, but nothing shows that the peer hears it" : "no lock in " + minutes + " minutes";
    }

    /** Why a run can't start, or "" if it can. */
    static String cant(JSONObject link) {
        if (link == null) return "the board didn't answer";
        if (!link.optBoolean("psram")) return "the board has no PSRAM";
        if (!link.optBoolean("radio")) return "the radio didn't start";
        if (!link.optBoolean("set_up")) return "it isn't set up with a peer yet";
        return "";
    }

    /** {answered, first try, all of them, sum of round trips} over some runs. */
    private static int[] pings(JSONObject... runs) {
        int[] n = new int[4];
        for (JSONObject run : runs) {
            JSONArray p = run.optJSONArray("pings");
            for (int i = 0; p != null && i < p.length(); i++) {
                JSONObject g = p.optJSONObject(i);
                n[2]++;
                if (!g.optBoolean("answered")) continue;
                n[0]++; n[3] += g.optInt("rtt_ms");
                if (g.optInt("tries", 1) <= 1) n[1]++;
            }
        }
        return n;
    }

    static String pingWords(JSONObject run) { int[] n = pings(run); return n[0] + " of " + n[2] + " answered, " + n[1] + " first try"; }

    private static String secs(double ms) { return Math.max(1, Math.round(ms / 1000)) + " s"; }

    static String lockWords(JSONObject run) {
        if (run.optInt("pilot_ms") > 0) return "by pilot carrier in " + secs(run.optInt("pilot_ms"));
        if (!run.optBoolean("locked")) return oneWay(peer(run.optJSONObject(run.has("link1") ? "link1" : "link0"), run.optString("peer"))) ? "one way only: it has heard its peer, with no proof that the peer hears it" : "no";
        return run.optBoolean("already") ? "already locked at the start" : "by scan, " + secs(run.optInt("locked_ms")) + " into the test";
    }

    static String headline(JSONObject run) {
        int bad = count(run, BAD), ok = count(run, OK);
        return (bad == 0 && run.optString("ended").equals("done") ? "All " + ok + " steps passed" : ok + " steps passed, " + bad + " failed")
                + (pings(run)[2] > 0 ? ". Pings: " + pingWords(run) : "");
    }

    // ---- the report ----

    /** The whole file: the results, how they compare, then everything the boards said. older: the ones before it, newest first. */
    static String text(JSONObject r, List<JSONObject> older, String log, String app) {
        StringBuilder b = new StringBuilder("LoRat link test report\n").append(r.optString("when")).append("\n");
        if (!r.optString("note").isEmpty()) b.append("Where: ").append(r.optString("note")).append("\n");
        b.append("App: ").append(app).append("\n\nIN SHORT\n");
        JSONObject[] runs = runs(r);
        for (JSONObject x : runs) b.append("  ").append(x.optString("name")).append(": ").append(headline(x)).append("\n");
        if (runs.length < 2) b.append("  Only one board has been tested, so the other one's side is missing\n");
        for (int i = 0; i < runs.length; i++) run(b, i + 1, runs[i]);
        if (!older.isEmpty()) {
            b.append("\nAGAINST THE ONE BEFORE (").append(older.get(0).optString("when")).append(")\n");
            for (String l : against(r, older.get(0))) b.append("  ").append(l).append("\n");
            List<JSONObject> all = new ArrayList<>();
            all.add(r); all.addAll(older);
            b.append("\nTHE LAST ").append(all.size()).append(", newest first\n").append(table(all));
        }
        return b.append("\nRAW LOG: everything the app asked and the boards answered. No keys are in it.\n").append(log).toString();
    }

    static JSONObject[] runs(JSONObject r) {
        JSONArray a = r.optJSONArray("runs");
        JSONObject[] x = new JSONObject[a == null ? 0 : a.length()];
        for (int i = 0; i < x.length; i++) x[i] = a.optJSONObject(i);
        return x;
    }

    private static void line(StringBuilder b, String what, String is) { b.append(String.format(Locale.ROOT, "  %-18s%s\n", what, is)); }

    private static void run(StringBuilder b, int no, JSONObject run) {
        JSONObject info = or(run, "info"), a = or(run, "link0"), z = run.has("link1") ? or(run, "link1") : a;
        b.append("\nBOARD ").append(no).append(": ").append(run.optString("name")).append(", ").append(run.optString("when")).append("\n");
        JSONArray st = run.optJSONArray("steps");
        for (int i = 0; st != null && i < st.length(); i++) {
            JSONObject s = st.optJSONObject(i);
            b.append("  ").append(mark(s.optString("state"))).append(" ").append(s.optString("title")).append(s.optString("detail").isEmpty() ? "" : ": " + s.optString("detail")).append("\n");
        }
        b.append("Settings\n");
        line(b, "Firmware", info.optString("fw", "?"));
        line(b, "Mode", a.optBoolean("slow") ? "slow" : "normal");
        line(b, "Channel", a.optLong("khz") / 1000.0 + " MHz");
        line(b, "TX power", LoRatText.power(a.optInt("dbm"), a.optInt("boost")) + " (not measured)");
        line(b, "RX gain", String.valueOf(a.optInt("gain")));
        b.append("Result\n");
        line(b, "Lock", lockWords(run));
        JSONObject p = peer(z, run.optString("peer"));
        if (p != null && p.has("xtal_hz")) line(b, "CFO", LoRatText.khz(p.optInt("xtal_hz")));
        else if (p != null && p.has("search_of")) line(b, "Scan got to", p.optInt("search_at") + " of " + p.optInt("search_of"));
        JSONObject pc = z.optJSONObject("pilot");
        if (run.optBoolean("pilot_try") && pc != null) line(b, "Pilot carriers", pc.optInt("sent") + " sent, " + pc.optInt("tones") + " followed");
        int[] n = pings(run);
        if (n[2] > 0) {
            JSONArray g = run.optJSONArray("pings");
            StringBuilder each = new StringBuilder();
            for (int i = 0; i < g.length(); i++) each.append(i == 0 ? "" : " ").append(g.optJSONObject(i).optBoolean("answered") ? String.valueOf(g.optJSONObject(i).optInt("tries", 1)) : "-");
            line(b, "Pings", pingWords(run));
            line(b, "Tries for each", each + "   (- is no answer)");
            if (run.optInt("lock_drops") > 0) line(b, "Lock lost", run.optInt("lock_drops") + (run.optInt("lock_drops") == 1 ? " time" : " times"));
            if (n[0] > 0) line(b, "Round trip", n[3] / n[0] + " ms on average");
        } else line(b, "Pings", "none sent");
        if (p != null && p.optInt("heard_s_ago", -1) >= 0) line(b, "Heard here", "RSSI " + p.optInt("dbm") + " dBm, SNR " + LoRatText.snr(p.optInt("snr_x2")));
        JSONObject sig = or(run, "signal");
        if (sig.has("their_dbm")) line(b, "Heard by the peer", "RSSI " + sig.optInt("their_dbm") + " dBm, SNR " + LoRatText.snr(sig.optInt("their_snr_x2")));
        JSONObject s1 = run.optJSONObject("stats1");
        b.append("Board\n");
        line(b, "Chip", z.optInt("temp_x10") / 10.0 + " °C" + (z.optBoolean("too_hot") ? ", too hot to send" : ""));
        if (s1 != null) {
            JSONObject c = or(s1, "chip"), air = or(s1, "air");
            line(b, "Core 0 and 1 busy", c.optInt("core0_busy_pct") + "%, " + c.optInt("core1_busy_pct") + "%");
            line(b, "RX duty cycle", c.optInt("heard_pct") + "%");
            line(b, "Samples lost", c.optLong("lost_samples") + (lost(run) >= 0 ? ", " + lost(run) + " of them in this test" : ""));
            line(b, "Runs that failed", c.optLong("run_fails") + " of " + c.optLong("runs"));
            if (!LoRatText.clockJumps(c).isEmpty()) line(b, "Clock jumped", LoRatText.clockJumps(c));
            if (c.has("stack0_left")) line(b, "Stack never used", c.optInt("stack0_left") + " and " + c.optInt("stack1_left") + " bytes");
            // The board counts an answer it didn't read as too weak as well, even if none was sent. So those are taken off
            int missed = air.optInt("answers_missed");
            line(b, "Answers not read", missed + "   (none came, or it was too weak)");
            line(b, "Others too weak", String.valueOf(Math.max(0, air.optInt("too_weak") - missed)));
        }
        for (String k : new String[]{"start", "listening"}) if (!info.optString(k).isEmpty()) line(b, k.equals("start") ? "Last start" : "Listening check", info.optString(k).replace("\n", " "));
        if (!run.optString("ended").equals("done")) line(b, "Ended early", run.optString("ended").isEmpty() ? "the page was closed, or the board was unplugged" : run.optString("ended"));
    }

    private static long lost(JSONObject run) {
        JSONObject a = or(or(run, "stats0"), "chip"), z = or(or(run, "stats1"), "chip");
        long d = z.optLong("lost_samples") - a.optLong("lost_samples");
        return a.has("lost_samples") && z.has("lost_samples") && d >= 0 ? d : -1;
    }

    private static JSONObject or(JSONObject o, String k) { JSONObject x = o.optJSONObject(k); return x == null ? new JSONObject() : x; }

    // ---- comparing ----

    /** One number out of a report. better: 1 if higher is better, -1 if lower is, 0 if it's neither. */
    static final class Measure {
        final String name, unit;
        final int better, places;
        final double least;                       // a smaller change than this is no change
        Measure(String name, String unit, int better, int places, double least) { this.name = name; this.unit = unit; this.better = better; this.places = places; this.least = least; }
        String show(double v) { return Double.isNaN(v) ? "-" : String.format(Locale.ROOT, "%." + places + "f%s", v, unit); }
    }

    static final Measure[] MEASURES = {
            new Measure("Lock by scan", " s", -1, 0, 5), new Measure("Lock by pilot", " s", -1, 0, 3), new Measure("Pings answered", "%", 1, 0, 1), new Measure("First try", "%", 1, 0, 3),
            new Measure("Round trip", " ms", -1, 0, 20), new Measure("SNR, weaker way", " dB", 1, 1, 1), new Measure("RSSI, weaker way", " dBm", 1, 0, 2), new Measure("CFO", " kHz", 0, 1, .3),
            new Measure("Samples lost", "", -1, 0, 1), new Measure("Lowest RX duty", "%", 1, 0, 2), new Measure("Hottest chip", " °C", -1, 1, 1),
    };

    /** The numbers, in MEASURES' order. NaN: not measured. Both boards count towards each one. */
    static double[] values(JSONObject r) {
        double[] v = new double[MEASURES.length];
        java.util.Arrays.fill(v, Double.NaN);
        JSONObject[] runs = runs(r);
        int[] n = pings(runs);
        if (n[2] > 0) { v[2] = 100.0 * n[0] / n[2]; v[3] = 100.0 * n[1] / n[2]; }
        if (n[0] > 0) v[4] = (double) n[3] / n[0];
        for (JSONObject x : runs) {
            if (x.optBoolean("locked") && !x.optBoolean("already") && x.optInt("pilot_ms") == 0) v[0] = x.optInt("locked_ms") / 1000.0;
            if (x.optInt("pilot_ms") > 0) v[1] = x.optInt("pilot_ms") / 1000.0;
            JSONObject z = or(x, "link1"), p = peer(z, x.optString("peer")), sig = or(x, "signal"), c = or(or(x, "stats1"), "chip");
            if (p != null && p.optInt("heard_s_ago", -1) >= 0) { v[5] = least(v[5], p.optInt("snr_x2") / 2.0); v[6] = least(v[6], p.optInt("dbm")); }
            if (sig.has("their_dbm")) { v[5] = least(v[5], sig.optInt("their_snr_x2") / 2.0); v[6] = least(v[6], sig.optInt("their_dbm")); }
            if (p != null && p.has("xtal_hz") && Double.isNaN(v[7])) v[7] = p.optInt("xtal_hz") / 1000.0;      // as the first board sees it
            if (lost(x) >= 0) v[8] = (Double.isNaN(v[8]) ? 0 : v[8]) + lost(x);
            if (c.has("heard_pct")) v[9] = least(v[9], c.optInt("heard_pct"));
            if (z.has("temp_x10")) v[10] = Double.isNaN(v[10]) ? z.optInt("temp_x10") / 10.0 : Math.max(v[10], z.optInt("temp_x10") / 10.0);
        }
        return v;
    }

    private static double least(double a, double b) { return Double.isNaN(a) ? b : Math.min(a, b); }

    /** The settings a comparison has to be read with. */
    private static String setup(JSONObject r) {
        JSONObject[] runs = runs(r);
        JSONObject a = runs.length == 0 ? new JSONObject() : or(runs[0], "link0");
        return (a.optBoolean("slow") ? "slow" : "normal") + ", " + a.optInt("dbm") + (a.optInt("boost") > 0 ? "+" + a.optInt("boost") : "") + " dBm, gain " + a.optInt("gain") + ", " + a.optLong("khz") / 1000.0 + " MHz";
    }

    private static String fw(JSONObject r) { JSONObject[] x = runs(r); return x.length == 0 ? "?" : or(x[0], "info").optString("fw", "?").replace("lorat ", ""); }

    /** What changed from one report to a newer one, a line each. */
    static List<String> against(JSONObject now, JSONObject then) {
        List<String> l = new ArrayList<>();
        if (!fw(now).equals(fw(then))) l.add("Firmware: " + fw(now) + ", was " + fw(then));
        if (!setup(now).equals(setup(then))) l.add("Careful, the settings differ: " + setup(now) + ", was " + setup(then));
        if (!now.optString("note").equals(then.optString("note"))) l.add("Where: " + blank(now.optString("note")) + ", was " + blank(then.optString("note")));
        double[] a = values(now), b = values(then);
        StringBuilder same = new StringBuilder();
        for (int i = 0; i < a.length; i++) {
            Measure m = MEASURES[i];
            if (Double.isNaN(a[i]) && Double.isNaN(b[i])) continue;
            if (Double.isNaN(a[i]) || Double.isNaN(b[i])) { l.add(m.name + ": " + (Double.isNaN(a[i]) ? "not measured" : m.show(a[i])) + ", was " + (Double.isNaN(b[i]) ? "not measured" : m.show(b[i]))); continue; }
            double d = a[i] - b[i];
            if (Math.abs(d) < m.least) { same.append(same.length() == 0 ? "" : ", ").append(m.name); continue; }
            l.add(m.name + ": " + m.show(a[i]) + ", was " + m.show(b[i]) + (m.better == 0 ? "" : d * m.better > 0 ? ". Better" : ". Worse"));
        }
        if (same.length() > 0) l.add("About the same: " + same);
        return l;
    }

    private static String blank(String s) { return s.isEmpty() ? "not said" : s; }

    /** Reports side by side, a column each, in fixed-width letters. */
    static String table(List<JSONObject> rs) {
        StringBuilder b = new StringBuilder();
        List<double[]> v = new ArrayList<>();
        for (JSONObject r : rs) v.add(values(r));
        row(b, "", rs, r -> r.optString("when").replaceFirst(" \\d{4},", ""));
        row(b, "Where", rs, r -> r.optString("note").isEmpty() ? "-" : r.optString("note"));
        row(b, "Firmware", rs, LinkReport::fw);
        row(b, "Mode", rs, r -> setup(r).split(", ")[0]);
        row(b, "TX power", rs, r -> setup(r).split(", ")[1]);
        row(b, "RX gain", rs, r -> setup(r).split(", ")[2].replace("gain ", ""));
        for (int i = 0; i < MEASURES.length; i++) {
            b.append(String.format(Locale.ROOT, "%-17s", MEASURES[i].name));
            for (double[] x : v) b.append(String.format(Locale.ROOT, "%14s", MEASURES[i].show(x[i])));
            b.append("\n");
        }
        return b.toString();
    }

    private interface Cell { String of(JSONObject r); }

    private static void row(StringBuilder b, String name, List<JSONObject> rs, Cell c) {
        b.append(String.format(Locale.ROOT, "%-17s", name));
        for (JSONObject r : rs) { String s = c.of(r); b.append(String.format(Locale.ROOT, "%14s", s.length() > 13 ? s.substring(0, 12) + "…" : s)); }
        b.append("\n");
    }
}
