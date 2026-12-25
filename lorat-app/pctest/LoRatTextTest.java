package app.lorat;

import org.json.JSONObject;

import java.util.ArrayList;
import java.util.List;

/** LoRat's words and checks (LoRatText). */
public class LoRatTextTest {
    public static void main(String[] args) throws Exception {
        assert LoRatText.running(new JSONObject().put("link", "lorat"));
        assert LoRatText.running(new JSONObject().put("fw", "lorat 0.1.7"));
        assert !LoRatText.running(new JSONObject().put("fw", "0.38.0").put("link", "espnow"));
        assert !LoRatText.running(null);
        assert LoRatText.otherFirmware("0.38.0").contains("Ratcomms 0.38.0");
        assert LoRatText.otherFirmware("").contains("other firmware");

        // channel: 2402 to 2449 MHz, kept 1 MHz from 2440
        assert LoRatText.freqWhy(2402000) == null && LoRatText.freqWhy(2449000) == null && LoRatText.freqWhy(2439000) == null && LoRatText.freqWhy(2441000) == null;
        assert LoRatText.freqWhy(2401999) != null && LoRatText.freqWhy(2449001) != null && LoRatText.freqWhy(2440000) != null && LoRatText.freqWhy(2439500) != null;

        // results
        JSONObject no = new JSONObject().put("result", "No answer. It may have worked").put("answered", false).put("tries", 5);
        assert LoRatText.result(no).equals("No answer. It may have worked");
        JSONObject ok = new JSONObject().put("what", "signal").put("answered", true).put("tries", 1).put("rtt_ms", 420).put("answer", "done")
                .put("their_dbm", -71).put("their_snr_x2", 17);
        String s = LoRatText.result(ok);
        assert s.startsWith("Answered first try, 420 ms") && s.contains("-71 dBm") && s.contains("8.5 dB") : s;
        JSONObject st = new JSONObject().put("what", "status").put("answered", true).put("tries", 3).put("rtt_ms", 900).put("answer", "done")
                .put("health", 0).put("battery", 2).put("output_on", false).put("restarted", true);
        s = LoRatText.result(st);
        assert s.contains("after 3 tries") && s.contains("all fine") && s.contains("battery OK") && s.contains("restarted") : s;
        assert LoRatText.result(new JSONObject().put("answered", true).put("tries", 1).put("answer", "refused")).contains("said no");

        JSONObject run = new JSONObject().put("sent", 10).put("first_try", 7).put("after_5", 9).put("no_answer", 1).put("rtt_ms_avg", 500);
        assert LoRatText.run(run).startsWith("10 sent: 7 answered first try, 9 within five tries, 1 no answer") : LoRatText.run(run);
        assert LoRatText.pct(1, 3) == 33 && LoRatText.pct(1, 0) == 0;

        List<double[]> rows = new ArrayList<>();
        rows.add(new double[]{1500, -35.1, 149.1, 1, 1, 1, 0, 6.5});
        assert LoRatText.csv(rows).equals("time_ms,lat,lon,sent,first_try,after_5,no_answer,snr_db\n1500,-35.100000,149.100000,1,1,1,0,6.5\n") : LoRatText.csv(rows);

        JSONObject p = new JSONObject().put("node", "a1b2c3d4").put("session", true).put("heard_s_ago", 75).put("dbm", -60).put("snr_x2", 20)
                .put("their_dbm", -62).put("their_snr_x2", 18).put("first_try", 3).put("after_5", 4).put("no_answer", 1);
        s = LoRatText.partner(p);
        assert s.startsWith("heard 1 min ago") && s.contains("10.0 dB") && s.contains("1 no answer") : s;
        assert LoRatText.partner(new JSONObject().put("heard_s_ago", -1)).startsWith("not heard yet, no session yet");
        s = LoRatText.partner(new JSONObject().put("heard_s_ago", -1).put("search_at", 5).put("search_of", 17));
        assert s.equals("not heard yet, scanning for it: 5 of 17, no session yet") : s;
        s = LoRatText.partner(new JSONObject().put("heard_s_ago", 4).put("session", true).put("reached", false).put("xtal_hz", -21300));
        assert s.startsWith("heard 4 s ago. Locked, waiting for it to lock on to this board. CFO -21.3 kHz") : s;
        s = LoRatText.partner(p.put("reached", true).put("xtal_hz", 1500));
        assert s.startsWith("heard 1 min ago, CFO +1.5 kHz. Here: RSSI") : s;
        s = LoRatText.loudness(new JSONObject().put("listening", true).put("gain", 40).put("above_noise_x10", 193).put("tone_x10", -412).put("noise_x10", -605).put("off_hz", 12817));
        assert s.startsWith("Tone found. SNR 19.3 dB, CFO +12.8 kHz.") : s;
        JSONObject q = new JSONObject().put("on", true).put("doing", "looking").put("s", 5).put("send_hz", 2425000000L).put("listen_hz", 2425000000L).put("wide", true).put("sent", 2).put("sent_ms_ago", 300);
        assert LoRatText.pilot(q).equals("Acquiring: 5 seconds so far. No pilot carrier heard yet.") : LoRatText.pilot(q);
        assert LoRatText.pilotFreqs(q).equals("Sends at    2,425,000.0 kHz\nListens     48 kHz either side of it\nPilots      2 sent") : LoRatText.pilotFreqs(q);
        assert LoRatText.pilotState(q).doing == PilotArt.LOOKING && LoRatText.pilotState(q).sentAgo == 300 && LoRatText.pilotState(q).wide;
        q.put("doing", "found").put("took_ms", 13200).put("wide", false).put("listen_hz", 2425024032L).put("partner_hz", 2425024032L).put("tone_x10", 82);
        assert LoRatText.pilot(q).equals("Locked on in 13 seconds.") : LoRatText.pilot(q);
        assert LoRatText.pilotFreqs(q).contains("Peer at     2,425,024.0 kHz (+24.0)\nSNR         8.2 dB") : LoRatText.pilotFreqs(q);
        assert LoRatText.pilotState(null).doing == PilotArt.OFF && LoRatText.pilot(new JSONObject().put("doing", "off")).equals("Off");
        assert LoRatText.loudness(new JSONObject().put("above_noise_x10", 20)).startsWith("No clear tone");
        assert LoRatText.loudness(new JSONObject().put("listening", false)).startsWith("Listening for a tone now");

        assert LoRatText.partners(new JSONObject().put("partners", new org.json.JSONArray().put(p))).length == 1;
        assert LoRatText.powerUp(4, 6).contains("4 to 6 dBm");
        assert LoRatText.power(4, 0).equals("4 dBm") && LoRatText.power(20, 3).equals("20 dBm + boost 3");
        org.json.JSONArray steps = new org.json.JSONArray();
        for (int n21 = 0; n21 < 25; n21++) steps.put(n21 < 11 ? 100 : 400);
        String found = LoRatText.strongest(new org.json.JSONObject().put("sensor", steps).put("best_dbm", 20).put("best_boost", 1));
        assert found.startsWith("Strongest worth using: 20 dBm + boost 1\nThe sensor reads 4.0 times") && found.contains("20 dBm + boost 10: 400") : found;
        assert LoRatText.strongest(new org.json.JSONObject().put("sensor", new org.json.JSONArray().put(-1))).startsWith("The power sensor didn't") : "no reading";
        // the board's own page
        JSONObject own = new JSONObject().put("heard_s_ago", -1).put("search_at", 1).put("search_of", 17).put("xtal_hz", -16479);
        assert LoRatText.brief(own).equals("Not heard since power-up. It has been before. Scanning, 1 of 17") && !LoRatText.locked(own) : LoRatText.brief(own);
        own.put("heard_s_ago", 12).put("session", true);
        assert LoRatText.brief(own).equals("Heard 12 s ago, not locked yet. Scanning, 1 of 17") && !LoRatText.locked(own) : LoRatText.brief(own);
        own.put("reached", true).put("heard_s_ago", 7300);
        assert LoRatText.brief(own).equals("Locked, heard 2 h ago") && LoRatText.locked(own) : LoRatText.brief(own);
        System.out.println("LoRatText ok");
    }
}
