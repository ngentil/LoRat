package app.lorat;

import org.json.JSONArray;
import org.json.JSONObject;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;

/** Chat's rules and words: how long a message can be, the / commands, and what's kept. No Android here, so it's tested on the PC. */
final class ChatText {
    private ChatText() {}

    /** What a messaging board's job is called, in its settings. The board shows it to any phone. */
    static final String JOB = "chat";
    static boolean on(JSONObject info) {
        JSONObject c = info == null ? null : info.optJSONObject("config");
        return c != null && JOB.equals(c.optString("job"));
    }

    static final int MOST = 140, MOST_BYTES = 280, KEEP = 200;
    /** What fits in one part. Longer messages go in several, one after another (firmware/src/chat.c). */
    static int quick(boolean slow) { return slow ? 20 : 60; }

    static int letters(String s) { return s.codePointCount(0, s.length()); }
    static int bytes(String s) { return s.getBytes(StandardCharsets.UTF_8).length; }
    static boolean fits(String s) { return letters(s) <= MOST && bytes(s) <= MOST_BYTES; }

    /** About how long it takes to arrive if every part is heard first time, in seconds. From simulated boards. */
    static int seconds(String s, boolean slow) {
        int n = bytes(s), q = quick(slow), parts = Math.max(1, (n + q - 1) / q);
        double t = (n + 6.0 * parts) * 0.14 * (slow ? 4 : 1) + (parts - 1) * (slow ? 6.6 : 3.2);
        return (int) Math.ceil(t);
    }

    static String about(int s) { return s < 60 ? "about " + (s + 4) / 5 * 5 + " seconds" : "about " + (s < 90 ? "a minute" : (s + 30) / 60 + " minutes"); }

    /** The tiny line above the box. Empty while the message is short enough to go in one part. */
    static String note(String s, boolean slow) {
        if (s.startsWith("/")) return "";
        if (letters(s) > MOST) return "Too long: " + letters(s) + " of " + MOST + " characters";
        if (!fits(s)) return "Too long: emoji and some letters count as more than one";
        if (bytes(s) <= quick(slow)) return "";
        return "This message may take longer because it's over " + quick(slow) + " characters: " + about(seconds(s, slow));
    }

    // ================= / commands =================

    /** Name, what it shows, and what the LoRat page's tools call it. "me" and "clear" don't use the radio. */
    static final String[][] COMMANDS = {
            {"/ping", "Is the other board there?", "ping"},
            {"/rssi", "Signal strength, both ways", "signal"},
            {"/snr", "How clear the signal is, both ways", "signal"},
            {"/health", "Its temperature, uptime and lock drops", "health"},
            {"/temp", "How hot its chip is", "health"},
            {"/uptime", "How long it's been running", "health"},
            {"/drops", "How many times it has lost the lock", "health"},
            {"/power", "Its TX power", "levels"},
            {"/gain", "Its RX gain", "levels"},
            {"/status", "Its battery, outputs and faults", "status"},
            {"/battery", "Its battery, if it has one it can read", "status"},
            {"/output", "Is its first output on?", "status"},
            {"/time", "Its clock against yours", "time"},
            {"/restart", "Restarts the other board. Asks first", "restart"},
            {"/stats", "Your board's own numbers", "me"},
            {"/mytemp", "How hot your board's chip is", "link"},
            {"/mypower", "Your board's TX power", "link"},
            {"/mygain", "Your board's RX gain", "link"},
            {"/myuptime", "How long your board's been running", "me"},
            {"/lock", "Is it locked, and how long that took", "link"},
            {"/heard", "When your board last heard the other one", "link"},
            {"/firsttry", "How many messages were answered first try", "link"},
            {"/offset", "How far apart the two boards' frequencies are", "link"},
            {"/channel", "The frequency your board uses", "link"},
            {"/mode", "Normal or slow", "link"},
            {"/clear", "Clears this chat, here and on your board", "clear"},
    };

    /** What your own board says, from its "lorat" object. */
    static String mine(String name, JSONObject l) {
        if (l == null) return "Your board didn't answer";
        JSONArray ps = l.optJSONArray("partners");
        JSONObject p = ps == null || ps.length() == 0 ? new JSONObject() : ps.optJSONObject(0);
        int ok = p.optInt("after_5"), none = p.optInt("no_answer"), ago = p.optInt("heard_s_ago", -1);
        switch (name) {
            case "/mytemp": return "Your chip is at " + l.optInt("temp_x10") / 10.0 + " °C";
            case "/mypower": return "TX power " + (l.has("now_dbm") ? l.optInt("now_dbm") : l.optInt("dbm")) + " dBm";
            case "/mygain": return "RX gain " + (l.has("now_gain") ? l.optInt("now_gain") : l.optInt("gain"));
            case "/lock": return LoRatText.brief(p);
            case "/heard": return ago < 0 ? "Not heard since power-up" : "Heard " + LoRatText.took(ago) + " ago";
            case "/firsttry": return ok + none == 0 ? "Nothing sent yet" : p.optInt("first_try") + " of " + (ok + none) + " answered first try, " + none + " not answered";
            case "/offset": return p.has("xtal_hz") ? LoRatText.khz(p.optInt("xtal_hz")) + " apart. Up to 48 is normal" : "Not known until they've locked";
            case "/channel": return l.optLong("khz") / 1000.0 + " MHz";
            case "/mode": return l.optBoolean("slow") ? "Slow: reaches further, takes longer" : "Normal";
            default: return "";
        }
    }

    /** The commands that start with what's been typed, or none if it isn't a command. */
    static List<String[]> matching(String typed) {
        List<String[]> l = new ArrayList<>();
        String t = typed.trim().toLowerCase(java.util.Locale.ROOT);
        if (t.startsWith("/")) for (String[] c : COMMANDS) if (c[0].startsWith(t)) l.add(c);
        return l;
    }

    static String[] command(String typed) {
        for (String[] c : COMMANDS) if (c[0].equalsIgnoreCase(typed.trim())) return c;
        return null;
    }

    /** The other half of /rssi and /snr: how your own board heard the answer. */
    static String here(String name, JSONObject r, JSONObject l) {
        JSONArray ps = l == null ? null : l.optJSONArray("partners");
        if (!r.optBoolean("answered") || ps == null || ps.length() == 0) return "";
        JSONObject p = ps.optJSONObject(0);
        return name.equals("/rssi") ? "\nYou hear it at " + p.optInt("dbm") + " dBm" : name.equals("/snr") ? "\nYou hear it at SNR " + p.optInt("snr_x2") / 2.0 + " dB" : "";
    }

    /** A command's answer, in words. */
    static String answer(String name, JSONObject r) {
        if (!r.optString("error").isEmpty()) return r.optString("error");
        if (r.optBoolean("answered") && r.has("their_temp_c")) switch (name) {
            case "/temp": return "Its chip is at " + r.optInt("their_temp_c") + " °C";
            case "/uptime": return "Up for " + LoRatText.took(r.optLong("their_up_min") * 60);
            case "/drops": return r.optInt("their_drops") == 0 ? "No lock drops since it started" : r.optInt("their_drops") == 1 ? "1 lock drop since it started" : r.optInt("their_drops") + " lock drops since it started";
            default: break;
        }
        if (r.optBoolean("answered") && r.has("their_dbm") && name.equals("/rssi")) return "It hears you at " + r.optInt("their_dbm") + " dBm";
        if (r.optBoolean("answered") && r.has("their_snr_x2") && name.equals("/snr")) return "It hears you at SNR " + r.optInt("their_snr_x2") / 2.0 + " dB";
        if (r.optBoolean("answered") && r.has("their_power_dbm")) {
            if (name.equals("/power")) return "TX power " + r.optInt("their_power_dbm") + " dBm";
            if (name.equals("/gain")) return "RX gain " + r.optInt("their_gain");
        }
        if (r.optBoolean("answered") && r.has("health")) {
            if (name.equals("/battery")) return "Battery: " + (r.optInt("battery") == 0 ? "it can't read one" : r.optInt("battery") == 1 ? "low" : "OK");
            if (name.equals("/output")) return "Output 1 is " + (r.optBoolean("output_on") ? "on" : "off");
        }
        return LoRatText.result(r);
    }

    // ================= what's been said =================

    static boolean settled(JSONObject m) { String s = m.optString("state"); return !s.equals("waiting") && !s.equals("sending"); }

    /** Where to ask from: before the first message that's still on its way, or else after the last one. 0: the board has restarted. */
    static long after(JSONArray kept, long boot) {
        long last = 0;
        for (int i = 0; i < kept.length(); i++) {
            JSONObject m = kept.optJSONObject(i);
            if (m.optLong("boot") != boot || !m.has("seq")) continue;
            if (!settled(m)) return m.optLong("seq") - 1;
            last = Math.max(last, m.optLong("seq"));
        }
        return last;
    }

    /** Puts a board's answer into what the phone has kept. True if anything changed. */
    static boolean merge(JSONArray kept, JSONObject r, long now) throws Exception {
        boolean any = false;
        long boot = r.optLong("boot");
        for (int i = 0; i < kept.length(); i++) {                    // it restarted with these still to go, and it forgets them then
            JSONObject m = kept.getJSONObject(i);
            if (m.has("seq") && m.optLong("boot") != boot && !settled(m)) { m.put("state", "not delivered"); any = true; }
        }
        JSONArray said = r.optJSONArray("said");
        for (int k = 0; said != null && k < said.length(); k++) {
            JSONObject s = said.getJSONObject(k), have = null;
            for (int i = kept.length() - 1; i >= 0 && have == null; i--) {
                JSONObject m = kept.getJSONObject(i);
                if (m.has("seq") && m.optLong("boot") == boot && m.optLong("seq") == s.optLong("seq")) have = m;
            }
            if (have == null) {
                have = new JSONObject().put("boot", boot).put("seq", s.optLong("seq")).put("text", s.optString("text"))
                        .put("node", s.optString("node")).put("at", now - s.optLong("s_ago") * 1000).put("state", "");
                kept.put(have);
                any = true;
            }
            if (!have.optString("state").equals(s.optString("state")) || have.optInt("part") != s.optInt("part") || have.optInt("parts") != s.optInt("parts")) {
                have.put("state", s.optString("state")).put("part", s.optInt("part")).put("parts", s.optInt("parts"));
                any = true;
            }
        }
        return any;
    }

    /** The last KEEP of them. */
    static JSONArray trim(JSONArray kept) {
        if (kept.length() <= KEEP) return kept;
        JSONArray n = new JSONArray();
        for (int i = kept.length() - KEEP; i < kept.length(); i++) n.put(kept.optJSONObject(i));
        return n;
    }

    /** How much of it the other board has confirmed, 0 to 100. */
    static int percent(JSONObject m) {
        if (m.optString("state").equals("delivered")) return 100;
        return m.optInt("parts") <= 0 ? 0 : 100 * m.optInt("part") / m.optInt("parts");
    }

    /** The small words under a message. */
    static String under(JSONObject m, boolean locked) {
        switch (m.optString("state")) {
            case "waiting": return !locked ? "Waiting for the other board" : m.optInt("parts") > 0 ? "Sending" : "Waiting to go";
            case "sending": return "Sending, " + percent(m) + "%";
            case "delivered": return "Delivered to the other board";
            case "not delivered": return "Not delivered. Tap to send it again";
            case "old firmware": return "The other board needs newer firmware for chat";
            default: return "";
        }
    }
}
