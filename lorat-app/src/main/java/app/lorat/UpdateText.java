package app.lorat;

import org.json.JSONObject;

/** The words and sums for an update over LoRat. No Android, so the PC tests check it (pctest/UpdateTextTest). */
final class UpdateText {
    private UpdateText() {}
    static final String ROW = "Update an RX over LoRat";
    static final int PUT = 500;                             // bytes of the changes handed to the TX at a time
    static final String[] BEFORE = {
            "The TX tests the signal first. If it's too weak, nothing is sent",
            "Both boards go to normal mode, which is faster, and back to slow afterwards",
            "Only the changes are sent. You can leave this page or unplug the phone. The TX has to stay on",
            "The RX checks the new firmware before it uses it. If it can't find the TX again within 10 minutes, it goes back to the old one"};

    /** A release's number: 59 for "lorat 0.1.59". 0 when it isn't one. */
    static int build(String fw) { int[] v = Fw.parse(fw); return v == null || v[0] != 0 || v[1] != 1 || fw.contains("-") ? 0 : v[2]; }
    static String url(int build) { return "https://github.com/ngentil/LoRat/releases/download/lorat-fw-b" + build + "/lorat.bin"; }

    static String put(byte[] b, int at) {
        StringBuilder s = new StringBuilder();
        for (int i = at; i < Math.min(b.length, at + PUT); i++) s.append(Character.forDigit(b[i] >> 4 & 15, 16)).append(Character.forDigit(b[i] & 15, 16));
        return s.toString();
    }

    static boolean going(JSONObject r) { String s = r == null ? "none" : r.optString("state", "none"); return !s.equals("none") && !s.equals("done") && !s.equals("failed"); }

    static int percent(JSONObject r) {
        int size = r.optInt("size");
        return r.optString("state").equals("done") ? 100 : size <= 0 ? 0 : (int) Math.min(99, 100L * r.optInt("have") / size);
    }

    /** What's happening now, and how long is left. */
    static String line(JSONObject r) {
        switch (r.optString("state")) {
            case "signal test": return "Testing the signal";
            case "agreeing": return "The signal is good enough. Agreeing on normal mode";
            case "changing mode": return "Both boards are changing mode";
            case "sending":
                if (!r.has("eta_s")) return "Testing normal mode";
                return "Sending, " + percent(r) + "%. About " + LoRatText.took(Math.max(60, r.optInt("eta_s"))) + " left";
            case "putting it together": return "It's all there. The RX is putting it together and checking it";
            case "restarting": return "The RX is restarting on its new firmware";
            case "waiting for it": return "Waiting for the RX to come back";
            case "done": return "Done. The RX is on its new firmware";
            case "failed": return "Not updated. " + r.optString("why", "It didn't work");
            default: return "";
        }
    }

    /** The signal test's result, once there is one. SNR is sent doubled. */
    static String signal(JSONObject r) {
        int c = r.optInt("clear_x2");
        return c <= 0 || c > 250 ? "" : "SNR " + LoRatText.snr(c) + ". It needs at least " + LoRatText.snr(r.optInt("least_x2"));
    }
}
