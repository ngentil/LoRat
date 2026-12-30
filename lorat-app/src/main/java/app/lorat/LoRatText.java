package app.lorat;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.List;
import java.util.Locale;

/** LoRat's words and checks, with no Android in them, so the PC tests can run them (pctest/LoRatTextTest). */
final class LoRatText {
    private LoRatText() {}

    static final String ONLY_N16R8 = "LoRat runs on the ESP32-S3 N16R8 only. It needs the board's 8 MB of memory, and it takes the whole radio, "
            + "so the board talks to this phone over the USB cable.";
    static final String GOING_BACK = "To go back, plug the board into the Ratcomms app and install Ratcomms on it there. Then set it up again.";
    static final String NO_ANSWER = "No answer. It may have worked";
    static final String WIPE_TITLE = "Installing LoRat wipes this board";
    static final String WIPE = "Everything on the board goes: its firmware, its setup, its group, its keys and its saved settings. "
            + "LoRat doesn't use ESP-NOW, LoRa, Bluetooth or the cable link, so this board won't talk to Ratcomms boards any more.\n\n" + GOING_BACK;
    static final String SWITCH_TITLE = "Let LoRat switch outputs?";
    static final String SWITCH = "LoRat hasn't been tested on a board yet. With this on, this RX switches its outputs when its TX says so over LoRat. "
            + "A message can be late, or not arrive, and \"" + NO_ANSWER + "\" means the TX can't tell.\n\n"
            + "Only turn it on for something that's safe if it switches late, early or not at all. Never a gate, door, lock, pump, heater or anything that can hurt someone.";

    /** True if the board answering runs LoRat. */
    static boolean running(JSONObject info) {
        return info != null && ("lorat".equals(info.optString("link")) || info.optString("fw").startsWith("lorat "));
    }

    static String otherFirmware(String fw) {
        if (fw == null || fw.isEmpty()) return "This board runs other firmware, not LoRat.";
        if (fw.startsWith("ratcomms") || fw.matches("[0-9]+\\.[0-9]+.*")) return "This board runs Ratcomms " + fw.replaceFirst("^ratcomms ", "") + ", not LoRat.";
        return "This board runs " + fw + ", not LoRat.";
    }

    /** The channel LoRat may use: 2402 to 2449 MHz, kept 1 MHz from 2440 MHz. Null if it's fine, else why not. */
    static String freqWhy(long khz) {
        if (khz < 2402000 || khz > 2449000) return "Pick 2402 to 2449 MHz";
        if (khz > 2439000 && khz < 2441000) return "Keep 1 MHz away from 2440 MHz: the chip makes its own noise there";
        return null;
    }

    static final int MIN_DBM = 0, MAX_DBM = 20, STEP_DBM = 2;     // STEP_DBM: the most it goes up in one go
    static final int MIN_GAIN = 20, MAX_GAIN = 76, USUAL_GAIN = 60;

    /** Every RX gain there is, MIN_GAIN first. */
    static String[] gains(int now) {
        String[] s = new String[MAX_GAIN - MIN_GAIN + 1];
        for (int i = 0; i < s.length; i++) {
            int g = MIN_GAIN + i;
            s[i] = g + (g == MIN_GAIN ? ": the least" : g == USUAL_GAIN ? ": start here" : g == MAX_GAIN ? ": the most" : "") + (g == now ? " (now)" : "");
        }
        return s;
    }

    /** Before a restart. who: 0 both boards, 1 the other one, 2 this one. */
    static String restartSays(boolean scratch, int who) {
        return (who == 1 ? "The other board restarts" : who == 2 ? "This board restarts" : "Both boards restart") + " after a few seconds. Outputs go off."
                + (scratch ? " Forgets the other board's frequency and goes back to RX gain " + USUAL_GAIN + ". The name, key, peers, TX power and mode stay." : " All settings stay.")
                + (who == 2 ? "" : " The boards must be locked for this to reach the other one, and it says no in its first minute or while it's holding an output on.")
                + (who == 1 ? "" : " This phone loses the board for a moment while it restarts.")
                + " The main screen shows how long the lock took.";
    }

    /** What to say before stepping the power up. */
    static String powerUp(int from, int to) {
        return "This goes from " + from + " to " + to + " dBm (by the chip maker's scale, not measured). More power can make the chip hot, "
                + "and in some places it's more than you're allowed to send. The board stops sending if it gets too hot.";
    }

    /** "20 dBm + boost 3". */
    static String power(int dbm, int boost) {
        String[] own = {"Wi-Fi's own power", "Wi-Fi's own power, flat out", "Bluetooth's own power, first setting", "Bluetooth's own power, last setting"};
        return boost > 10 && boost < 15 ? own[boost - 11] : dbm + " dBm" + (boost > 0 ? " + boost " + boost : "");
    }

    /** What the search for the strongest setting found: the answer first, then every step's reading. */
    static String strongest(org.json.JSONObject r) {
        org.json.JSONArray v = r.optJSONArray("sensor");
        if (v == null) return "";
        StringBuilder b = new StringBuilder();
        if (!r.has("best_dbm")) b.append("The power sensor didn't give a reading, so use a second board to compare.\n");
        else {
            int dbm = r.optInt("best_dbm"), boost = r.optInt("best_boost"), at = boost > 0 ? 10 + boost : dbm / 2;
            b.append("Strongest worth using: ").append(power(dbm, boost)).append("\n");
            double top = v.optInt(10), best = v.optInt(at);
            if (boost > 0 && top > 0) b.append(String.format(Locale.US, "The sensor reads %.1f times what it does at Espressif's own top setting\n", best / top));
        }
        for (int i = 0; i < v.length(); i++)
            b.append(power(i <= 10 ? i * 2 : 20, i <= 10 ? 0 : i - 10)).append(": ").append(v.optInt(i) < 0 ? "no reading" : String.valueOf(v.optInt(i))).append("\n");
        return b.toString();
    }

    /** Automatic power and gain, for the board's own line. Nothing when it's off. */
    static String auto(JSONObject l) {
        int m = l.optInt("auto");
        return m == 1 ? ". Automatic power and gain: watching" : m == 2 ? ". Automatic: using " + l.optInt("now_dbm") + " dBm and RX gain " + l.optInt("now_gain") + " now" : "";
    }

    static String snr(int x2) { return String.format(Locale.ROOT, "%.1f dB", x2 / 2.0); }

    /** One line for a finished message: {"result","answered","tries","rtt_ms","answer",...} from {"cmd":"lorat","do":"result"}. */
    static String result(JSONObject r) {
        if (r == null) return "Nothing yet";
        String what = r.optString("what");
        if (!r.optBoolean("answered")) {
            String w = r.optString("result");
            return w.equals("not sent") ? "Not sent" : NO_ANSWER;
        }
        int tries = r.optInt("tries", 1);
        String s = (tries <= 1 ? "Answered first try" : "Answered after " + tries + " tries") + ", " + r.optInt("rtt_ms") + " ms round trip";
        String ans = r.optString("answer");
        if (ans.equals("refused")) s += ". It said no";
        else if (ans.equals("busy")) s += ". It was busy";
        else if (ans.equals("unknown")) s += ". It didn't know that message";
        switch (what) {
            case "signal":
                if (r.has("their_dbm")) s += ". It hears this board at RSSI " + r.optInt("their_dbm") + " dBm, SNR " + snr(r.optInt("their_snr_x2"));
                break;
            case "status":
                if (r.has("health")) s += ". " + status(r);
                break;
            case "health":
                if (r.has("their_temp_c")) s += ". Chip " + r.optInt("their_temp_c") + " °C, up " + took(r.optLong("their_up_min") * 60) + ", " + r.optInt("their_drops")
                        + (r.optInt("their_drops") == 1 ? " lock drop, " : " lock drops, ") + r.optInt("their_clock_jumps") + (r.optInt("their_clock_jumps") == 1 ? " clock jump" : " clock jumps");
                break;
            case "levels":
                if (r.has("their_gain")) {
                    s += ". It has TX power " + power(r.optInt("their_power_dbm"), r.optInt("their_boost")) + ", RX gain " + r.optInt("their_gain");
                    if (r.optString("their_levels").equals("trial")) s += ". On trial: it goes back in 300 seconds unless a ping gets through";
                    else if (r.optString("their_levels").equals("automatic")) s += ". It's on automatic, so it sets its own";
                    else if (r.optString("their_levels").equals("went back")) s += ". The last change didn't get through, so it went back";
                } else if (ans.equals("unknown")) s += ". It needs newer firmware";
                break;
            case "restart":
                if (ans.equals("unknown")) s += ". It needs newer firmware";
                else if (r.has("restarts_in_s") && !ans.equals("refused")) s += ". Restarting in " + r.optInt("restarts_in_s") + " seconds";
                break;
            case "time":
                if (r.has("ms_into_slot")) s += ". Its clock is " + r.optInt("ms_into_slot") + " ms into the slot";
                break;
            default: break;
        }
        return s;
    }

    private static String status(JSONObject r) {
        String[] bat = {"no battery reading", "battery low", "battery OK", "battery full"};
        String[] health = {"all fine", "a warning", "a fault", "a bad fault"};
        return "Health: " + health[r.optInt("health") & 3] + ", " + bat[r.optInt("battery") & 3]
                + ", " + (r.optBoolean("output_on") ? "an output is on" : "outputs off") + (r.optBoolean("restarted") ? ", restarted lately" : "");
    }

    /** Locked both ways: there's a session, and it has shown that it can hear this board. */
    static boolean locked(JSONObject p) { return p.optBoolean("session") && p.optBoolean("reached"); }

    /** One partner in a few words, for the board's own page. A locked pair only sends when there's something to say, so after a quiet minute it says when the last message was. */
    static String brief(JSONObject p) {
        int ago = p.optInt("heard_s_ago", -1);
        String t = ago < 60 ? ago + " s ago" : ago < 3600 ? ago / 60 + " min ago" : ago / 3600 + " h ago";
        if (locked(p)) return "Locked" + (p.has("lock_took_s") ? " in " + took(p.optLong("lock_took_s")) : "") + (ago < 0 ? "" : (ago < 60 ? ", heard " : ", last message ") + t);
        String scan = p.optInt("search_of") > 0 ? ". Scanning, " + p.optInt("search_at") + " of " + p.optInt("search_of") : "";
        // a board can wait in the chip's own installer after it gets power, and then it's silent until RST is pressed
        if (Math.max(ago, p.optInt("dropped_s")) >= 300 && (ago < 0 || ago >= 300)) scan += ". If it has power, press its RST button";
        if (p.has("dropped_s")) return "Lock dropped " + took(p.optLong("dropped_s")) + " ago, relocking" + scan;
        if (ago >= 0) return "Heard " + t + ", not locked yet" + scan;
        return "Not heard since power-up" + (p.has("xtal_hz") ? ". It has been before" : "") + scan;
    }

    /** What has happened to a lock since the last look: -1 it dropped, 1 it's back, 0 nothing to say. before: what the board said then (null: first look).
     *  The board counts the drops, so one that was over between two looks is still told. A lock that's undone while it's being made isn't one, nor is a restart. */
    static int lockEvent(JSONObject before, JSONObject p) {
        if (before == null) return 0;
        if (!p.has("drops")) return locked(before) == locked(p) ? 0 : locked(p) ? 1 : -1;    // older firmware
        if (p.optInt("drops") > before.optInt("drops")) return -1;
        return before.has("dropped_s") && locked(p) ? 1 : 0;
    }

    /** A wiped board's settings from the phone's copy: everything but what should start low or off. */
    static JSONObject restorable(JSONObject conf) throws Exception {
        JSONObject c = new JSONObject(conf.toString()), l = c.optJSONObject("lorat");
        c.remove("had_cards"); c.remove("had_codes");
        if (l != null) for (String k : new String[]{"dbm", "boost", "switch", "auto", "auto_set"}) l.remove(k);
        return c;
    }

    static final int GOOD = 0, LOOKING = 1, PROBLEM = 2;

    /** The home page's big line, the one under it, and how to colour it (GOOD, LOOKING or PROBLEM). From the board's "lorat" object. */
    static Object[] home(JSONObject l) {
        if (l == null) return new Object[]{"Asking the board…", "", LOOKING};
        if (!l.optBoolean("psram", true)) return new Object[]{"This board won't work", "It has no PSRAM. LoRat needs an ESP32-S3 N16R8", PROBLEM};
        if (!l.optBoolean("radio")) return new Object[]{"The radio didn't start", "Unplug the board, wait a few seconds and plug it back in", PROBLEM};
        if (l.optBoolean("too_hot")) return new Object[]{"Too hot to send", "Give it some air. It carries on once it has cooled down", PROBLEM};
        org.json.JSONArray ps = l.optJSONArray("partners");
        int n = ps == null ? 0 : ps.length(), up = 0, first = 0, all = 0, ago = -1;
        boolean dropped = false;
        for (int i = 0; i < n; i++) {
            JSONObject p = ps.optJSONObject(i);
            if (locked(p)) up++;
            dropped |= p.has("dropped_s");
            first += p.optInt("first_try");
            all += p.optInt("after_5") + p.optInt("no_answer");
            int h = p.optInt("heard_s_ago", -1);
            if (h >= 0 && (ago < 0 || h < ago)) ago = h;
        }
        if (n == 0) return new Object[]{"No other board yet", "Set up the other board, then plug this one back in so it can be told about it", LOOKING};
        String heard = ago < 0 ? "" : "Heard " + took(ago) + " ago";
        if (up == n) return new Object[]{"Locked", heard + (all < 10 ? "" : ". " + pct(first, all) + "% of messages got through first try"), GOOD};
        if (up > 0) return new Object[]{up + " of " + n + " boards locked", "Still looking for the rest", LOOKING};
        if (dropped) return new Object[]{"Lock dropped", "Trying to get it back. Check the other board has power", PROBLEM};
        return new Object[]{"Looking for the other board", "This can take a couple of minutes. Check the other board has power", LOOKING};
    }

    /** How strong a locked peer is here, and how strong this board is there, on a line of its own. Empty if it isn't locked. */
    static String rssi(JSONObject p) {
        if (!locked(p) || p.optInt("dbm") == 0) return "";
        return "\nRSSI: " + p.optInt("dbm") + " dBm here, " + (p.optInt("their_dbm") == 0 ? "not known yet there" : p.optInt("their_dbm") + " dBm there");
    }

    /** Time to ask a peer how it hears this board? agoMs: since it was last asked (below 0: never). */
    static boolean askRssi(JSONObject p, long agoMs) {
        return locked(p) && (agoMs < 0 || agoMs > (p.optInt("their_dbm") == 0 ? 60000 : 300000));
    }

    /** How long a lock took. */
    static String took(long s) { return s < 60 ? s + " s" : s < 3600 ? s / 60 + " min " + s % 60 + " s" : s / 3600 + " h " + s / 60 % 60 + " min"; }

    /** How often the chip's timer has jumped, from "chip". Empty if it hasn't, or the firmware is too old to say. */
    static String clockJumps(JSONObject c) {
        int n = c.optInt("clock_jumps");
        long ms = c.optLong("clock_jump_ms");
        return n <= 0 ? "" : (n == 1 ? "once" : n + " times") + ", last " + (ms < 0 ? "back " : "forwards ") + took(Math.abs(ms) / 1000) + ", " + took(c.optLong("clock_jump_s"))
                + " after power-up. LoRat put it right";
    }

    /** One partner, from the board's "partners" list. */
    static String partner(JSONObject p) {
        int ago = p.optInt("heard_s_ago", -1);
        String heard = ago < 0 ? "not heard yet" : ago < 60 ? "heard " + ago + " s ago" : ago < 3600 ? "heard " + ago / 60 + " min ago" : "heard " + ago / 3600 + " h ago";
        String s = p.has("away_s") ? (p.optInt("away_s") < 0 ? "restarting in " + -p.optInt("away_s") + " s, " : "restarted " + p.optInt("away_s") + " s ago, waiting for it, ") + heard : heard;
        if (p.optInt("search_of") > 0) s += ", scanning for it: " + p.optInt("search_at") + " of " + p.optInt("search_of")
                + (p.has("xtal_hz") ? ". CFO last time " + khz(p.optInt("xtal_hz")) : "");
        else if (p.has("xtal_hz")) s += (p.optBoolean("reached", true) ? ", CFO " : ". Locked, waiting for it to lock on to this board. CFO ") + khz(p.optInt("xtal_hz"));
        if (!p.optBoolean("session")) s += ", no session yet";
        if (ago >= 0) s += ". Here: RSSI " + p.optInt("dbm") + " dBm, SNR " + snr(p.optInt("snr_x2")) + ". There: RSSI " + p.optInt("their_dbm") + " dBm, SNR " + snr(p.optInt("their_snr_x2"));
        int ok1 = p.optInt("first_try"), ok5 = p.optInt("after_5"), none = p.optInt("no_answer");
        if (ok5 + none > 0) s += ". " + ok1 + " answered first try, " + ok5 + " after five tries, " + none + " no answer";
        return s;
    }

    // ---- Board stats: a LoRat board keeps its numbers in "chip", "air" and "lorat" ----

    /** What's on right now, from "status". names: what to call each peer, in the board's order. */
    static String statsNow(JSONObject st, String[] names) {
        JSONObject lo = part(st, "lorat");
        StringBuilder b = new StringBuilder(!lo.optBoolean("radio") ? "The radio isn't running" : lo.optBoolean("too_hot") ? "Too hot to send" : "Radio on");
        org.json.JSONArray l = st.optJSONArray("inputs");
        for (int i = 0; l != null && i < l.length(); i++)
            b.append("\nInput ").append(l.optJSONObject(i).optInt("ch")).append(": ").append(l.optJSONObject(i).optBoolean("on") ? "ON" : "off");
        l = st.optJSONArray("outputs");
        for (int i = 0; l != null && i < l.length(); i++) {
            JSONObject o = l.optJSONObject(i);
            b.append("\nOutput ").append(o.optInt("ch")).append(": ").append(o.optBoolean("on") ? "ON" : "off")
                    .append(o.optBoolean("would") && !o.optBoolean("on") ? " (would be on, but LoRat isn't allowed to switch outputs)" : "");
        }
        l = lo.optJSONArray("partners");
        if (l == null || l.length() == 0) b.append("\nNo peers set up");
        for (int i = 0; l != null && i < l.length(); i++) b.append("\n").append(names[i]).append(": ").append(brief(l.optJSONObject(i)));
        return b.toString();
    }

    /** How the board is doing, from "stats". upS: seconds since it started, from "status" (below 0: not known). */
    static String statsHealth(JSONObject s, long upS) {
        JSONObject c = part(s, "chip"), lo = part(s, "lorat");
        String up = upS < 0 ? "not known yet" : upS < 120 ? upS + " s" : upS < 7200 ? upS / 60 + " min" : String.format(Locale.ROOT, "%.1f h", upS / 3600.0);
        return "Up for " + up
                + String.format(Locale.ROOT, "\nChip temperature %.1f °C", lo.optInt("temp_x10") / 10.0) + (lo.optBoolean("too_hot") ? ", too hot to send" : "")
                + "\nCore 0 and 1 busy: " + c.optInt("core0_busy_pct") + "%, " + c.optInt("core1_busy_pct") + "%"
                + "\nRX duty cycle: " + c.optInt("heard_pct") + "%"
                + "\nRadio runs that failed: " + c.optLong("run_fails") + " of " + c.optLong("runs")
                + "\nSamples lost: " + c.optLong("lost_samples")
                + (clockJumps(c).isEmpty() ? "" : "\nClock jumped: " + clockJumps(c))
                + "\nThe chip reads warmer than the air around it.";
    }

    /** How the link is doing, from "stats". */
    static String statsLink(JSONObject s, String[] names) {
        JSONObject air = part(s, "air");
        org.json.JSONArray l = part(s, "lorat").optJSONArray("partners");
        StringBuilder b = new StringBuilder();
        if (l == null || l.length() == 0) b.append("No peers set up\n");
        for (int i = 0; l != null && i < l.length(); i++) b.append("● ").append(names[i]).append(": ").append(partner(l.optJSONObject(i))).append("\n");
        // Every try counts as a message sent. An answer the board didn't read is also counted in "too_weak", so that isn't shown twice.
        return b.append("\nSince power-up: sent ").append(air.optLong("sent")).append(" messages, tries and scans included")
                .append("\nAnswers read ").append(air.optLong("answers_read")).append(", not read ").append(air.optLong("answers_missed"))
                .append("\nAnswers sent ").append(air.optLong("answered"))
                .append("\nNew messages heard ").append(air.optLong("acted")).append(", repeats ").append(air.optLong("repeats")).toString();
    }

    /** A board that should have sent a report by now, and hasn't: two of them missed. */
    static boolean reportLate(JSONObject b, int everyMin) { return everyMin > 0 && b.optInt("kept") > 0 && b.optLong("age_s") > everyMin * 150L; }

    /** One peer's last full report, from {"cmd":"lorat","do":"reports"}. The first line says if anything's wrong. */
    static String report(JSONObject b, int everyMin) {
        if (b.optInt("kept") == 0) return b.optBoolean("old") ? "It needs newer firmware to send reports"
                : !b.optBoolean("locked") ? "No report yet. It isn't locked" : b.optLong("asked") > 0 ? "No report yet. It hasn't answered" : "No report yet";
        StringBuilder s = new StringBuilder(reportLate(b, everyMin) ? "⚠ Gone quiet. Last report " : "Report from ").append(took(b.optLong("age_s"))).append(" ago");
        if (!b.optBoolean("locked")) s.append("\nNot locked now");
        if (b.optBoolean("old")) s.append("\nIts firmware is older now, and can't send reports");
        if (b.has("temp_c")) {
            s.append("\n\nChip ").append(b.optInt("temp_c")).append(" °C, between ").append(b.optInt("temp_min")).append(" and ").append(b.optInt("temp_max")).append(" since power-up")
                    .append(b.optBoolean("too_hot") ? ". Too hot to send" : "")
                    .append("\nUp for ").append(took(b.optLong("up_min") * 60)).append(", firmware build ").append(b.optInt("build"))
                    .append("\nLocked for ").append(took(b.optLong("locked_min") * 60)).append(". That lock took ").append(took(b.optLong("lock_took_s")))
                    .append("\nLock drops ").append(b.optInt("drops"))
                    .append("\nIt hears this board: RSSI ").append(b.optInt("rssi")).append(" dBm, SNR ").append(snr(b.optInt("snr_x2")))
                    .append(" (").append(snr(b.optInt("snr_min_x2"))).append(" to ").append(snr(b.optInt("snr_max_x2"))).append(" since the last report)")
                    .append("\nThis board hears it: RSSI ").append(b.optInt("our_rssi")).append(" dBm, SNR ").append(snr(b.optInt("our_snr_x2")))
                    .append(String.format(Locale.ROOT, "\nCFO %+.1f kHz", b.optInt("offset_hz") / 1000.0))
                    .append("\nTX power ").append(b.optInt("power_dbm")).append(" dBm, RX gain ").append(b.optInt("gain")).append(b.optInt("auto") == 2 ? ", automatic" : "")
                    .append(b.optBoolean("slow") ? ", slow mode" : ", normal mode").append(b.optBoolean("clock") ? "" : "\nIt has no clock yet")
                    .append("\nLet LoRat switch outputs: ").append(b.optBoolean("switch") ? "on" : "off");
        }
        if (b.has("first_try")) {
            s.append("\n\nMessages it sent: ").append(b.optInt("first_try")).append(" answered first try, ").append(b.optInt("after_5")).append(" after more, ").append(b.optInt("no_answer")).append(" not answered")
                    .append("\nMessages it heard: ").append(b.optInt("heard")).append(", and ").append(b.optInt("repeats")).append(" repeats")
                    .append("\nCore 0 and 1 busy: ").append(b.optInt("core0_pct")).append("%, ").append(b.optInt("core1_pct")).append("%. RX duty cycle ").append(b.optInt("duty_pct")).append("%")
                    .append("\nFailed radio runs ").append(b.optInt("run_fails")).append(", late sends ").append(b.optInt("late_sends")).append(", clock jumps ").append(b.optInt("clock_jumps"))
                    .append("\nInputs on: ").append(ons(b.optInt("inputs"))).append(". Outputs on: ").append(ons(b.optInt("outputs")));
            if (b.optInt("would") > 0) s.append("\nWould have switched ").append(b.optInt("would")).append(" times");
        } else s.append("\n\nThe second half of this report didn't get through");
        if (b.has("noise_x2")) {
            org.json.JSONArray m = b.optJSONArray("noise_mins");
            int worst = 0, when = 0;
            for (int i = 0; m != null && i < m.length(); i++) if (m.optJSONArray(i).optInt(1) > worst) { worst = m.optJSONArray(i).optInt(1); when = i; }
            s.append("\n\nBackground noise there: ").append(snr(b.optInt("noise_x2"))).append(", between ").append(snr(b.optInt("noise_low_x2"))).append(" and ").append(snr(b.optInt("noise_high_x2")))
                    .append(" since the last report\nBursts ").append(b.optInt("bursts_pct")).append("% of the time");
            if (worst > 0) s.append(", at worst about ").append(worst).append("%, ").append(when == 0 ? "in the minute before the report" : when + " min before the report");
        }
        return s.append("\n\nReport messages answered: ").append(b.optLong("answered")).append(" of ").append(b.optLong("asked")).toString();
    }
    private static String ons(int bits) {
        StringBuilder s = new StringBuilder();
        for (int i = 0; i < 8; i++) if ((bits >> i & 1) != 0) s.append(s.length() > 0 ? ", " : "").append(i + 1);
        return s.length() == 0 ? "none" : s.toString();
    }

    /** The day behind it: {"day":[[minutes ago, temperature, its SNR x2, ours x2, drops, CFO],...]}, oldest first. Empty with fewer than two. */
    static String reportDay(JSONObject r) {
        org.json.JSONArray l = r == null ? null : r.optJSONArray("day");
        if (l == null || l.length() < 2) return "";
        int[] lo = new int[6], hi = new int[6];
        for (int i = 0; i < l.length(); i++) for (int k = 0; k < 6; k++) {
            int v = l.optJSONArray(i).optInt(k);
            if (i == 0 || v < lo[k]) lo[k] = v;
            if (i == 0 || v > hi[k]) hi[k] = v;
        }
        return l.length() + " reports over " + took((hi[0] - lo[0]) * 60L) + "\nChip " + lo[1] + " to " + hi[1] + " °C\nIt heard this board at SNR " + snr(lo[2]) + " to " + snr(hi[2])
                + "\nThis board heard it at SNR " + snr(lo[3]) + " to " + snr(hi[3])
                + String.format(Locale.ROOT, "\nCFO %+.1f to %+.1f kHz", lo[5] / 1000.0, hi[5] / 1000.0);
    }

    /** The radio's settings, from "stats". */
    static String statsRadio(JSONObject s) {
        JSONObject lo = part(s, "lorat");
        return String.format(Locale.ROOT, "%.3f MHz, ", lo.optLong("khz") / 1000.0) + (lo.optBoolean("slow") ? "slow" : "normal") + " mode"
                + "\nTX power " + power(lo.optInt("dbm"), lo.optInt("boost")) + ", RX gain " + lo.optInt("gain");
    }

    private static JSONObject part(JSONObject o, String k) { JSONObject x = o == null ? null : o.optJSONObject(k); return x == null ? new JSONObject() : x; }

    /** A carrier frequency offset (CFO), in kHz. */
    static String khz(int hz) {
        return String.format(Locale.ROOT, "%+.1f kHz", hz / 1000.0);
    }

    // ---- the pilot carrier ----

    /** What the board is doing about its pilot carrier, from its "pilot". */
    static String pilot(JSONObject q) {
        if (q == null) return "Reading the board…";
        int took = q.optInt("took_ms");
        String found = took > 0 ? String.format(Locale.ROOT, "Locked on in %.0f seconds.", Math.max(1, took / 1000.0)) : "";
        switch (q.optString("doing")) {
            case "found": return found.isEmpty() ? "Locked." : found;
            case "handshake": return "Locked on to its peer, and the link key was right. Now they're agreeing a session.";
            case "following": return "Heard a pilot carrier. Tuned to it, and waiting for a pattern made with the right key.";
            case "looking": return "Acquiring: " + q.optInt("s") + " seconds so far. " + (q.optInt("tones") == 0 ? "No pilot carrier heard yet." : "Carriers followed: " + q.optInt("tones") + ".");
            default: return found.isEmpty() ? "Off" : found + " Off now.";
        }
    }

    /** A frequency to the tenth of a kilohertz: "2,425,024.0 kHz". */
    static String freq(double hz) { return String.format(Locale.ROOT, "%,.1f kHz", hz / 1000); }

    /** The live frequencies, a line each. */
    static String pilotFreqs(JSONObject q) {
        if (q == null || !q.has("send_hz")) return "";
        double send = q.optDouble("send_hz"), hear = q.optDouble("listen_hz");
        boolean on = q.optBoolean("on");
        StringBuilder b = new StringBuilder("Sends at    ").append(freq(send));
        if (q.optBoolean("wide")) b.append("\nListens     48 kHz either side of it");
        else b.append("\nListens at  ").append(freq(hear)).append(off(hear - send));
        if (q.has("partner_hz")) b.append("\nPeer at     ").append(freq(q.optDouble("partner_hz"))).append(off(q.optDouble("partner_hz") - send));
        else if (q.has("tone_hz")) b.append("\nCarrier at  ").append(freq(q.optDouble("tone_hz"))).append(off(q.optDouble("tone_hz") - send));
        if (q.has("tone_x10")) b.append(String.format(Locale.ROOT, "\nSNR         %.1f dB", q.optInt("tone_x10") / 10.0));
        if (on) b.append("\nPilots      ").append(q.optInt("sent")).append(" sent");
        return b.toString();
    }

    private static String off(double hz) { return Math.abs(hz) < 50 ? "" : String.format(Locale.ROOT, " (%+.1f)", hz / 1000); }

    /** The same, for the picture. */
    static PilotArt.State pilotState(JSONObject q) {
        PilotArt.State s = new PilotArt.State();
        if (q == null) return s;
        String d = q.optString("doing");
        s.doing = d.equals("looking") ? PilotArt.LOOKING : d.equals("following") ? PilotArt.FOLLOWING : d.equals("handshake") ? PilotArt.HANDSHAKE : d.equals("found") ? PilotArt.FOUND : PilotArt.OFF;
        s.sendHz = q.optDouble("send_hz", 0); s.listenHz = q.optDouble("listen_hz", 0);
        s.toneHz = q.optDouble("tone_hz", 0); s.partnerHz = s.doing == PilotArt.OFF ? 0 : q.optDouble("partner_hz", 0);
        s.wide = q.optBoolean("wide");
        if (q.has("sent_ms_ago")) s.sentAgo = q.optLong("sent_ms_ago");
        if (q.has("tone_ms_ago")) s.toneAgo = q.optLong("tone_ms_ago");
        return s;
    }

    // ---- what everything means, shown under it in the app ----

    static final String PING = "Asks the other board \"are you there?\" and times the answer. Nothing else happens.";
    static final String SIGNAL = "How well each board hears the other. A ping that also brings back the peer's RSSI and SNR.";
    static final String STATUS = "Asks how the other board is: its health, its battery, and whether an output is on.";
    static final String HEALTH = "Asks the other board for its chip temperature, how long it's been up, and how many lock drops and clock jumps it's had. It changes nothing.";
    static final String LEVELS = "Asks the other board for its TX power and RX gain. It changes nothing. To change them, see Settings below.";
    static final String TIME = "Asks for the other board's clock. Both must agree on the time, because the pattern of every message changes each 10 seconds.";
    static final String ROLL = "Pings every peer in turn, and lists who answered.";
    static final String MESSAGE = "Sends a few words. The other board has no screen, so this only shows that text gets through.";

    // One word for each thing: docs/GLOSSARY.md has the whole list, and the two must agree.
    private static final String[] PEER = {"Peer", "The other board. TX and RX are jobs: the TX sends a message, the RX answers it. Peer is whichever board isn't this one."},
            RSSI = {"RSSI, in dBm", "How strong the signal is. They're minus numbers: -50 is strong and -100 is weak. A rough guess here, not a measurement."},
            SNR = {"SNR, in dB", "How far the signal stands out from the noise. Higher is better. This one matters most."},
            CFO = {"CFO, in kHz", "Carrier frequency offset: how far the peer's frequency is from this board's, because no two crystals are quite the same. Up to 48 is normal. Drift is the CFO changing, mostly with heat."},
            ACQ = {"Signal acquisition, then locked", "Acquisition is finding where the peer is on the dial. Locked means it's found. The board remembers it."},
            SCAN = {"Scanning, 5 of 17", "The usual way to acquire: listening in 17 places, one after another."},
            LINK_KEY = {"Link key", "The secret both boards got when they were paired. It decides every pattern, so without it a message can't be made or read."};

    static final String[][] LINK_WORDS = {PEER, RSSI, SNR, CFO, ACQ, SCAN, LINK_KEY,
            {"Pairing", "Setting two boards up as a pair, with the same link key. Done once, before they ever acquire each other."},
            {"Session", "A fresh key the two boards agree once they're locked, so old recordings don't work."},
            {"Tone and pattern", "A tone is one short burst on one frequency. A pattern is 64 of them in a row, chosen by the link key."},
            {"Auth tag", "The proof of who a message is from. In LoRat the whole pattern is the auth tag: nothing extra is sent."},
            {"First try, five tries", "A message that gets no answer is sent again, up to five times in all."},
            {"No answer", "Nothing came back. It may still have worked: the answer could be the part that got lost."},
            {"Dead time and RX duty cycle", "Dead time is when the board can't hear, such as while it's sending. RX duty cycle is how much of the time it can. Both are in the board's numbers."},
    };
    static final String[][] PILOT_WORDS = {
            {"Pilot carrier", "A plain steady tone, sent just before a message, so the peer can see where to listen. It carries no information."},
            {"The lighthouse", "This board. The beam sweeps while it's acquiring. It stops on the small lighthouse, its peer, once a carrier is heard."},
            {"The rings", "This board has just sent its pilot carrier."},
            {"The green line", "The carrier itself. A steady tone on one frequency is a straight line. It brightens after each one is sent."},
            {"The scale at the bottom", "Frequency, in kHz above or below this board's own. The shaded part is where it's listening. The green mark is its peer, so how far that is from 0 is the CFO."},
            CFO, ACQ, SNR,
            {"How exact is it?", "\"Sends at\" is what the board aims for. It can't measure its own crystal's error. Carriers are read to within about half a kHz."},
            {"Is it safe?", "Anyone could send a tone, so it's only a hint. The board isn't locked until a pattern made with the right link key follows it."},
    };
    static final String[][] REPORT_WORDS = {ACQ, CFO, RSSI, SNR,
            {"First try", "The share of pings answered without having to repeat. This is the honest measure of the link."},
            {"RX duty cycle", "How much of the time the board could hear. The rest is dead time, such as while it's sending."},
            {"Samples lost", "Pieces of the radio's signal the chip was too busy to catch. None is best."},
            {"Raw log", "Everything the app asked and the board answered, word for word. It's under the report, in the same file."},
            {"Pilot carrier", "A plain steady tone sent first, so the boards can lock in seconds instead of scanning."},
    };
    static final String[][] TEST_WORDS = {
            {"First try", "The share of pings answered without having to repeat. This is the honest measure of the link."},
            {"Within five tries", "Answered in the end. A command counts as lost only after five tries."},
            {"Round trip", "From sending the ping to having read the answer."},
    };
    static final String[][] LOUD_WORDS = {
            {"Tone", "One frequency. LoRat's patterns are made of short tones like this one, so this is how strong a message can be."},
            {"SNR, in dB", "How far the tone stands out from the noise. Under 4, there's no clear tone."},
            {"RSSI and noise, in dB", "How strong each is, against the most the RX can take, so they're minus numbers. Only compare them on one board at one RX gain."},
            CFO,
            {"RX gain", "How much the RX turns up what it hears. Leave it alone during the test."},
            {"TX power, in dBm", "How hard the TX sends, by the chip maker's scale. Not measured."},
            {"Boost", "Drives the chip's transmitter harder than the maker's own test does."},
    };

    /** The signal report's reading, from the board's "measure" answer. */
    static String loudness(JSONObject r) {
        if (!r.has("above_noise_x10")) return r.optBoolean("listening") ? "Nothing measured yet. Wait a few seconds and read it again."
                : "Listening for a tone now. This board stays quiet for a minute. Send the tone, then read it again.";
        double up = r.optInt("above_noise_x10") / 10.0;
        String more = String.format(Locale.ROOT, "RSSI %.1f dB, noise %.1f dB, at RX gain %d. Only compare these on this board at this RX gain.",
                r.optInt("tone_x10") / 10.0, r.optInt("noise_x10") / 10.0, r.optInt("gain"));
        if (up < 4) return "No clear tone, just noise.\n" + more;
        return String.format(Locale.ROOT, "Tone found. SNR %.1f dB, CFO %s.\n", up, khz(r.optInt("off_hz"))) + more;
    }

    /** The range or long test's counters, as one line. */
    static String run(JSONObject r) {
        int sent = r.optInt("sent"), ok1 = r.optInt("first_try"), ok5 = r.optInt("after_5"), none = r.optInt("no_answer");
        String s = sent + " sent: " + ok1 + " answered first try, " + ok5 + " within five tries, " + none + " no answer";
        if (ok5 > 0) s += ". Round trip " + r.optInt("rtt_ms_avg") + " ms on average";
        return s;
    }

    static int pct(int part, int whole) { return whole <= 0 ? 0 : Math.round(100f * part / whole); }

    /** Range test rows (time, latitude, longitude, sent, first try, within five, no answer, SNR) as CSV. */
    static String csv(List<double[]> rows) {
        StringBuilder b = new StringBuilder("time_ms,lat,lon,sent,first_try,after_5,no_answer,snr_db\n");
        for (double[] r : rows)
            b.append(String.format(Locale.ROOT, "%.0f,%.6f,%.6f,%.0f,%.0f,%.0f,%.0f,%.1f\n", r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7]));
        return b.toString();
    }

    /**
     * The peers a TX should have but doesn't: the RXs in its group that were set up to follow it. Null if there's nothing to tell it.
     * A TX is set up before its RXs are, so its own settings can't name them. All of them, old and new, as the board replaces its list.
     */
    static JSONArray peersToTell(JSONObject group, String node, JSONArray has) {
        JSONArray bs = group == null ? null : group.optJSONArray("boards");
        java.util.LinkedHashSet<String> want = new java.util.LinkedHashSet<>();
        for (int i = 0; has != null && i < has.length(); i++) want.add(has.optString(i));
        int had = want.size();
        boolean tx = false;
        for (int i = 0; bs != null && i < bs.length(); i++) {
            JSONObject b = bs.optJSONObject(i), st = b.optJSONObject("setup");
            if (st == null) continue;
            if (b.optString("node").equals(node)) tx = "tx".equals(st.optString("side"));
            else if ("rx".equals(st.optString("side")) && node.equals(st.optString("tx")) && want.size() < 4) want.add(b.optString("node"));
        }
        return tx && want.size() > had ? new JSONArray(want) : null;
    }

    /** True if this RX's TX still has to be told about it. */
    static boolean txNotTold(JSONObject group, String node) {
        JSONArray bs = group == null ? null : group.optJSONArray("boards");
        JSONObject me = null;
        for (int i = 0; bs != null && i < bs.length(); i++) if (bs.optJSONObject(i).optString("node").equals(node)) me = bs.optJSONObject(i).optJSONObject("setup");
        if (me == null || !"rx".equals(me.optString("side"))) return false;
        for (int i = 0; i < bs.length(); i++) {
            JSONObject st = bs.optJSONObject(i).optJSONObject("setup");
            if (st == null || !bs.optJSONObject(i).optString("node").equals(me.optString("tx"))) continue;
            JSONArray told = st.optJSONArray("told");
            for (int k = 0; told != null && k < told.length(); k++) if (told.optString(k).equals(node)) return false;
            return true;
        }
        return false;
    }

    /** Partners' node names from a "partners" answer. */
    static String[] partners(JSONObject linkInfo) {
        JSONArray ps = linkInfo == null ? null : linkInfo.optJSONArray("partners");
        int n = ps == null ? 0 : ps.length();
        String[] r = new String[n];
        for (int i = 0; i < n; i++) r[i] = ps.optJSONObject(i).optString("node");
        return r;
    }
}
