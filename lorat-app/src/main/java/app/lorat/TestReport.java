package app.lorat;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.util.Locale;

/**
 * A test report that fills itself in: what one test found on each board, in words, with everything the boards said underneath.
 * It's kept as JSON: {"note","runs":[{"when","node","name","info","link0","stats0","link1","stats1","locked","locked_ms","pilot",
 * "pings":[...],"signal","ended"}],"log"}. No Android in it, so the PC tests run it (pctest/TestReportTest).
 */
final class TestReport {
    private TestReport() {}

    static final int PINGS = 10;
    /** How long to wait for the boards to lock on. The longest seen on simulated boards was 4 minutes, and 11 in slow mode. */
    static int waitS(boolean slow) { return slow ? 900 : 600; }

    static JSONObject fresh() {
        try { return new JSONObject().put("runs", new JSONArray()).put("log", ""); } catch (JSONException e) { throw new IllegalStateException(e); }
    }

    /** The peer this run is about, from a "lorat" object. */
    static JSONObject peer(JSONObject link, String node) {
        JSONArray ps = link == null ? null : link.optJSONArray("partners");
        for (int i = 0; ps != null && i < ps.length(); i++) if (node.equals(ps.optJSONObject(i).optString("node"))) return ps.optJSONObject(i);
        return null;
    }

    static boolean locked(JSONObject peer) { return peer != null && peer.optBoolean("session") && peer.optBoolean("reached"); }

    /** Why a run can't start, or "" if it can. */
    static String cant(JSONObject link) {
        if (link == null) return "The board didn't answer";
        if (!link.optBoolean("psram")) return "The board has no PSRAM";
        if (!link.optBoolean("radio")) return "The radio didn't start";
        if (!link.optBoolean("set_up")) return "The board isn't set up with a peer yet";
        return "";
    }

    static int answered(JSONObject run) { return count(run, 5); }

    private static int count(JSONObject run, int tries) {
        JSONArray p = run.optJSONArray("pings");
        int n = 0;
        for (int i = 0; p != null && i < p.length(); i++) if (p.optJSONObject(i).optBoolean("answered") && p.optJSONObject(i).optInt("tries", 1) <= tries) n++;
        return n;
    }

    /** One run, in a line. */
    static String headline(JSONObject run) {
        JSONArray p = run.optJSONArray("pings");
        int n = p == null ? 0 : p.length();
        String s = !run.optBoolean("locked") ? "Didn't lock" : how(run) + (n == 0 ? "" : ". " + answered(run) + " of " + n + " pings answered, " + count(run, 1) + " first try");
        String end = run.optString("ended");
        return s + (end.equals("done") || end.isEmpty() ? "" : ". " + end);
    }

    private static String how(JSONObject run) {
        if (run.optInt("pilot_ms") > 0) return "Locked by pilot carrier in " + secs(run.optInt("pilot_ms"));
        if (run.optBoolean("already")) return "Already locked at the start";
        return "Locked " + secs(run.optInt("locked_ms")) + " into the run, " + (run.optBoolean("pilot") ? "pilot carrier on" : "by scan");
    }

    private static String secs(int ms) { return Math.max(1, Math.round(ms / 1000f)) + " s"; }

    /** The whole report: the results first, then everything the boards said. */
    static String text(JSONObject r, String app) {
        StringBuilder b = new StringBuilder("LoRat test report\n");
        if (!r.optString("note").isEmpty()) b.append("Where: ").append(r.optString("note")).append("\n");
        b.append("App: ").append(app).append("\n\nIN SHORT\n");
        JSONArray runs = r.optJSONArray("runs");
        int n = runs == null ? 0 : runs.length();
        if (n == 0) b.append("Nothing has been run yet\n");
        for (int i = 0; i < n; i++) b.append(i + 1).append(". ").append(runs.optJSONObject(i).optString("name")).append(": ").append(headline(runs.optJSONObject(i))).append("\n");
        if (n > 0 && !twoBoards(runs)) b.append("Only one board has been run, so the other one's side is missing\n");
        for (int i = 0; i < n; i++) run(b, i + 1, runs.optJSONObject(i));
        b.append("\nRAW LOG: everything the app asked and the boards answered. No keys are in it.\n").append(r.optString("log"));
        return b.toString();
    }

    static boolean twoBoards(JSONArray runs) {
        for (int i = 1; i < runs.length(); i++) if (!runs.optJSONObject(i).optString("node").equals(runs.optJSONObject(0).optString("node"))) return true;
        return false;
    }

    private static void line(StringBuilder b, String what, String is) { b.append(String.format(Locale.ROOT, "  %-18s%s\n", what, is)); }

    private static void run(StringBuilder b, int no, JSONObject run) {
        JSONObject info = or(run, "info"), a = or(run, "link0"), z = run.has("link1") ? or(run, "link1") : a;
        b.append("\nRUN ").append(no).append(": ").append(run.optString("name")).append(", ").append(run.optString("when")).append("\n");
        b.append("Settings\n");
        line(b, "Firmware", info.optString("fw", "?"));
        line(b, "Mode", a.optBoolean("slow") ? "slow" : "normal");
        line(b, "Channel", a.optLong("khz") / 1000.0 + " MHz");
        line(b, "TX power", LoRatText.power(a.optInt("dbm"), a.optInt("boost")) + " (not measured)");
        line(b, "RX gain", String.valueOf(a.optInt("gain")));
        if (a.has("khz") && (a.optInt("gain") != z.optInt("gain") || a.optInt("dbm") != z.optInt("dbm") || a.optInt("boost") != z.optInt("boost") || a.optBoolean("slow") != z.optBoolean("slow")))
            line(b, "Careful", "a setting was changed during the run");

        b.append("Result\n");
        line(b, "Lock", run.optBoolean("locked") ? how(run) : "no");
        JSONObject p0 = peer(a, run.optString("peer")), p1 = peer(z, run.optString("peer"));
        if (p1 != null && p1.has("xtal_hz")) {
            line(b, "CFO", LoRatText.khz(p1.optInt("xtal_hz")));
            if (run.optBoolean("already") && p0 != null && p0.has("xtal_hz")) line(b, "Drift in the run", (p1.optInt("xtal_hz") - p0.optInt("xtal_hz")) + " Hz");
        } else if (p1 != null && p1.has("search_of")) line(b, "Scan got to", p1.optInt("search_at") + " of " + p1.optInt("search_of"));
        JSONObject pc = z.optJSONObject("pilot");
        if (pc != null && (pc.optBoolean("on") || pc.optInt("took_ms") > 0)) line(b, "Pilot carrier", pc.optInt("sent") + " sent, " + pc.optInt("tones") + " followed");
        JSONArray pings = run.optJSONArray("pings");
        int n = pings == null ? 0 : pings.length();
        if (n > 0) {
            int rtt = 0;
            StringBuilder each = new StringBuilder();
            for (int i = 0; i < n; i++) {
                JSONObject g = pings.optJSONObject(i);
                if (g.optBoolean("answered")) rtt += g.optInt("rtt_ms");
                each.append(i == 0 ? "" : " ").append(g.optBoolean("answered") ? String.valueOf(g.optInt("tries", 1)) : "-");
            }
            line(b, "Pings", answered(run) + " of " + n + " answered, " + count(run, 1) + " first try");
            line(b, "Tries for each", each + "   (- is no answer)");
            if (answered(run) > 0) line(b, "Round trip", rtt / answered(run) + " ms on average");
        } else line(b, "Pings", "none sent");
        if (p1 != null && p1.optInt("heard_s_ago", -1) >= 0) line(b, "Heard here", "RSSI " + p1.optInt("dbm") + " dBm, SNR " + LoRatText.snr(p1.optInt("snr_x2")));
        JSONObject sig = run.optJSONObject("signal");
        if (sig != null && sig.has("their_dbm")) line(b, "Heard by the peer", "RSSI " + sig.optInt("their_dbm") + " dBm, SNR " + LoRatText.snr(sig.optInt("their_snr_x2")));

        JSONObject s0 = run.optJSONObject("stats0"), s1 = run.optJSONObject("stats1");
        b.append("Board\n");
        line(b, "Chip", z.optInt("temp_x10") / 10.0 + " °C" + (z.optBoolean("too_hot") ? ", too hot to send" : ""));
        if (s1 != null) {
            JSONObject c = or(s1, "chip"), c0 = s0 == null ? new JSONObject() : or(s0, "chip"), air = or(s1, "air");
            line(b, "Core 0 and 1 busy", c.optInt("core0_busy_pct") + "%, " + c.optInt("core1_busy_pct") + "%");
            line(b, "RX duty cycle", c.optInt("rx_duty_pct") + "%");
            line(b, "Samples lost", c.optLong("lost_samples") + (c0.has("lost_samples") && c.optLong("lost_samples") >= c0.optLong("lost_samples") ? ", " + (c.optLong("lost_samples") - c0.optLong("lost_samples")) + " of them in this run" : ""));
            line(b, "Runs that failed", c.optLong("run_fails") + " of " + c.optLong("runs"));
            if (c.has("stack0_left")) line(b, "Stack never used", c.optInt("stack0_left") + " and " + c.optInt("stack1_left") + " bytes");
            line(b, "Too weak to read", String.valueOf(air.optInt("too_weak")));
        }
        for (String k : new String[]{"start", "listening"}) if (!info.optString(k).isEmpty()) line(b, k.equals("start") ? "Last start" : "Listening check", info.optString(k).replace("\n", " "));
        if (!run.optString("ended").equals("done")) line(b, "Ended early", run.optString("ended").isEmpty() ? "the page was closed, or the board was unplugged" : run.optString("ended"));
    }

    private static JSONObject or(JSONObject o, String k) { JSONObject x = o.optJSONObject(k); return x == null ? new JSONObject() : x; }
}
