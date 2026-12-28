package app.lorat;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * Chat's / commands: /txpower --s 6. Which board, what about it, and an option. The drop-down, the list of them all and the checking
 * all come from the one table here. No Android in it, so it's tested on the PC. ChatPage does the sending.
 */
final class ChatCommands {
    private ChatCommands() {}

    /** ASK: any board. FAR: only the other board, over LoRat. NEAR: only the one on the cable. DO: does something, and takes no options. */
    private static final int ASK = 1, SET = 2, FAR = 4, NEAR = 8, DO = 16;

    static final class Thing {
        final String name, says, key, range;
        final int kind;
        Thing(String name, String says, int kind, String key, String range) { this.name = name; this.says = says; this.kind = kind; this.key = key; this.range = range; }
        boolean is(int k) { return (kind & k) != 0; }
        boolean steps() { return key.equals("dbm") || key.equals("gain"); }
    }

    static final Thing[] THINGS = {
            new Thing("power", "TX power", ASK | SET, "dbm", "0 to 20 dBm, up 2 at a time"),
            new Thing("gain", "RX gain", ASK | SET, "gain", "20 to 76. Start at " + LoRatText.USUAL_GAIN),
            new Thing("auto", "Automatic power and gain. Best left off for now", ASK | SET, "auto", "on, watch or off"),
            new Thing("all", "Power, gain, signal, temperature and uptime in one go", ASK, "", ""),
            new Thing("health", "Temperature, uptime and lock drops", ASK, "", ""),
            new Thing("temp", "How hot its chip is", ASK, "", ""),
            new Thing("uptime", "How long it's been running", ASK, "", ""),
            new Thing("drops", "How many times it has lost the lock", ASK, "", ""),
            new Thing("rssi", "How strongly it hears the other board", ASK, "", ""),
            new Thing("snr", "How clearly it hears the other board", ASK, "", ""),
            new Thing("status", "Battery, outputs and faults", ASK | FAR, "", ""),
            new Thing("battery", "Its battery, if it has one it can read", ASK | FAR, "", ""),
            new Thing("output", "Is its first output on?", ASK | FAR, "", ""),
            new Thing("time", "Its clock against this board's", ASK | FAR, "", ""),
            new Thing("stats", "Everything it has counted", ASK | NEAR, "", ""),
            new Thing("channel", "Its frequency. Both boards must match", ASK | SET | NEAR, "khz", "2402 to 2449 MHz, not within 1 of 2440"),
            new Thing("mode", "Normal or slow. Both boards must match", ASK | SET | NEAR, "slow", "slow or normal"),
            new Thing("dummy", "Messages that hide when you're really sending", ASK | SET | NEAR, "dummy_s", "off, or seconds between them"),
            new Thing("switch", "Can LoRat switch its outputs?", ASK | SET | NEAR, "switch", "off. Turning it on is on the Settings page"),
            new Thing("restart", "Restarts it. Asks first", DO, "", ""),
            new Thing("scratch", "Forgets the frequencies and restarts, to time a first lock", DO, "", ""),
    };

    /** The ones that aren't about one board. */
    static final String[][] PLAIN = {
            {"ping", "Is the other board there?"},
            {"lock", "Are they locked, and how long did it take?"},
            {"heard", "When the other board was last heard"},
            {"firsttry", "How many messages were answered first try"},
            {"offset", "How far apart the two boards' frequencies are"},
            {"undo", "Puts back the last setting you changed here"},
            {"help", "Every command, with its options"},
            {"clear", "Clears this chat, here and on your board"},
    };

    static final class Cmd {
        /** board: tx, rx, both or empty. op: q, s, up, down or do. */
        String board = "", name = "", op = "do", value = "";
        Thing thing;
        String shown() { return "/" + board + name + (op.equals("q") || op.equals("do") ? "" : " --" + op + (value.isEmpty() ? "" : " " + value)); }
    }

    /** One line of the drop-down. run: tapping it sends it. Otherwise it goes in the box, and the next options show. */
    static final class Row {
        final String text, says;
        final boolean run;
        Row(String text, String says, boolean run) { this.text = text; this.says = says; this.run = run; }
    }

    /** A phone's keyboard turns two hyphens into one long dash. */
    private static String tidy(String s) {
        s = s.toLowerCase(Locale.ROOT).replaceAll("[\u2014\u2013]", "--").replaceAll("\\s+", " ");
        s = s.startsWith("/") ? s.substring(1) : s;
        return s.startsWith(" ") ? s.substring(1) : s;
    }
    private static String board(String t) { return t.startsWith("both") ? "both" : t.startsWith("tx") ? "tx" : t.startsWith("rx") ? "rx" : ""; }
    private static Thing thing(String name) {
        for (Thing t : THINGS) if (t.name.equals(name)) return t;
        return null;
    }

    /** Can this be done to this board, from the one on the cable (near: tx or rx)? */
    private static boolean fits(Thing t, String board, String near) {
        if (board.equals("both")) return !t.is(FAR) && !t.is(NEAR);
        return t.is(FAR) ? !board.equals(near) : !t.is(NEAR) || board.equals(near);
    }

    /** What was typed, or an IllegalArgumentException that says what's wrong with it. */
    static Cmd parse(String typed, String near) {
        String t = tidy(typed).trim();
        Cmd c = new Cmd();
        for (String[] p : PLAIN) if (t.equals(p[0])) { c.name = p[0]; return c; }
        c.board = board(t);
        if (c.board.isEmpty()) throw new IllegalArgumentException("There's no /" + t + ". Type / to see them all");
        String[] w = t.substring(c.board.length()).trim().split(" ");
        c.name = w[0];
        c.thing = thing(c.name);
        if (c.name.isEmpty()) throw new IllegalArgumentException("Add what you want, like /" + c.board + "temp");
        if (c.thing == null) throw new IllegalArgumentException("There's no /" + c.board + c.name + ". Type /" + c.board + " to see them all");
        if (!fits(c.thing, c.board, near)) throw new IllegalArgumentException(c.board.equals("both") ? "/" + c.name + " is for one board at a time"
                : c.thing.is(NEAR) ? "Plug into the " + c.board.toUpperCase(Locale.ROOT) + " for that one" : "That one only asks the other board");
        if (c.thing.is(DO)) {
            if (w.length > 1) throw new IllegalArgumentException("/" + c.board + c.name + " has no options");
            return c;
        }
        c.op = "q";
        if (w.length == 1) return c;
        boolean dash = w[1].startsWith("-");
        String o = w[1].replaceFirst("^-+", "");
        if (dash && (o.equals("q") || o.equals("query") || o.equals("ask"))) { if (w.length > 2) throw new IllegalArgumentException("--q takes nothing after it"); return c; }
        if (!c.thing.is(SET)) throw new IllegalArgumentException("/" + c.board + c.name + " can only be asked");
        if (c.board.equals("both")) throw new IllegalArgumentException("Set one board at a time: /tx" + c.name + " or /rx" + c.name);
        if (o.equals("up") || o.equals("down")) {
            if (!c.thing.steps()) throw new IllegalArgumentException("That one takes " + c.thing.range);
            if (w.length > 2) throw new IllegalArgumentException("--" + o + " takes nothing after it");
            c.op = o;
            return c;
        }
        c.op = "s";
        if (dash && !o.equals("s") && !o.equals("set")) throw new IllegalArgumentException("There's no --" + o + ". Try --q or --s");
        if (w.length != (dash ? 3 : 2)) throw new IllegalArgumentException("Type one value after --s: " + c.thing.range);
        c.value = w[dash ? 2 : 1];
        return c;
    }

    /** The drop-down for what's been typed so far. known: that board's power or gain if it's been seen, or null. */
    static List<Row> rows(String typed, String near, Integer known) {
        List<Row> l = new ArrayList<>();
        if (!typed.startsWith("/")) return l;
        String t = tidy(typed), b = board(t);
        if (b.isEmpty()) {
            for (String n : new String[]{"tx", "rx", "both"})
                if (n.startsWith(t)) l.add(new Row("/" + n, n.equals("both") ? "Ask or restart both boards" : "Everything for the " + n.toUpperCase(Locale.ROOT) + (n.equals(near) ? ", this board" : ", over LoRat"), false));
            for (String[] p : PLAIN) if (p[0].startsWith(t.trim())) l.add(new Row("/" + p[0], p[1], true));
            if (!t.isEmpty()) for (Thing x : THINGS) if (x.name.startsWith(t.trim()))              // "/temp": whose?
                for (String n : new String[]{"tx", "rx"}) if (fits(x, n, near)) l.add(new Row("/" + n + x.name, x.says, !x.is(SET)));
            return l;
        }
        String rest = t.substring(b.length());
        if (rest.startsWith(" ")) rest = rest.substring(1);
        String[] w = rest.split(" ", 2);
        Thing x = thing(w[0]);
        if (x == null || !fits(x, b, near)) {
            if (w.length == 1) for (Thing y : THINGS) if (y.name.startsWith(w[0]) && fits(y, b, near)) l.add(new Row("/" + b + y.name, y.says, !y.is(SET) || b.equals("both")));
            return l;
        }
        String at = "/" + b + x.name, o = w.length > 1 ? w[1] : "";
        if (x.is(DO)) { if (o.isEmpty()) l.add(new Row(at, x.says, true)); return l; }
        boolean set = x.is(SET) && !b.equals("both");
        String[] ow = o.split(" ", 2);
        if (set && (ow[0].equals("--s") || ow[0].equals("--set") || ow[0].equals("-s")) || set && !o.isEmpty() && !o.startsWith("-")) {
            String v = o.startsWith("-") ? ow.length > 1 ? ow[1].trim() : "" : o.trim();
            for (String[] c : values(x, known)) if (c[0].startsWith(v)) l.add(new Row(at + " --s " + c[0], c[1], true));
            boolean there = false;
            for (Row r : l) there |= r.text.equals(at + " --s " + v);
            if (!there && v.matches("[0-9.]+")) l.add(0, new Row(at + " --s " + v, "Takes " + x.range, true));
            return l;
        }
        option(l, at, "--q", "Ask what it is now", o, true);
        if (set) {
            option(l, at, "--s", "Set it: " + x.range, o, false);
            if (x.steps()) { option(l, at, "--up", "Up 2", o, true); option(l, at, "--down", "Down 2", o, true); }
        }
        return l;
    }
    private static void option(List<Row> l, String at, String o, String says, String typed, boolean run) {
        if (o.startsWith(typed.trim())) l.add(new Row(at + " " + o, says, run));
    }

    /** Values to pick from. Any other in the range can be typed. */
    static List<String[]> values(Thing t, Integer known) {
        List<String[]> l = new ArrayList<>();
        switch (t.key) {
            case "dbm": case "gain": {
                boolean p = t.key.equals("dbm");
                int low = p ? 0 : LoRatText.MIN_GAIN, high = p ? LoRatText.MAX_DBM : LoRatText.MAX_GAIN;
                java.util.TreeSet<Integer> s = new java.util.TreeSet<>();
                if (known == null) for (int v : p ? new int[]{0, 2, 4, 10, 20} : new int[]{40, 50, 55, 60, 65, 70}) s.add(v);
                else {
                    for (int d : p ? new int[]{-4, -2, -1, 0, 1, 2} : new int[]{-5, -2, -1, 0, 1, 2, 5}) s.add(known + d);
                    if (!p) s.add(LoRatText.USUAL_GAIN); else if (known > 4) { s.add(0); s.add(4); }
                }
                for (int v : s) if (v >= low && v <= high) l.add(new String[]{String.valueOf(v), known != null && v == known ? "What it is now" : p ? v + " dBm" : v == LoRatText.USUAL_GAIN ? "The usual gain" : "Gain " + v});
                break;
            }
            case "auto": l.add(new String[]{"off", "It keeps to the power and gain you set"}); l.add(new String[]{"watch", "It changes nothing, and logs what it would do"}); l.add(new String[]{"on", "It picks its own"}); break;
            case "khz": for (String m : new String[]{"2410", "2425", "2445"}) l.add(new String[]{m, m + " MHz"}); break;
            case "slow": l.add(new String[]{"slow", "Reaches further, takes longer"}); l.add(new String[]{"normal", "Quicker"}); break;
            case "dummy_s": l.add(new String[]{"off", "None"}); for (String s : new String[]{"30", "60", "300"}) l.add(new String[]{s, "One about every " + s + " seconds"}); break;
            default: l.add(new String[]{"off", "Its outputs go off and stay off"});
        }
        return l;
    }

    /** What to send for this, from the setting now. Throws the reason if it can't be. */
    static int value(Cmd c, int now) {
        String key = c.thing.key, v = c.value;
        int low = key.equals("gain") ? LoRatText.MIN_GAIN : 0, high = key.equals("gain") ? LoRatText.MAX_GAIN : key.equals("dbm") ? LoRatText.MAX_DBM : 3600;
        if (c.op.equals("up")) return Math.min(high, now + 2);
        if (c.op.equals("down")) return Math.max(low, now - 2);
        if (key.equals("auto") || key.equals("slow") || key.equals("switch") || key.equals("dummy_s") && v.equals("off")) {
            int n = v.equals("off") || v.equals("normal") && key.equals("slow") ? 0 : v.equals("on") && key.equals("auto") ? 2 : v.equals("watch") && key.equals("auto") || v.equals("slow") && key.equals("slow") ? 1 : -1;
            if (n < 0 || key.equals("slow") && v.equals("off")) throw new IllegalArgumentException("That one takes " + c.thing.range);
            return n;
        }
        if (!v.matches(key.equals("khz") ? "[0-9]{1,4}([.][0-9]{1,3})?" : "[0-9]{1,4}")) throw new IllegalArgumentException("That one takes " + c.thing.range);
        if (key.equals("khz")) {
            long khz = Math.round(Double.parseDouble(v) * 1000);
            String why = LoRatText.freqWhy(khz);
            if (why != null) throw new IllegalArgumentException(why);
            return (int) khz;
        }
        int n = Integer.parseInt(v);
        if (n < low || n > high) throw new IllegalArgumentException("That goes from " + low + " to " + high);
        if (key.equals("dbm") && n > now + LoRatText.STEP_DBM) throw new IllegalArgumentException("Power goes up " + LoRatText.STEP_DBM + " dB at a time. It's " + now + " dBm now, so " + (now + LoRatText.STEP_DBM) + " is next");
        return n;
    }

    /** What to ask before a change that can cut the link or turn the power up. Empty: just do it. */
    static String sure(String key, int now, int to) {
        switch (key) {
            case "dbm": return to > now ? LoRatText.powerUp(now, to) : "";
            case "khz": case "slow": return to == now ? "" : "This changes this board only. The two can't hear each other until the other one is changed to match, over USB.";
            case "auto": return to == 2 ? "It can take a signal that's too loud for one that's too quiet, and lose the lock." : "";
            case "switch": return "Its outputs go off and stay off.";
            default: return "";
        }
    }

    /** A setting in words. */
    static String words(String key, int v) {
        switch (key) {
            case "dbm": return "TX power " + v + " dBm";
            case "gain": return "RX gain " + v;
            case "auto": return v == 2 ? "Automatic is on" : v == 1 ? "Automatic is watching: it changes nothing" : "Automatic is off";
            case "khz": return v / 1000.0 + " MHz";
            case "slow": return v == 1 ? "Slow mode" : "Normal mode";
            case "dummy_s": return v == 0 ? "No dummy messages" : "A dummy message about every " + v + " seconds";
            default: return v == 1 ? "LoRat can switch its outputs" : "LoRat can't switch its outputs. Turning that on needs the 3-second hold on the Settings page";
        }
    }

    /** A setting now, from this board's own "lorat" object. */
    static int now(String key, JSONObject l) {
        if (key.equals("slow") || key.equals("switch")) return l.optBoolean(key) ? 1 : 0;
        return l.optInt(key, key.equals("gain") ? LoRatText.USUAL_GAIN : 0);
    }

    /** The board on the cable, answering for itself. up: its uptime in seconds. */
    static String near(String name, JSONObject l, long up) {
        if (l == null) return "No answer over USB";
        JSONArray ps = l.optJSONArray("partners");
        JSONObject p = ps == null || ps.length() == 0 ? new JSONObject() : ps.optJSONObject(0);
        boolean auto = l.optInt("auto") == 2, heard = p.optInt("heard_s_ago", -1) >= 0;
        Thing t = thing(name);
        switch (name) {
            case "power": return words("dbm", auto ? l.optInt("now_dbm") : l.optInt("dbm")) + (auto ? ", picked by itself" : "");
            case "gain": return words("gain", auto ? l.optInt("now_gain") : now("gain", l)) + (auto ? ", picked by itself" : "");
            case "temp": return "Chip " + l.optInt("temp_x10") / 10.0 + " °C";
            case "uptime": return "Up for " + LoRatText.took(up);
            case "drops": return drops(p.optInt("drops"));
            case "rssi": return heard ? "Hears the other board at " + p.optInt("dbm") + " dBm" : "Hasn't heard the other board yet";
            case "snr": return heard ? "Hears the other board at SNR " + p.optInt("snr_x2") / 2.0 + " dB" : "Hasn't heard the other board yet";
            case "health": return near("temp", l, up) + "\n" + near("uptime", l, up) + "\n" + near("drops", l, up);
            case "all": return near("power", l, up) + "\n" + near("gain", l, up) + "\n" + near("rssi", l, up) + "\n" + near("snr", l, up) + "\n" + near("health", l, up);
            default: return t != null && t.is(SET) ? words(t.key, now(t.key, l)) : "";
        }
    }
    private static String drops(int n) { return n == 0 ? "No lock drops since it started" : n == 1 ? "1 lock drop since it started" : n + " lock drops since it started"; }

    /** The LoRat messages that find this out from the other board. */
    static String[] asks(String name) {
        switch (name) {
            case "power": case "gain": case "auto": return new String[]{"levels"};
            case "rssi": case "snr": return new String[]{"signal"};
            case "temp": case "uptime": case "drops": case "health": return new String[]{"health"};
            case "all": return new String[]{"levels", "signal", "health"};
            case "battery": case "output": case "status": return new String[]{"status"};
            default: return new String[]{"time"};
        }
    }

    /** The other board's answer to one of those, in words. */
    static String far(String name, JSONObject r) {
        if (r == null) return "No answer over USB";
        if (!r.optString("error").isEmpty()) return r.optString("error");
        if (!r.optBoolean("answered")) return LoRatText.result(r);
        String s = null;
        if (r.has("their_power_dbm")) {
            String p = words("dbm", r.optInt("their_power_dbm")), g = words("gain", r.optInt("their_gain"));
            boolean auto = r.optString("their_levels").equals("automatic");
            s = name.equals("power") ? p : name.equals("gain") ? g : name.equals("auto") ? auto ? words("auto", 2) + ": " + p + ", " + g : "Automatic is off" : p + "\n" + g;
        } else if (r.has("their_dbm")) {
            String a = "Hears the other board at " + r.optInt("their_dbm") + " dBm", b = "Hears the other board at SNR " + r.optInt("their_snr_x2") / 2.0 + " dB";
            s = name.equals("rssi") ? a : name.equals("snr") ? b : a + "\n" + b;
        } else if (r.has("their_temp_c")) {
            String a = "Chip " + r.optInt("their_temp_c") + " °C", b = "Up for " + LoRatText.took(r.optLong("their_up_min") * 60), c = drops(r.optInt("their_drops"));
            s = name.equals("temp") ? a : name.equals("uptime") ? b : name.equals("drops") ? c : a + "\n" + b + "\n" + c;
        } else if (r.has("health") && name.equals("battery")) s = "Battery: " + (r.optInt("battery") == 0 ? "it can't read one" : r.optInt("battery") == 1 ? "low" : "OK");
        else if (r.has("health") && name.equals("output")) s = "Output 1 is " + (r.optBoolean("output_on") ? "on" : "off");
        return s != null ? s : LoRatText.result(r);
    }

    /** What came of setting something on the other board. */
    static String farSet(String key, int to, JSONObject r) {
        if (r == null || !r.optString("error").isEmpty() || !r.optBoolean("answered")) return far("", r);
        if (r.optString("answer").equals("refused")) return "It said no. " + (key.equals("auto") ? "It needs firmware 0.1.46 or newer for that"
                : r.optString("their_levels").equals("automatic") ? "It's picking its own: turn its automatic off first" : "It has " + words("dbm", r.optInt("their_power_dbm")) + ", " + words("gain", r.optInt("their_gain")));
        if (r.optString("answer").equals("busy")) return "It's still trying out the last change. Try again in a minute";
        if (!r.optString("answer").equals("done")) return LoRatText.result(r);
        return words(key, to) + (r.optString("their_levels").equals("trial") ? ". On trial: it goes back in 300 seconds unless a ping gets through" : "");
    }

    /** The ones that aren't about one board. l: this board's own "lorat" object. */
    static String plain(String name, JSONObject l) {
        JSONArray ps = l == null ? null : l.optJSONArray("partners");
        if (ps == null || ps.length() == 0) return "This board doesn't know the other one yet";
        JSONObject p = ps.optJSONObject(0);
        int ok = p.optInt("after_5"), none = p.optInt("no_answer"), ago = p.optInt("heard_s_ago", -1);
        switch (name) {
            case "lock": return LoRatText.brief(p);
            case "heard": return ago < 0 ? "Not heard since power-up" : "Heard " + LoRatText.took(ago) + " ago";
            case "firsttry": return ok + none == 0 ? "Nothing sent yet" : p.optInt("first_try") + " of " + (ok + none) + " answered first try, " + none + " not answered";
            default: return p.has("xtal_hz") ? LoRatText.khz(p.optInt("xtal_hz")) + " apart. Up to 48 is normal" : "Not known until they've locked";
        }
    }

    /** The whole list, for looking things up: a heading alone, or a command, what it's for with its options, and what to put in the chat box. */
    static List<String[]> all(String near) {
        List<String[]> l = new ArrayList<>();
        String far = near.equals("tx") ? "rx" : "tx";
        for (int part = 0; part < 5; part++) {
            l.add(new String[]{new String[]{"Settings on either board", "Ask either board", "Ask the other board", "Only the board on the cable", "Restart"}[part]});
            for (Thing t : THINGS) {
                int in = t.is(DO) ? 4 : t.is(NEAR) ? 3 : t.is(FAR) ? 2 : t.is(SET) ? 0 : 1;
                if (in != part) continue;
                String who = in == 3 ? near : in == 2 ? far : "tx", s = "/" + who + t.name + (in == 2 || in == 3 ? "" : "   /" + (who.equals("tx") ? "rx" : "tx") + t.name + "   /both" + t.name);
                String o = t.is(DO) ? "" : t.is(SET) ? "\n--q  ask what it is now\n--s  set it: " + t.range + (t.steps() ? "\n--up, --down  2 at a time" : "") + (in == 0 ? "\n/both only asks" : "") : "";
                l.add(new String[]{s, t.says + o, "/" + (in == 3 ? near : far) + t.name});
            }
        }
        l.add(new String[]{"The link, and this chat"});
        for (String[] p : PLAIN) l.add(new String[]{"/" + p[0], p[1], "/" + p[0]});
        return l;
    }
}
