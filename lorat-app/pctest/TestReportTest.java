package app.lorat;

import org.json.JSONArray;
import org.json.JSONObject;

/** The test report's words, from the kind of answers a board gives. */
public class TestReportTest {
    static JSONObject link(boolean locked, int hz) throws Exception {
        JSONObject p = new JSONObject().put("node", "5e6f7081").put("session", locked).put("reached", locked).put("heard_s_ago", locked ? 2 : -1)
                .put("dbm", -61).put("snr_x2", 23);
        if (locked) p.put("xtal_hz", hz); else p.put("search_at", 5).put("search_of", 17);
        return new JSONObject().put("radio", true).put("psram", true).put("set_up", true).put("khz", 2425000).put("dbm", 4).put("boost", 0).put("gain", 40)
                .put("slow", false).put("temp_x10", 482).put("partners", new JSONArray().put(p));
    }
    static JSONObject ping(int tries) throws Exception {
        return tries == 0 ? new JSONObject().put("answered", false).put("result", "no answer") : new JSONObject().put("answered", true).put("tries", tries).put("rtt_ms", 400 * tries);
    }
    public static void main(String[] args) throws Exception {
        assert TestReport.text(TestReport.fresh(), "0.1").contains("Nothing has been run yet");
        assert TestReport.cant(null).startsWith("The board didn't") && TestReport.cant(link(true, 0)).isEmpty();
        assert TestReport.cant(link(true, 0).put("set_up", false)).contains("peer");
        assert !TestReport.locked(TestReport.peer(link(false, 0), "5e6f7081")) && TestReport.locked(TestReport.peer(link(true, 1), "5e6f7081"));
        assert TestReport.peer(link(true, 1), "nobody") == null;

        JSONObject stats0 = new JSONObject().put("chip", new JSONObject().put("lost_samples", 100));
        JSONObject stats1 = new JSONObject().put("chip", new JSONObject().put("core0_busy_pct", 55).put("core1_busy_pct", 30).put("rx_duty_pct", 91).put("lost_samples", 130)
                .put("runs", 900).put("run_fails", 1).put("stack0_left", 3000).put("stack1_left", 900)).put("air", new JSONObject().put("too_weak", 2));
        JSONObject run = new JSONObject().put("when", "24 Dec 2026, 18:00").put("node", "1a2b3c4d").put("name", "Board one").put("peer", "5e6f7081")
                .put("info", new JSONObject().put("fw", "lorat 0.1.32")).put("link0", link(false, 0)).put("link1", link(true, -21300)).put("stats0", stats0).put("stats1", stats1)
                .put("locked", true).put("locked_ms", 76000).put("ended", "done")
                .put("pings", new JSONArray().put(ping(1)).put(ping(2)).put(ping(0))).put("signal", new JSONObject().put("their_dbm", -63).put("their_snr_x2", 21));
        assert TestReport.headline(run).equals("Locked 76 s into the run, by scan. 2 of 3 pings answered, 1 first try") : TestReport.headline(run);
        JSONObject r = TestReport.fresh().put("note", "same room").put("log", "12:00  > {}\n");
        r.getJSONArray("runs").put(run);
        String t = TestReport.text(r, "0.52");
        if (args.length > 0) System.out.println(t);
        for (String want : new String[]{"Where: same room", "lorat 0.1.32", "2425.0 MHz", "4 dBm (not measured)", "CFO               -21.3 kHz", "1 2 -", "600 ms on average",
                "RSSI -61 dBm, SNR 11.5 dB", "RSSI -63 dBm, SNR 10.5 dB", "130, 30 of them in this run", "91%", "3000 and 900 bytes", "Only one board has been run", "RAW LOG", "12:00  > {}"})
            assert t.contains(want) : want + "\n" + t;
        assert t.indexOf("IN SHORT") < t.indexOf("RUN 1") && t.indexOf("RUN 1") < t.indexOf("RAW LOG");

        JSONObject lost = new JSONObject().put("when", "later").put("node", "5e6f7081").put("name", "Board two").put("peer", "5e6f7081").put("link0", link(false, 0)).put("link1", link(false, 0))
                .put("pings", new JSONArray()).put("ended", "no lock in 10 minutes");
        assert TestReport.headline(lost).equals("Didn't lock. no lock in 10 minutes") : TestReport.headline(lost);
        r.getJSONArray("runs").put(lost);
        t = TestReport.text(r, "0.52");
        assert !t.contains("Only one board") && t.contains("Scan got to       5 of 17") && t.contains("Pings             none sent") : t;
        run.put("pilot", true).put("pilot_ms", 13200);
        assert TestReport.headline(run).startsWith("Locked by pilot carrier in 13 s.");
        // a run that was cut off part way still makes a report
        r.getJSONArray("runs").put(new JSONObject().put("name", "Board one").put("node", "1a2b3c4d"));
        assert TestReport.text(r, "0.52").contains("the page was closed, or the board was unplugged");
        System.out.println("TestReport ok");
    }
}
