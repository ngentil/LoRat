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

    static final int MIN_DBM = 0, MAX_DBM = 20, STEP_DBM = 2;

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
                if (r.has("their_dbm")) s += ". It hears this board at " + r.optInt("their_dbm") + " dBm, " + snr(r.optInt("their_snr_x2")) + " above the noise";
                break;
            case "status":
                if (r.has("health")) s += ". " + status(r);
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

    /** One partner, from the board's "partners" list. */
    static String partner(JSONObject p) {
        int ago = p.optInt("heard_s_ago", -1);
        String heard = ago < 0 ? "not heard yet" : ago < 60 ? "heard " + ago + " s ago" : ago < 3600 ? "heard " + ago / 60 + " min ago" : "heard " + ago / 3600 + " h ago";
        String s = heard;
        if (p.optInt("search_of") > 0) s += ", looking for it: " + p.optInt("search_at") + " of " + p.optInt("search_of")
                + (p.has("xtal_hz") ? ". Last found " + khz(p.optInt("xtal_hz")) : "");
        else if (p.has("xtal_hz")) s += (p.optBoolean("reached", true) ? ", " : ". Found it, waiting for it to hear this board. It's ") + khz(p.optInt("xtal_hz"));
        if (!p.optBoolean("session")) s += ", no session yet";
        if (ago >= 0) s += ". Here: " + p.optInt("dbm") + " dBm, " + snr(p.optInt("snr_x2")) + ". There: " + p.optInt("their_dbm") + " dBm, " + snr(p.optInt("their_snr_x2"));
        int ok1 = p.optInt("first_try"), ok5 = p.optInt("after_5"), none = p.optInt("no_answer");
        if (ok5 + none > 0) s += ". " + ok1 + " answered first try, " + ok5 + " after five tries, " + none + " no answer";
        return s;
    }

    /** How far off frequency something is, in kHz. */
    static String khz(int hz) {
        return String.format(Locale.ROOT, "%.1f kHz %s", Math.abs(hz) / 1000.0, hz < 0 ? "low" : "high");
    }

    // ---- the pilot carrier ----

    /** What the board is doing about its pilot carrier, from its "pilot". */
    static String pilot(JSONObject q) {
        if (q == null) return "Reading the board…";
        int took = q.optInt("took_ms");
        String found = took > 0 ? String.format(Locale.ROOT, "Found its partner in %.0f seconds.", Math.max(1, took / 1000.0)) : "";
        switch (q.optString("doing")) {
            case "found": return found.isEmpty() ? "In touch with its partner." : found;
            case "handshake": return "Heard its partner, and the key was right. Now they're agreeing a session.";
            case "following": return "Heard a steady tone. Tuned to it, and waiting for a message with the right key.";
            case "looking": return "Looking: " + q.optInt("s") + " seconds so far. " + (q.optInt("tones") == 0 ? "No tone heard yet." : "Tones followed: " + q.optInt("tones") + ".");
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
        if (q.has("partner_hz")) b.append("\nPartner at  ").append(freq(q.optDouble("partner_hz"))).append(off(q.optDouble("partner_hz") - send));
        else if (q.has("tone_hz")) b.append("\nTone at     ").append(freq(q.optDouble("tone_hz"))).append(off(q.optDouble("tone_hz") - send));
        if (q.has("tone_x10")) b.append(String.format(Locale.ROOT, "\nTone was    %.1f dB above the noise", q.optInt("tone_x10") / 10.0));
        if (on) b.append("\nCarriers    ").append(q.optInt("sent")).append(" sent");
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
    static final String SIGNAL = "How well each board hears the other. A ping that also brings back the other board's readings.";
    static final String STATUS = "Asks how the other board is: its health, its battery, and whether an output is on.";
    static final String TIME = "Asks for the other board's clock. Both must agree on the time, because the pattern of every message changes each 10 seconds.";
    static final String ROLL = "Pings every partner in turn, and lists who answered.";
    static final String MESSAGE = "Sends a few words. The other board has no screen, so this only shows that text gets through.";

    static final String[][] LINK_WORDS = {
            {"Heard", "How long ago this board last heard its partner."},
            {"Looking for it, 5 of 17", "The normal search. No two boards are on exactly the same frequency, so it listens in 17 places, one after another."},
            {"kHz high or low", "How far the partner's frequency is from this board's. A few kHz, even 40, is normal. The board remembers it."},
            {"Session", "A fresh key the two boards agree when they meet, so old recordings don't work. No session yet means they haven't finished meeting."},
            {"dBm", "How strong the signal is. They're minus numbers: -50 is strong and -100 is weak. It's a rough guess, not a measurement."},
            {"dB above the noise", "How far the signal stands out from the hiss. Higher is better. This one matters most."},
            {"First try, five tries", "A message that gets no answer is sent again, up to five times in all."},
            {"No answer", "Nothing came back. It may still have worked: the answer could be the part that got lost."},
    };
    static final String[][] PILOT_WORDS = {
            {"Pilot carrier", "A plain steady tone, sent just before a message, so the other board can see where to listen. It carries no information."},
            {"The lighthouse", "This board. The beam sweeps while it's looking. It stops on the small lighthouse, its partner, once a tone is heard."},
            {"The rings", "This board has just sent its carrier."},
            {"The green line", "The carrier itself. A steady tone on one frequency is a straight line. It brightens after each one is sent."},
            {"The scale at the bottom", "Frequency, in kHz above or below this board's own. The shaded part is where it's listening. The green mark is where it heard its partner."},
            {"Why they're apart", "Each board's crystal is a little out, so two boards set the same can be up to 48 kHz apart."},
            {"How exact is it?", "\"Sends at\" is what the board aims for. It can't measure its own crystal's error. Tones are read to within about half a kHz."},
            {"Is it safe?", "Anyone could send a tone, so it's only a hint. The board believes nothing until a message made with the right key follows it."},
    };
    static final String[][] TEST_WORDS = {
            {"First try", "The share of pings answered without having to repeat. This is the honest measure of the link."},
            {"Within five tries", "Answered in the end. A command counts as lost only after five tries."},
            {"Round trip", "From sending the ping to having read the answer."},
    };
    static final String[][] LOUD_WORDS = {
            {"Tone", "One steady frequency. LoRat's messages are made of short tones like it, so this is how strong a message can be."},
            {"dB above the noise", "How far the tone stands out from the hiss. Under 4, there's no clear tone."},
            {"kHz high or low", "How far the sender's frequency is from the listener's. Up to 48 is normal."},
            {"Tone and noise in dB", "Against the most the receiver can take, so they're minus numbers. Only compare them on one board at one gain."},
            {"Gain", "How much the listener turns up what it hears. Leave it alone during the test."},
            {"dBm", "Sending power, by the chip maker's scale. Not measured."},
            {"Boost", "Drives the chip's transmitter harder than the maker's own test does."},
    };

    /** The loudness test's reading, from the board's "measure" answer. */
    static String loudness(JSONObject r) {
        if (!r.has("above_noise_x10")) return r.optBoolean("listening") ? "Nothing measured yet. Wait a few seconds and read it again."
                : "Listening for a tone now. This board stays quiet for a minute. Send the tone, then read it again.";
        double up = r.optInt("above_noise_x10") / 10.0;
        String more = String.format(Locale.ROOT, "Tone %.1f dB, noise %.1f dB, at gain %d. Only compare these on this board at this gain.",
                r.optInt("tone_x10") / 10.0, r.optInt("noise_x10") / 10.0, r.optInt("gain"));
        if (up < 4) return "No clear tone, just noise.\n" + more;
        return String.format(Locale.ROOT, "Tone found: %.1f dB above the noise, %s.\n", up, khz(r.optInt("off_hz"))) + more;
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

    /** Partners' node names from a "partners" answer. */
    static String[] partners(JSONObject linkInfo) {
        JSONArray ps = linkInfo == null ? null : linkInfo.optJSONArray("partners");
        int n = ps == null ? 0 : ps.length();
        String[] r = new String[n];
        for (int i = 0; i < n; i++) r[i] = ps.optJSONObject(i).optString("node");
        return r;
    }
}
