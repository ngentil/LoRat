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
            {"/power up", "Its TX power up 2 dB", "set", "dbm", "+2"},
            {"/power down", "Its TX power down 2 dB", "set", "dbm", "-2"},
            {"/power N", "Sets its TX power, 0 to 20 dBm", "set", "dbm", "N"},
            {"/gain", "Its RX gain", "levels"},
            {"/gain up", "Its RX gain up 2", "set", "gain", "+2"},
            {"/gain down", "Its RX gain down 2", "set", "gain", "-2"},
            {"/gain N", "Sets its RX gain, 20 to 76", "set", "gain", "N"},
            {"/auto", "Does it pick its own power and gain?", "levels"},
            {"/auto on", "It picks its own power and gain. Best left off for now", "set", "auto", "2"},
            {"/auto off", "It keeps to the power and gain you set", "set", "auto", "0"},
            {"/status", "Its battery, outputs and faults", "status"},
            {"/battery", "Its battery, if it has one it can read", "status"},
            {"/output", "Is its first output on?", "status"},
            {"/time", "Its clock against yours", "time"},
            {"/restart", "Restarts the other board. Asks first", "restart", "peer", "0"},
            {"/restart me", "Restarts your board. Asks first", "restart", "me", "0"},
            {"/restart both", "Restarts both boards. Asks first", "restart", "both", "0"},
            {"/scratch", "The other board forgets the frequencies and restarts", "restart", "peer", "1"},
            {"/scratch me", "Your board forgets the frequencies and restarts", "restart", "me", "1"},
            {"/scratch both", "Both do, to time a first lock", "restart", "both", "1"},
            {"/stats", "Your board's own numbers", "me"},
            {"/mytemp", "How hot your board's chip is", "link"},
            {"/mypower", "Your board's TX power", "link"},
            {"/mypower up", "Your TX power up 2 dB", "set", "dbm", "+2"},
            {"/mypower down", "Your TX power down 2 dB", "set", "dbm", "-2"},
            {"/mypower N", "Sets your TX power, 0 to 20 dBm", "set", "dbm", "N"},
            {"/mygain", "Your board's RX gain", "link"},
            {"/mygain up", "Your RX gain up 2", "set", "gain", "+2"},
            {"/mygain down", "Your RX gain down 2", "set", "gain", "-2"},
            {"/mygain N", "Sets your RX gain, 20 to 76", "set", "gain", "N"},
            {"/myauto", "Does your board pick its own power and gain?", "link"},
            {"/myauto on", "It picks its own power and gain. Best left off for now", "set", "auto", "2"},
            {"/myauto watch", "It changes nothing, and logs what it would do", "set", "auto", "1"},
            {"/myauto off", "It keeps to the power and gain you set", "set", "auto", "0"},
            {"/myuptime", "How long your board's been running", "me"},
            {"/lock", "Is it locked, and how long that took", "link"},
            {"/heard", "When your board last heard the other one", "link"},
            {"/firsttry", "How many messages were answered first try", "link"},
            {"/offset", "How far apart the two boards' frequencies are", "link"},
            {"/channel", "The frequency your board uses", "link"},
            {"/channel N", "Sets it in MHz, like 2425. Your board only", "set", "khz", "N"},
            {"/mode", "Normal or slow", "link"},
            {"/mode slow", "Reaches further, takes longer. Your board only", "set", "slow", "1"},
            {"/mode normal", "Quicker. Your board only", "set", "slow", "0"},
            {"/dummy", "Does your board send dummy messages?", "link"},
            {"/dummy off", "No dummy messages", "set", "dummy_s", "0"},
            {"/dummy N", "One about every N seconds, so quiet times don't stand out", "set", "dummy_s", "N"},
            {"/switch", "Can LoRat switch your board's outputs?", "link"},
            {"/switch off", "Your board's outputs go off and stay off", "set", "switch", "0"},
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
            case "/myauto": return l.optInt("auto") == 2 ? "On: using " + l.optInt("now_dbm") + " dBm and RX gain " + l.optInt("now_gain") : l.optInt("auto") == 1 ? "Watching: it changes nothing" : "Off";
            case "/dummy": return l.optInt("dummy_s") == 0 ? "Off" : "One about every " + l.optInt("dummy_s") + " seconds";
            case "/switch": return l.optBoolean("switch") ? "Yes. /switch off stops it" : "No. Turning it on needs the 3-second hold on the Settings page";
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
        if (t.startsWith("/")) for (String[] c : COMMANDS) if (number(c) ? stem(c).startsWith(t) || t.startsWith(stem(c)) && digits(t.substring(stem(c).length())) : c[0].startsWith(t)) l.add(c);
        return l;
    }

    static String[] command(String typed) {
        String t = typed.trim().toLowerCase(java.util.Locale.ROOT).replaceAll(" +", " ");
        for (String[] c : COMMANDS) {
            if (!number(c)) { if (c[0].equals(t)) return c; }
            else if (t.startsWith(stem(c)) && digits(t.substring(stem(c).length()))) return new String[]{t, c[1], c[2], c[3], t.substring(stem(c).length())};
        }
        return null;
    }

    /** One that needs a number typed after it: "/gain N". */
    static boolean number(String[] c) { return c[0].endsWith(" N"); }
    static String stem(String[] c) { return c[0].substring(0, c[0].length() - 1); }
    private static boolean digits(String s) { return s.matches("[0-9]{1,4}([.][0-9]{1,3})?"); }

    /** Is this about the other board? The rest are your own board's. */
    static boolean theirs(String[] c) { return c[0].matches("/(power|gain|auto)( .*)?"); }

    /** What "set" should send, from the setting now. Throws the reason if it can't be. */
    static int value(String[] c, int now) {
        String key = c[3], v = c[4];
        if (key.equals("khz")) {
            long khz = Math.round(Double.parseDouble(v) * 1000);
            String why = LoRatText.freqWhy(khz);
            if (why != null) throw new IllegalArgumentException(why);
            return (int) khz;
        }
        if (v.contains(".")) throw new IllegalArgumentException("Whole numbers only");
        int n = v.startsWith("+") || v.startsWith("-") ? now + Integer.parseInt(v) : Integer.parseInt(v);
        int low = key.equals("gain") ? LoRatText.MIN_GAIN : 0, high = key.equals("gain") ? LoRatText.MAX_GAIN : key.equals("dbm") ? LoRatText.MAX_DBM : key.equals("dummy_s") ? 3600 : 2;
        if (v.startsWith("+") || v.startsWith("-")) n = Math.max(low, Math.min(high, n));
        if (n < low || n > high) throw new IllegalArgumentException("That goes from " + low + " to " + high);
        if (key.equals("dbm") && n > now + LoRatText.STEP_DBM) throw new IllegalArgumentException("Power goes up " + LoRatText.STEP_DBM + " dB at a time. It's " + now + " dBm now, so " + (now + LoRatText.STEP_DBM) + " is next");
        return n;
    }

    /** What to ask before a change that can cut the link or turn the power up. Empty: just do it. */
    static String sure(String[] c, int now, int to) {
        switch (c[3]) {
            case "dbm": return to > now ? LoRatText.powerUp(now, to) : "";
            case "khz": case "slow": return "This changes your board only. The two can't hear each other until the other board is changed to match, over USB.";
            case "auto": return to == 2 ? "It can take a signal that's too loud for one that's too quiet, and lose the lock." : "";
            case "switch": return "Its outputs go off and stay off.";
            default: return "";
        }
    }

    /** What a change to your own board came to. */
    static String done(String key, int to) {
        switch (key) {
            case "dbm": return "Your TX power is " + to + " dBm";
            case "gain": return "Your RX gain is " + to;
            case "auto": return to == 2 ? "Your board picks its own power and gain" : to == 1 ? "Your board watches, and changes nothing" : "Your board keeps to the power and gain you set";
            case "khz": return "Your board is on " + to / 1000.0 + " MHz. Change the other one to match";
            case "slow": return (to == 1 ? "Slow" : "Normal") + " mode. Change the other board to match";
            case "dummy_s": return to == 0 ? "No dummy messages" : "A dummy message about every " + to + " seconds";
            default: return "LoRat can't switch your board's outputs now";
        }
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
            if (name.equals("/auto")) return r.optString("their_levels").equals("automatic") ? "On: using " + r.optInt("their_power_dbm") + " dBm and RX gain " + r.optInt("their_gain") : "Off";
            if (r.optString("answer").equals("refused") && name.startsWith("/auto ")) return "It said no. It needs firmware 0.1.46 or newer for that";
            if (r.optString("answer").equals("refused") && r.optString("their_levels").equals("automatic")) return "It said no: it's picking its own. Send /auto off first";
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
            // One this phone has just shown, before the board could say it had it
            if (!s.optString("state").equals("got")) for (int i = 0; i < kept.length() && have == null; i++) {
                JSONObject m = kept.getJSONObject(i);
                if (m.optBoolean("local") && m.optString("text").equals(s.optString("text"))) {
                    have = m;
                    m.remove("local");
                    m.put("boot", boot).put("seq", s.optLong("seq")).put("node", s.optString("node"));
                    any = true;
                }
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

    /** A message this phone has just been asked to send. It shows at once: in slow mode a board can be too busy sending to answer for 14 seconds. */
    static JSONObject written(String text, long now) throws Exception {
        return new JSONObject().put("local", true).put("state", "waiting").put("text", text).put("at", now);
    }

    /** The board has answered since, and it doesn't have this one: it never got there. True if any changed. */
    static boolean lost(JSONArray kept, long now) throws Exception {
        boolean any = false;
        for (int i = 0; i < kept.length(); i++) {
            JSONObject m = kept.getJSONObject(i);
            if (m.optBoolean("local") && now - m.optLong("at") > 60000) { m.remove("local"); m.put("state", "not delivered"); any = true; }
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
            case "waiting": return m.optBoolean("local") ? "Going to your board" : !locked ? "Waiting for the other board" : m.optInt("parts") > 0 ? "Sending" : "Waiting to go";
            case "sending": return "Sending, " + percent(m) + "%";
            case "delivered": return "Delivered";
            case "not delivered": return "Not delivered. Tap to send it again";
            case "old firmware": return "The other board needs newer firmware for chat";
            default: return "";
        }
    }
}
