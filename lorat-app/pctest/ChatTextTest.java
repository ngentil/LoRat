package app.lorat;

import org.json.JSONArray;
import org.json.JSONObject;

/** Chat's rules: lengths, the small line above the box, the / commands, what's kept, and that none of it gets into a log. */
public class ChatTextTest {
    public static void main(String[] args) throws Exception {
        String s20 = "12345678901234567890", s60 = s20 + s20 + s20, s140 = s60 + s60 + s20;
        assert ChatText.note(s20, true).isEmpty() && ChatText.note(s60, false).isEmpty();
        assert ChatText.note(s20 + "1", true).startsWith("This message may take longer because it's over 20 characters: about ") : ChatText.note(s20 + "1", true);
        assert ChatText.note(s60 + "1", false).contains("over 60 characters");
        assert ChatText.fits(s140) && !ChatText.fits(s140 + "1") && ChatText.note(s140 + "1", true).equals("Too long: 141 of 140 characters");
        StringBuilder e = new StringBuilder();
        for (int i = 0; i < 71; i++) e.append("\uD83D\uDE00");      // 71 emoji: 71 letters, 284 bytes
        assert ChatText.letters(e.toString()) == 71 && !ChatText.fits(e.toString()) && ChatText.note(e.toString(), true).contains("emoji");
        assert ChatText.note("/te", true).isEmpty();
        // 140 letters: 7 parts in slow mode, which took 143 to 145 s on simulated boards, and 3 in normal, about 30 s
        assert ChatText.seconds(s140, true) > 110 && ChatText.seconds(s140, true) < 160 : ChatText.seconds(s140, true);
        assert ChatText.seconds(s140, false) > 20 && ChatText.seconds(s140, false) < 40 : ChatText.seconds(s140, false);

        assert ChatText.matching("/").size() == ChatText.COMMANDS.length && ChatText.matching("hello").isEmpty() && ChatText.matching("").isEmpty();
        assert ChatText.matching("/my").size() == 14 && ChatText.matching("/T").size() == 2;
        assert ChatText.command("/RSSI ")[2].equals("signal") && ChatText.command("/nope") == null;
        java.util.Set<String> names = new java.util.HashSet<>();
        for (String[] c : ChatText.COMMANDS) assert names.add(c[0]) && c[0].startsWith("/") && !c[1].isEmpty() : c[0];
        JSONObject he = new JSONObject().put("what", "health").put("answered", true).put("tries", 1).put("their_temp_c", 41).put("their_up_min", 61).put("their_drops", 0);
        assert ChatText.answer("/temp", he).equals("Its chip is at 41 °C") && ChatText.answer("/drops", he).startsWith("No lock drops") && ChatText.answer("/health", he).contains("Chip 41");
        assert ChatText.answer("/temp", new JSONObject().put("answered", false).put("result", "no answer")).startsWith("No answer");
        assert ChatText.answer("/ping", new JSONObject().put("error", "Too hot")).equals("Too hot");
        JSONObject l = new JSONObject().put("temp_x10", 425).put("dbm", 4).put("gain", 40).put("khz", 2425019).put("slow", true).put("partners", new JSONArray().put(
                new JSONObject().put("session", true).put("reached", true).put("heard_s_ago", 12).put("first_try", 48).put("after_5", 50).put("no_answer", 0).put("xtal_hz", -17400).put("dbm", -74)));
        for (String[] c : ChatText.COMMANDS) if (c[2].equals("link")) assert !ChatText.mine(c[0], l).isEmpty() : c[0];
        assert ChatText.mine("/firsttry", l).equals("48 of 50 answered first try, 0 not answered") && ChatText.mine("/mytemp", l).contains("42.5");
        assert ChatText.here("/rssi", new JSONObject().put("answered", true), l).contains("-74 dBm") && ChatText.here("/ping", he, l).isEmpty();

        // what's kept: a message on its way is updated in place, and a new one is added once
        JSONArray k = new JSONArray();
        JSONObject r = new JSONObject().put("ok", true).put("boot", 7).put("said", new JSONArray()
                .put(new JSONObject().put("seq", 1).put("state", "sending").put("part", 3).put("parts", 7).put("text", "hi").put("s_ago", 5))
                .put(new JSONObject().put("seq", 2).put("state", "got").put("text", "yo").put("s_ago", 1)));
        assert ChatText.merge(k, r, 100000) && k.length() == 2 && !ChatText.merge(k, r, 101000) && k.length() == 2;
        assert ChatText.percent(k.getJSONObject(0)) == 42 && ChatText.under(k.getJSONObject(0), true).equals("Sending, 42%") && k.getJSONObject(0).optLong("at") == 95000;
        assert ChatText.after(k, 7) == 0 : "asks again for the one on its way";
        r.getJSONArray("said").getJSONObject(0).put("state", "delivered").put("part", 7);
        assert ChatText.merge(k, r, 102000) && ChatText.percent(k.getJSONObject(0)) == 100 && ChatText.after(k, 7) == 2 && ChatText.after(k, 8) == 0;
        r.getJSONArray("said").getJSONObject(0).put("state", "waiting").put("seq", 3);
        ChatText.merge(k, r, 103000);
        ChatText.merge(k, new JSONObject().put("boot", 9).put("said", new JSONArray()), 104000);      // the board restarted and forgot it
        assert k.length() == 3 && k.getJSONObject(2).optString("state").equals("not delivered");
        for (int i = 0; i < 300; i++) k.put(new JSONObject());
        assert ChatText.trim(k).length() == ChatText.KEEP;

        // shown before the board has it, then matched up, never twice. One the board never got is said so
        JSONArray q = new JSONArray().put(ChatText.written("yo", 1000)).put(ChatText.written("yo", 2000));
        assert ChatText.under(q.getJSONObject(0), true).equals("Going to your board") && ChatText.after(q, 7) == 0;
        JSONObject b = new JSONObject().put("boot", 7).put("said", new JSONArray().put(new JSONObject().put("seq", 5).put("state", "waiting").put("text", "yo")));
        assert ChatText.merge(q, b, 3000) && q.length() == 2 && q.getJSONObject(0).optLong("seq") == 5 && !q.getJSONObject(1).has("seq") && !ChatText.merge(q, b, 4000);
        assert !ChatText.lost(q, 5000) && ChatText.lost(q, 63000) && q.getJSONObject(1).optString("state").equals("not delivered") && q.getJSONObject(0).optString("state").equals("waiting");

        // settings: up, down and to a number, inside the limits and 2 dB up at a time
        String[] g = ChatText.command("/gain 44"), pu = ChatText.command("/POWER  up"), ch = ChatText.command("/channel 2425.5");
        assert g[3].equals("gain") && ChatText.value(g, 40) == 44 && ChatText.theirs(g) && !ChatText.theirs(ChatText.command("/mygain 44"));
        assert ChatText.value(pu, 4) == 6 && ChatText.value(pu, 19) == 20 && ChatText.value(ChatText.command("/power down"), 1) == 0 && ChatText.value(ch, 0) == 2425500;
        assert !ChatText.sure(pu, 4, 6).isEmpty() && ChatText.sure(g, 40, 44).isEmpty() && !ChatText.sure(ch, 0, 1).isEmpty();
        for (String[] w : new String[][]{ChatText.command("/power 20"), ChatText.command("/gain 90"), ChatText.command("/gain 40.5"), ChatText.command("/channel 2440"), ChatText.command("/channel 9")}) {
            boolean no = false;
            try { ChatText.value(w, 4); } catch (IllegalArgumentException x) { no = true; }
            assert no : w[0];
        }
        assert ChatText.command("/gain") != null && ChatText.command("/gain N") == null && ChatText.command("/gain x") == null && ChatText.command("/switch on") == null;
        assert ChatText.matching("/gain").size() == 4 && ChatText.matching("/gain 4").size() == 1 && ChatText.matching("/auto").size() == 3;
        for (String[] c0 : ChatText.COMMANDS) assert ChatText.number(c0) || ChatText.command(c0[0]) == c0 : c0[0];
        assert ChatText.answer("/auto off", new JSONObject().put("answered", true).put("answer", "refused").put("their_power_dbm", 4).put("their_gain", 40)).contains("0.1.46");

        // never in a log
        String cmd = Trace.mask("{\"cmd\":\"lorat\",\"do\":\"chat\",\"text\":\"meet at \\\"the shed\\\" at 5\",\"after\":3}");
        assert !cmd.contains("meet") && !cmd.contains("shed") && !cmd.contains("at 5") && cmd.contains("\"after\":3") : cmd;
        String ans = Trace.mask("{\"ok\":true,\"said\":[{\"seq\":1,\"text\":\"secret\",\"state\":\"got\"},{\"seq\":2,\"text\":\"other\"}],\"more\":false}");
        assert !ans.contains("secret") && !ans.contains("other") && ans.contains("\"more\":false") : ans;

        assert ChatText.on(new JSONObject().put("config", new JSONObject().put("job", "chat"))) && !ChatText.on(new JSONObject()) && Job.known(ChatText.JOB) && Job.inputs(ChatText.JOB).length == 0;
        // the home page's big line, and a wiped board's settings
        assert LoRatText.home(null)[0].equals("Asking the board…");
        l.put("radio", true).put("psram", true);
        assert LoRatText.home(l)[0].equals("Locked") && ((String) LoRatText.home(l)[1]).endsWith("96% of messages got through first try") : LoRatText.home(l)[1];
        l.getJSONArray("partners").getJSONObject(0).put("reached", false).put("dropped_s", 9);
        assert LoRatText.home(l)[0].equals("Lock dropped") && LoRatText.home(l.put("radio", false))[2].equals(LoRatText.PROBLEM);
        JSONObject c = LoRatText.restorable(new JSONObject().put("name", "x").put("had_cards", true).put("lorat", new JSONObject().put("dbm", 20).put("switch", true).put("slow", true).put("gain", 40)));
        assert !c.has("had_cards") && !c.getJSONObject("lorat").has("dbm") && !c.getJSONObject("lorat").has("switch") && c.getJSONObject("lorat").optBoolean("slow") && c.getJSONObject("lorat").optInt("gain") == 40;
        System.out.println("ChatTextTest ok");
    }
}
