package app.lorat;

import org.json.JSONArray;
import org.json.JSONObject;

import java.nio.charset.StandardCharsets;

/** Chat's rules and words: how long a message can be, and what's kept. The / commands are in ChatCommands. No Android here, so it's tested on the PC. */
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
