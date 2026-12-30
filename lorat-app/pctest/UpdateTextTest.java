package app.lorat;

import org.json.JSONObject;

/** The words on the update page. */
public class UpdateTextTest {
    public static void main(String[] a) throws Exception {
        assert UpdateText.build("lorat 0.1.59") == 59 && UpdateText.build("0.1.60") == 60;
        for (String s : new String[]{"", "none", "lorat 0.1.60-lab30", "ratcomms 0.38.0"}) assert UpdateText.build(s) == 0 : s;
        assert UpdateText.url(59).endsWith("/lorat-fw-b59/lorat.bin");
        assert UpdateText.put(new byte[]{0, (byte) 0xff, 0x1a}, 1).equals("ff1a");
        assert UpdateText.put(new byte[1200], 1000).length() == 400 && UpdateText.put(new byte[1200], 0).length() == 1000;
        JSONObject r = new JSONObject("{\"state\":\"sending\",\"size\":2665,\"have\":1300,\"eta_s\":300,\"clear_x2\":127,\"least_x2\":80}");
        assert UpdateText.going(r) && UpdateText.percent(r) == 48;
        assert UpdateText.line(r).startsWith("Sending, 48%. About ") && UpdateText.line(r).endsWith(" left") : UpdateText.line(r);
        assert UpdateText.signal(r).contains(LoRatText.snr(127)) && UpdateText.signal(r).contains(LoRatText.snr(80));
        assert UpdateText.line(new JSONObject("{\"state\":\"sending\"}")).equals("Testing normal mode");
        JSONObject f = new JSONObject("{\"state\":\"failed\",\"why\":\"The signal is too weak for an update\"}");
        assert !UpdateText.going(f) && UpdateText.line(f).equals("Not updated. The signal is too weak for an update");
        assert !UpdateText.going(null) && !UpdateText.going(new JSONObject("{\"state\":\"none\"}")) && UpdateText.percent(new JSONObject("{\"state\":\"done\"}")) == 100;
        for (String s : new String[]{"signal test", "agreeing", "changing mode", "putting it together", "restarting", "waiting for it"})
            assert UpdateText.going(new JSONObject().put("state", s)) && !UpdateText.line(new JSONObject().put("state", s)).isEmpty() : s;
        System.out.println("UpdateText ok");
    }
}
