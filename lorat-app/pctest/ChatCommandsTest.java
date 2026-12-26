package app.lorat;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.List;

/** Chat's / commands: what can be typed, what the drop-down offers at each step, and the words that come back. */
public class ChatCommandsTest {
    private static String shown(String typed, String near) { return ChatCommands.parse(typed, near).shown(); }
    private static String no(String typed, String near) {
        try { ChatCommands.parse(typed, near); } catch (IllegalArgumentException e) { return e.getMessage(); }
        throw new AssertionError(typed + " was taken");
    }
    private static String rows(String typed, String near, Integer known) {
        StringBuilder b = new StringBuilder();
        for (ChatCommands.Row r : ChatCommands.rows(typed, near, known)) b.append(r.text).append(r.run ? "! " : "  ");
        return b.toString().trim();
    }
    private static int value(String typed, int now) { return ChatCommands.value(ChatCommands.parse(typed, "rx"), now); }
    private static boolean refused(String typed, int now) {
        try { value(typed, now); } catch (IllegalArgumentException e) { return !e.getMessage().isEmpty(); }
        return false;
    }

    public static void main(String[] args) throws Exception {
        // the same thing, typed every way. A phone's keyboard makes one long dash of two
        for (String s : new String[]{"/txpower --s 6", "/txpower 6", "/TXPower --S 6 ", "/tx power --set 6", "/txpower -s 6", "/txpower \u2014s 6", "/txpower \u2013s  6"})
            assert shown(s, "rx").equals("/txpower --s 6") : s + " " + shown(s, "rx");
        for (String s : new String[]{"/rxgain", "/rxgain --q", "/rx gain \u2014q", "/rxgain --query"}) assert ChatCommands.parse(s, "tx").op.equals("q") : s;
        assert shown("/txpower --up", "tx").equals("/txpower --up") && shown("/rxgain down", "tx").equals("/rxgain --down") && shown("/bothtemp", "tx").equals("/bothtemp");
        assert no("/nope", "tx").contains("/nope") && no("/tx", "tx").contains("/txtemp") && no("/txnope", "tx").contains("/txnope");
        assert no("/txtemp 5", "tx").contains("only be asked") && no("/txpower --z", "tx").contains("--z") && no("/txpower --s", "tx").contains("0 to 20") && no("/txrestart 5", "tx").contains("no options");
        assert no("/bothpower 6", "tx").contains("/txpower") && no("/rxmode slow", "tx").startsWith("Plug into the RX") && no("/txbattery", "tx").contains("other board") && no("/txauto --up", "tx").contains("watch");

        // the drop-down, a step at a time
        String top = rows("/", "tx", null);
        assert top.startsWith("/tx  /rx  /both  /ping!") && top.contains("/undo!") && top.contains("/help!") && !top.contains("/txpower") : top;
        assert rows("hello", "tx", null).isEmpty() && rows("", "tx", null).isEmpty();
        String tx = rows("/tx", "tx", null), rx = rows("/rx", "tx", null);
        assert tx.contains("/txpower ") && tx.contains("/txmode ") && tx.contains("/txtemp!") && !tx.contains("battery") : tx;
        assert rx.contains("/rxbattery!") && !rx.contains("/rxmode") && !rx.contains("/rxstats") && rx.contains("/rxrestart!") : rx;
        assert rows("/both", "tx", null).contains("/bothpower!") && !rows("/both", "tx", null).contains("bothmode");
        assert rows("/txpower", "rx", null).equals("/txpower --q!  /txpower --s  /txpower --up!  /txpower --down!".replace("!  ", "! ")) : rows("/txpower", "rx", null);
        assert rows("/txpower --u", "rx", null).equals("/txpower --up!") && rows("/txpower \u2014d", "rx", null).equals("/txpower --down!");
        String s4 = rows("/txpower --s ", "rx", 4);
        assert s4.contains("--s 6!") && s4.contains("--s 0!") && !s4.contains("--s 7") && !s4.contains("--s 20") : s4;
        assert rows("/txpower 7", "rx", 6).equals("/txpower --s 7!") && rows("/rxgain --s 53", "tx", 40).equals("/rxgain --s 53!");
        assert rows("/rxauto --s", "tx", null).equals("/rxauto --s off! /rxauto --s watch! /rxauto --s on!") && rows("/txmode s", "tx", null).equals("/txmode --s slow!");
        assert rows("/temp", "tx", null).equals("/txtemp! /rxtemp!") && rows("/battery", "tx", null).equals("/rxbattery!") && rows("/txnope", "tx", null).isEmpty();

        // everything the drop-down can send is a command, and so is everything in the list
        for (String near : new String[]{"tx", "rx"}) {
            java.util.ArrayDeque<String> todo = new java.util.ArrayDeque<>(java.util.Collections.singleton("/"));
            int n = 0;
            while (!todo.isEmpty()) {
                String t = todo.pop();
                for (ChatCommands.Row r : ChatCommands.rows(t, near, null)) {
                    assert !r.says.isEmpty() : r.text;
                    if (r.run) {
                        ChatCommands.Cmd c = ChatCommands.parse(r.text, near);
                        if (c.op.equals("s")) { try { ChatCommands.value(c, 20); } catch (IllegalArgumentException e) { throw new AssertionError(r.text + ": " + e.getMessage()); } }
                        n++;
                    } else {
                        String next = r.text.length() > 5 ? r.text + " " : r.text;
                        assert !next.equals(t) : t;
                        todo.push(next);
                    }
                }
            }
            assert n > 60 : n;
            int listed = 0;
            for (String[] c : ChatCommands.all(near)) if (c.length == 3) { ChatCommands.parse(c[2], near); listed++; }
            assert listed == ChatCommands.THINGS.length + ChatCommands.PLAIN.length : listed;
        }

        // values: inside the limits, and power 2 dB up at a time
        assert value("/txpower --up", 4) == 6 && value("/txpower --up", 19) == 20 && value("/txpower --down", 1) == 0 && value("/txpower 0", 20) == 0 && value("/txgain --up", 76) == 76;
        assert value("/rxchannel 2425.5", 0) == 2425500 && value("/rxmode slow", 0) == 1 && value("/rxmode normal", 1) == 0 && value("/txauto on", 0) == 2 && value("/rxdummy off", 30) == 0 && value("/rxdummy 60", 0) == 60;
        for (String s : new String[]{"/txpower 20", "/txpower 7", "/txpower x", "/txgain 90", "/txgain 19", "/txgain 40.5", "/rxchannel 2440", "/rxchannel 9", "/rxmode off", "/txauto slow", "/rxswitch on"})
            assert refused(s, 4) : s;
        assert !ChatCommands.sure("dbm", 4, 6).isEmpty() && ChatCommands.sure("dbm", 6, 4).isEmpty() && ChatCommands.sure("gain", 40, 44).isEmpty() && !ChatCommands.sure("slow", 1, 0).isEmpty() && !ChatCommands.sure("auto", 0, 2).isEmpty();

        // answers, from the board on the cable and from the other one
        JSONObject l = new JSONObject().put("temp_x10", 425).put("dbm", 4).put("gain", 40).put("khz", 2425019).put("slow", true).put("partners", new JSONArray().put(
                new JSONObject().put("session", true).put("reached", true).put("heard_s_ago", 12).put("first_try", 48).put("after_5", 50).put("no_answer", 0).put("xtal_hz", -17400).put("dbm", -74).put("snr_x2", 90)));
        assert ChatCommands.near("temp", l, 60).contains("42.5") && ChatCommands.near("rssi", l, 60).contains("-74 dBm") && ChatCommands.near("mode", l, 60).equals("Slow mode") && ChatCommands.near("all", l, 60).contains("RX gain 40");
        for (ChatCommands.Thing t : ChatCommands.THINGS)
            if (!ChatCommands.rows("/tx" + t.name, "tx", null).isEmpty() && !t.name.matches("stats|restart|scratch")) assert !ChatCommands.near(t.name, l, 60).isEmpty() : t.name;
        assert ChatCommands.plain("firsttry", l).equals("48 of 50 answered first try, 0 not answered") && ChatCommands.plain("offset", l).contains("17.4") && !ChatCommands.plain("lock", l).isEmpty() && ChatCommands.plain("lock", null).contains("doesn't know");
        JSONObject he = new JSONObject().put("what", "health").put("answered", true).put("tries", 1).put("their_temp_c", 41).put("their_up_min", 61).put("their_drops", 0);
        assert ChatCommands.far("temp", he).equals("Chip 41 °C") && ChatCommands.far("drops", he).startsWith("No lock drops") && ChatCommands.far("all", he).contains("Up for");
        assert ChatCommands.far("temp", new JSONObject().put("answered", false).put("result", "no answer")).startsWith("No answer") && ChatCommands.far("temp", new JSONObject().put("error", "Too hot")).equals("Too hot");
        JSONObject lv = new JSONObject().put("what", "levels").put("answered", true).put("answer", "done").put("their_power_dbm", 6).put("their_gain", 40).put("their_levels", "trial");
        assert ChatCommands.farSet("dbm", 6, lv).startsWith("TX power 6 dBm. On trial") && ChatCommands.farSet("auto", 0, lv).startsWith("Automatic is off");
        assert ChatCommands.farSet("auto", 0, lv.put("answer", "refused")).contains("0.1.46") && ChatCommands.farSet("dbm", 9, lv).contains("It has TX power 6") && ChatCommands.farSet("gain", 9, lv.put("their_levels", "automatic")).contains("automatic off first");
        System.out.println("ChatCommandsTest ok");
    }
}
