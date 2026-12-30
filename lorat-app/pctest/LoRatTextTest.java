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
        assert LoRatText.brief(new JSONObject().put("session", false).put("heard_s_ago", 400).put("dropped_s", 390)).endsWith("press its RST button");
        assert !LoRatText.brief(new JSONObject().put("session", false).put("heard_s_ago", 20).put("dropped_s", 390)).contains("RST");
        JSONObject he = new JSONObject().put("what", "health").put("answered", true).put("tries", 1).put("rtt_ms", 5200).put("answer", "done")
                .put("their_temp_c", 56).put("their_up_min", 61).put("their_drops", 1).put("their_clock_jumps", 2);
        s = LoRatText.result(he);
        assert s.contains("Chip 56 °C") && s.contains("1 lock drop,") && s.endsWith("2 clock jumps") : s;
        JSONObject lv = new JSONObject().put("what", "levels").put("answered", true).put("tries", 1).put("rtt_ms", 5200).put("answer", "done")
                .put("their_power_dbm", 10).put("their_boost", 0).put("their_gain", 40).put("their_levels", "trial");
        s = LoRatText.result(lv);
        assert s.contains("TX power 10 dBm, RX gain 40") && s.contains("300 seconds") : s;
        assert LoRatText.result(lv.put("their_levels", "automatic")).endsWith("so it sets its own");
        assert LoRatText.auto(new JSONObject()).isEmpty();
        assert LoRatText.auto(new JSONObject().put("auto", 2).put("now_dbm", 6).put("now_gain", 46)).contains("6 dBm and RX gain 46");
        assert LoRatText.result(lv.put("their_levels", "went back")).endsWith("so it went back");
        assert LoRatText.result(new JSONObject().put("what", "levels").put("answered", true).put("tries", 1).put("answer", "unknown")).endsWith("newer firmware");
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
        String[] gs = LoRatText.gains(41);
        assert gs.length == 57 && gs[0].startsWith("20") && gs[40].equals("60: start here") && gs[21].equals("41 (now)") && gs[56].startsWith("76");
        assert LoRatText.restartSays(true, 0).contains("frequency") && !LoRatText.restartSays(false, 1).contains("phone");
        assert LoRatText.partner(new JSONObject().put("heard_s_ago", 5).put("away_s", -3)).startsWith("restarting in 3 s");
        assert LoRatText.result(new JSONObject().put("what", "restart").put("answered", true).put("answer", "done").put("restarts_in_s", 8)).contains("Restarting in 8 seconds");
        assert LoRatText.result(new JSONObject().put("what", "restart").put("answered", true).put("answer", "refused").put("restarts_in_s", 8)).contains("It said no");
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
        assert LoRatText.brief(own).equals("Locked, last message 2 h ago") && LoRatText.locked(own) : LoRatText.brief(own);
        own.put("lock_took_s", 125);
        assert LoRatText.brief(own).equals("Locked in 2 min 5 s, last message 2 h ago") : LoRatText.brief(own);
        assert LoRatText.rssi(own).isEmpty();
        own.put("dbm", -74);
        assert LoRatText.rssi(own).equals("\nRSSI: -74 dBm here, not known yet there") && LoRatText.askRssi(own, -1) && !LoRatText.askRssi(own, 5000) && LoRatText.askRssi(own, 61000);
        own.put("their_dbm", -86);
        assert LoRatText.rssi(own).equals("\nRSSI: -74 dBm here, -86 dBm there") && !LoRatText.askRssi(own, 61000) && LoRatText.askRssi(own, 301000);
        assert LoRatText.rssi(new JSONObject().put("dbm", -74)).isEmpty() && !LoRatText.askRssi(new JSONObject(), -1);
        assert LoRatText.took(9).equals("9 s") && LoRatText.took(3700).equals("1 h 1 min");
        assert LoRatText.clockJumps(new JSONObject()).isEmpty();
        s = LoRatText.clockJumps(new JSONObject().put("clock_jumps", 2).put("clock_jump_s", 823).put("clock_jump_ms", -2110500));
        assert s.equals("2 times, last back 35 min 10 s, 13 min 43 s after power-up. LoRat put it right") : s;
        // A lock that drops is told once, and once more when it's back
        JSONObject up = new JSONObject().put("session", true).put("reached", true).put("heard_s_ago", 3).put("drops", 0);
        JSONObject down = new JSONObject().put("session", false).put("reached", false).put("heard_s_ago", 40).put("drops", 1).put("dropped_s", 12);
        JSONObject back = new JSONObject().put("session", true).put("reached", true).put("heard_s_ago", 1).put("drops", 1);
        assert LoRatText.lockEvent(null, down) == 0 && LoRatText.lockEvent(up, up) == 0 && LoRatText.lockEvent(up, down) == -1;
        assert LoRatText.lockEvent(down, down) == 0 && LoRatText.lockEvent(down, back) == 1 && LoRatText.lockEvent(back, back) == 0;
        assert LoRatText.lockEvent(up, back) == -1;                 // over between two looks
        assert LoRatText.lockEvent(back, new JSONObject().put("drops", 0)) == 0;   // the board restarted
        assert LoRatText.lockEvent(new JSONObject().put("session", true).put("reached", true), new JSONObject()) == -1;   // older firmware
        assert LoRatText.brief(down).equals("Lock dropped 12 s ago, relocking") : LoRatText.brief(down);
        // Board stats, with the answers a real RX gave (firmware 0.1.38), cut down
        JSONObject sp = new JSONObject("{\"node\":\"a1b2c3d4\",\"session\":true,\"heard_s_ago\":7,\"snr_x2\":56,\"dbm\":-74,\"xtal_hz\":-19683,\"reached\":true,\"first_try\":1,\"after_5\":1,\"no_answer\":0}");
        JSONObject slo = new JSONObject().put("radio", true).put("khz", 2425019).put("dbm", 20).put("boost", 0).put("gain", 76).put("slow", true).put("temp_x10", 549)
                .put("partners", new org.json.JSONArray().put(sp));
        JSONObject sst = new JSONObject("{\"ok\":true,\"uptime_s\":203,\"inputs\":[{\"ch\":2,\"on\":true}],\"outputs\":[{\"ch\":1,\"on\":false,\"would\":true}]}").put("lorat", slo);
        String[] nm = {"TEST TX"};
        s = LoRatText.statsNow(sst, nm);
        assert s.equals("Radio on\nInput 2: ON\nOutput 1: off (would be on, but LoRat isn't allowed to switch outputs)\nTEST TX: Locked, heard 7 s ago") : s;
        JSONObject sts = new JSONObject("{\"ok\":true,\"chip\":{\"core0_busy_pct\":38,\"core1_busy_pct\":28,\"heard_pct\":79,\"runs\":2745,\"run_fails\":1,\"lost_samples\":0},"
                + "\"air\":{\"sent\":9,\"answers_read\":2,\"answers_missed\":7,\"answered\":17,\"acted\":12,\"repeats\":5}}").put("lorat", slo);
        s = LoRatText.statsHealth(sts, 203);
        assert s.startsWith("Up for 3 min\nChip temperature 54.9 °C\nCore 0 and 1 busy: 38%, 28%\nRX duty cycle: 79%\nRadio runs that failed: 1 of 2745") : s;
        assert !s.contains("Clock jumped") : s;
        assert LoRatText.statsHealth(sts, -1).startsWith("Up for not known yet");
        s = LoRatText.statsLink(sts, nm);
        assert s.startsWith("● TEST TX: heard 7 s ago, CFO -19.7 kHz") && s.contains("Answers read 2, not read 7") && s.contains("New messages heard 12, repeats 5") && !s.contains("No peers") : s;
        assert LoRatText.statsRadio(sts).equals("2425.019 MHz, slow mode\nTX power 20 dBm, RX gain 76") : LoRatText.statsRadio(sts);
        slo.put("partners", new org.json.JSONArray());
        assert LoRatText.statsNow(sst, new String[0]).endsWith("No peers set up") && LoRatText.statsLink(sts, new String[0]).startsWith("No peers set up");
        assert LoRatText.statsNow(new JSONObject(), new String[0]).startsWith("The radio isn't running");
        // Full reports
        assert LoRatText.report(new JSONObject("{\"kept\":0,\"old\":true,\"locked\":true}"), 15).equals("It needs newer firmware to send reports");
        assert LoRatText.report(new JSONObject("{\"kept\":0,\"locked\":false}"), 15).equals("No report yet. It isn't locked");
        JSONObject rp = new JSONObject("{\"kept\":3,\"locked\":true,\"asked\":8,\"answered\":7,\"age_s\":70,\"temp_c\":42,\"temp_max\":69,\"temp_min\":40,\"up_min\":811,\"drops\":0,\"clock\":true,"
                + "\"slow\":true,\"power_dbm\":20,\"gain\":40,\"rssi\":-98,\"snr_x2\":120,\"snr_min_x2\":81,\"snr_max_x2\":124,\"offset_hz\":-19680,\"locked_min\":809,\"lock_took_s\":102,\"build\":49,"
                + "\"our_rssi\":-98,\"our_snr_x2\":103}");
        s = LoRatText.report(rp, 15);
        assert s.startsWith("Report from 1 min 10 s ago\n\nChip 42 °C, between 40 and 69 since power-up\nUp for 13 h 31 min") && s.contains("SNR 60.0 dB (40.5 dB to 62.0 dB since")
                && s.contains("CFO -19.7 kHz") && s.contains("second half") && s.endsWith("7 of 8") : s;
        rp.put("first_try", 5).put("after_5", 1).put("no_answer", 0).put("inputs", 5).put("outputs", 0).put("age_s", 2300);
        s = LoRatText.report(rp, 15);
        assert s.startsWith("⚠ Gone quiet") && s.contains("Inputs on: 1, 3. Outputs on: none") && !s.contains("second half") : s;
        assert !LoRatText.reportLate(rp, 0) && !LoRatText.reportLate(rp, 60);
        rp.put("noise_x2", 120).put("noise_low_x2", 118).put("noise_high_x2", 131).put("bursts_pct", 3).put("noise_mins", new JSONObject("{\"a\":[[0,0],[6,40],[1,4]]}").optJSONArray("a"));
        s = LoRatText.report(rp, 15);
        assert s.contains("Bursts 3% of the time, at worst about 40%, 1 min before the report") && s.contains("Background noise there: ") : s;
        s = LoRatText.reportDay(new JSONObject("{\"day\":[[30,40,100,90,0,18990],[15,69,81,103,0,21510],[0,42,120,99,0,19680]]}"));
        assert s.startsWith("3 reports over 30 min 0 s\nChip 40 to 69 °C") && s.endsWith("CFO +19.0 to +21.5 kHz") : s;
        assert LoRatText.reportDay(null).isEmpty();
        System.out.println("LoRatText ok");
    }
}
