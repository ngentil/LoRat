package app.lorat;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

/** The link test's words, steps and comparisons, from the kind of answers a board gives. And telling a TX about its RXs. */
public class LinkReportTest {
    static final String TX = "1a2b3c4d", RX = "5e6f7081";

    static JSONObject link(String peer, boolean locked, int hz, int snr2) throws Exception {
        JSONObject p = new JSONObject().put("node", peer).put("session", locked).put("reached", locked).put("heard_s_ago", locked ? 2 : -1).put("dbm", -61).put("snr_x2", snr2);
        if (locked) p.put("xtal_hz", hz); else p.put("search_at", 5).put("search_of", 17);
        return new JSONObject().put("radio", true).put("psram", true).put("set_up", true).put("khz", 2425000).put("dbm", 4).put("gain", 40).put("slow", false).put("temp_x10", 482).put("partners", new JSONArray().put(p));
    }
    static JSONObject ping(int tries) throws Exception {
        return tries == 0 ? new JSONObject().put("answered", false).put("result", "no answer") : new JSONObject().put("answered", true).put("tries", tries).put("rtt_ms", 400 * tries);
    }
    static JSONObject stats(long lost) throws Exception {
        return new JSONObject().put("chip", new JSONObject().put("core0_busy_pct", 55).put("core1_busy_pct", 30).put("rx_duty_pct", 91).put("lost_samples", lost).put("runs", 900).put("run_fails", 1)
                .put("stack0_left", 3000).put("stack1_left", 900)).put("air", new JSONObject().put("too_weak", 43).put("answers_missed", 40));
    }
    static JSONObject run(boolean second, int lockMs, int snr2, int... tries) throws Exception {
        String to = second ? TX : RX;
        JSONObject r = new JSONObject().put("when", "24 Dec 2026, 18:00").put("node", second ? RX : TX).put("name", second ? "Shed RX" : "Pump TX").put("peer", to).put("steps", LinkReport.steps(second))
                .put("info", new JSONObject().put("fw", "lorat 0.1.33")).put("link0", link(to, false, 0, 0)).put("link1", link(to, true, second ? 21300 : -21300, snr2)).put("stats0", stats(100)).put("stats1", stats(130))
                .put("locked", true).put("signal", new JSONObject().put("their_dbm", -63).put("their_snr_x2", 21)).put("ended", "done");
        if (second) r.put("pilot_ms", lockMs).put("pilot_try", true); else r.put("locked_ms", lockMs);
        JSONArray p = new JSONArray();
        for (int t : tries) p.put(ping(t));
        r.put("pings", p);
        JSONArray st = r.getJSONArray("steps");
        for (int i = 0; i < st.length(); i++) st.getJSONObject(i).put("state", LinkReport.OK);
        return r;
    }
    static JSONObject report(long at, String note, JSONObject... runs) throws Exception {
        JSONObject r = LinkReport.fresh(at, "24 Dec 2026, 18:0" + at).put("note", note);
        for (JSONObject x : runs) r.getJSONArray("runs").put(x);
        return r;
    }

    public static void main(String[] args) throws Exception {
        // the steps: a mark for each, and what happens to them when a run stops part way
        JSONObject run = new JSONObject().put("steps", LinkReport.steps(false));
        assert run.getJSONArray("steps").length() == 7 && LinkReport.steps(true).getJSONObject(1).optString("id").equals(LinkReport.PILOT);
        LinkReport.set(run, LinkReport.CHECK, LinkReport.OK, "fine");
        LinkReport.set(run, LinkReport.SCAN, LinkReport.NOW, "12 s");
        LinkReport.close(run, "unplugged");
        JSONArray st = run.getJSONArray("steps");
        assert st.getJSONObject(0).optString("state").equals("ok") && st.getJSONObject(1).optString("state").equals("bad") && st.getJSONObject(1).optString("detail").equals("unplugged")
                && st.getJSONObject(2).optString("state").equals("skip") : st;
        assert LinkReport.headline(run.put("ended", "unplugged")).equals("1 steps passed, 1 failed") : LinkReport.headline(run);
        assert LinkReport.mark("ok").equals("✓") && LinkReport.mark("bad").equals("✗");

        // which board is the second one
        JSONObject r = report(1, "same room", run(false, 76000, 23, 1, 2, 0, 1).put("done_at", 1000));
        assert LinkReport.second(r, RX, 60000) && !LinkReport.second(r, TX, 60000) && !LinkReport.second(r, "ffffffff", 60000) && !LinkReport.second(r, RX, 4000000) && !LinkReport.second(null, RX, 1);
        assert !LinkReport.finished(r);
        r.getJSONArray("runs").put(run(true, 13200, 19, 1, 1, 1, 1));
        assert LinkReport.finished(r) && !LinkReport.second(r, RX, 60000);

        assert LinkReport.cant(null).startsWith("the board didn't") && LinkReport.cant(link(RX, true, 0, 0)).isEmpty() && LinkReport.cant(link(RX, true, 0, 0).put("set_up", false)).contains("peer");
        assert !LinkReport.locked(LinkReport.peer(link(RX, false, 0, 0), RX)) && LinkReport.locked(LinkReport.peer(link(RX, true, 1, 0), RX)) && LinkReport.peer(link(RX, true, 1, 0), "x") == null;

        // the board's own messages come first: that's a wait, not a fault
        assert LinkReport.busy("A message is still going out. Try again in a moment") && !LinkReport.busy("The chip is too hot to send. Let it cool down") && !LinkReport.busy("");
        assert LinkReport.busyS(true) > LinkReport.busyS(false) && LinkReport.relockS(true) > LinkReport.relockS(false);
        // half a lock: it has heard its peer, and that's all
        JSONObject half = link(RX, false, 0, 0);
        half.getJSONArray("partners").getJSONObject(0).put("session", true).put("heard_s_ago", 264);
        JSONObject hp = LinkReport.peer(half, RX), none = LinkReport.peer(link(RX, false, 0, 0), RX);
        assert LinkReport.oneWay(hp) && !LinkReport.oneWay(none) && !LinkReport.oneWay(null) && !LinkReport.oneWay(LinkReport.peer(link(RX, true, 1, 0), RX));
        assert LinkReport.noLock(hp, 15).startsWith("one way only in 15 minutes") && LinkReport.noLock(none, 15).equals("no lock in 15 minutes") && LinkReport.noLock(null, 15).equals("no lock in 15 minutes");
        assert LinkReport.lockWords(new JSONObject().put("peer", RX).put("link0", link(RX, false, 0, 0)).put("link1", half)).startsWith("one way only");
        assert LinkReport.lockWords(new JSONObject().put("peer", RX)).equals("no");

        // the numbers, from both boards
        double[] v = LinkReport.values(r);
        assert v[0] == 76 && Math.abs(v[1] - 13.2) < .01 && v[2] == 87.5 && v[3] == 75 && v[5] == 9.5 && v[6] == -63 && v[7] == -21.3 && v[8] == 60 && v[9] == 91 && v[10] == 48.2 : Arrays.toString(v);
        JSONObject old = report(0, "two rooms", run(false, 120000, 12, 1, 0, 0, 3), run(true, 13000, 12, 1, 0, 1, 2));
        List<String> d = LinkReport.against(r, old);
        assert d.contains("Lock by scan: 76 s, was 120 s. Better") : d;
        assert d.contains("Where: same room, was two rooms") && d.get(d.size() - 1).startsWith("About the same: Lock by pilot") : d;
        assert LinkReport.against(old, r).contains("Lock by scan: 120 s, was 76 s. Worse");
        assert LinkReport.against(r, r).size() == 1 : LinkReport.against(r, r);
        JSONObject slow = report(2, "same room", run(false, 90000, 23, 1));
        slow.getJSONArray("runs").getJSONObject(0).getJSONObject("link0").put("slow", true);
        assert LinkReport.against(slow, r).get(0).startsWith("Careful, the settings differ: slow") : LinkReport.against(slow, r);
        assert LinkReport.against(slow, r).contains("Lock by pilot: not measured, was 13 s");

        String t = LinkReport.text(r, Collections.singletonList(old), "18:00  > {}\n", "0.53");
        if (args.length > 0) System.out.println(t);
        for (String want : new String[]{"Where: same room", "All 7 steps passed. Pings: 3 of 4 answered, 2 first try", "✓ Lock by scan", "by scan, 76 s into the test", "by pilot carrier in 13 s", "CFO               -21.3 kHz", "1 2 - 1",
                "RSSI -61 dBm, SNR 11.5 dB", "RSSI -63 dBm, SNR 10.5 dB", "130, 30 of them in this test", "Answers not read  40 ", "Others too weak   3\n", "AGAINST THE ONE BEFORE", "THE LAST 2", "18:00  > {}"}) assert t.contains(want) : want + "\n" + t;
        assert t.indexOf("IN SHORT") < t.indexOf("BOARD 1") && t.indexOf("BOARD 2") < t.indexOf("AGAINST") && t.indexOf("THE LAST") < t.indexOf("RAW LOG");
        for (String l : LinkReport.table(new ArrayList<>(Arrays.asList(r, old))).split("\n")) assert l.length() == 17 + 28 : l;
        // a run that was cut off still makes a report
        assert LinkReport.text(report(3, "", new JSONObject().put("name", "Pump TX")), new ArrayList<>(), "", "0.53").contains("Only one board has been tested");

        // a TX is set up first, so it has to be told about its RXs
        JSONObject txb = new JSONObject().put("node", TX).put("setup", new JSONObject().put("side", "tx").put("told", new JSONArray()));
        JSONObject rxb = new JSONObject().put("node", RX).put("setup", new JSONObject().put("side", "rx").put("tx", TX));
        JSONObject other = new JSONObject().put("node", "99999999").put("setup", new JSONObject().put("side", "rx").put("tx", "88888888"));
        JSONObject g = new JSONObject().put("boards", new JSONArray().put(txb).put(rxb).put(other));
        assert LoRatText.peersToTell(g, TX, new JSONArray()).toString().equals("[\"" + RX + "\"]") : LoRatText.peersToTell(g, TX, new JSONArray());
        assert LoRatText.peersToTell(g, TX, new JSONArray().put(RX)) == null && LoRatText.peersToTell(g, RX, new JSONArray()) == null && LoRatText.peersToTell(null, TX, null) == null;
        assert LoRatText.peersToTell(g, TX, new JSONArray().put("77777777")).length() == 2 : "the ones it has stay";
        assert LoRatText.txNotTold(g, RX) && !LoRatText.txNotTold(g, TX) && !LoRatText.txNotTold(g, "nobody") && !LoRatText.txNotTold(null, RX);
        txb.getJSONObject("setup").put("told", new JSONArray().put(RX));
        assert !LoRatText.txNotTold(g, RX);
        System.out.println("LinkReport ok");
    }
}
