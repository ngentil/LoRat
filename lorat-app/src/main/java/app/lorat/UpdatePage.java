package app.lorat;

import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.ArrayList;
import java.util.List;

/**
 * Updates an RX over LoRat, from the TX on this phone's USB. The phone works out what changed between the RX's firmware and this app's, hands
 * that to the TX, and the TX does the rest by itself. Only a TX can start one.
 */
final class UpdatePage extends LivePage {
    private volatile JSONObject now;                        // the board's last answer
    private volatile String said = "Reading the board…";
    private volatile boolean busy, asked;
    private final List<String> rxs = new ArrayList<>();

    UpdatePage(MainActivity a) { super(a); }

    @Override void build() {
        a.title(UpdateText.ROW);
        LinearLayout c = a.card();
        TextView line = a.text(c, said, 16, true), more = a.text(c, "", 14, false);
        ProgressBar bar = new ProgressBar(a, null, android.R.attr.progressBarStyleHorizontal);
        c.addView(bar);
        LinearLayout w = a.card();
        a.text(w, "What happens", 15, true);
        for (String s : UpdateText.BEFORE) a.text(w, "• " + s, 14, false);
        a.mainButton(a.page, "Update to " + a.bundledVersion(), v -> pick());
        a.button(a.page, "Stop the update", v -> stopIt());
        a.back(() -> new LoRat(a).show());
        work(() -> {
            keep();
            while (running) { if (!busy) read(); sleep(3000); }
        });
        every(500, () -> {
            JSONObject r = now;
            boolean show = r != null && !busy && !UpdateText.line(r).isEmpty();
            line.setText(show ? UpdateText.line(r) : said);
            more.setText(show ? UpdateText.signal(r) : "");
            bar.setVisibility(show && UpdateText.going(r) ? android.view.View.VISIBLE : android.view.View.GONE);
            if (show) bar.setProgress(UpdateText.percent(r));
        });
    }

    private JSONObject ask(JSONObject q) throws Exception {
        JSONObject r = a.node.poll(q, 15000);              // it can be busy with a slow message
        if (r == null) throw new IOException("No answer from the board");
        if (!r.optBoolean("ok")) throw new IOException(r.optString("error", "The board said no"));
        return r;
    }

    private void read() {
        try {
            if (!asked) {
                JSONObject l = ask(new JSONObject().put("cmd", "partners")).optJSONObject("lorat");
                String[] ps = LoRatText.partners(l);
                synchronized (rxs) { rxs.clear(); for (String p : ps) rxs.add(p); }
                asked = true;
            }
            JSONObject r = ask(new JSONObject().put("cmd", "update"));
            if (!r.optBoolean("sending")) { said = "Only a TX can send an update. Plug the phone into the TX"; now = null; return; }
            said = "Ready";
            now = r;
            if (!UpdateText.going(r)) ended(r.optString("state").equals("done"));
        } catch (Exception e) {
            String m = String.valueOf(e.getMessage());
            said = m.contains("unknown") ? "This TX needs newer firmware first. Update it by USB" : m;
            now = null;
        }
    }

    /** Remembers which firmware an RX has now, once its update has ended. */
    private void ended(boolean done) throws Exception {
        synchronized (rxs) {
            for (String n : rxs) {
                JSONObject g = a.store.groupOf(n), b = g == null ? null : Store.boardIn(g, n);
                if (b == null || !b.has("fw_next")) continue;
                if (done) b.put("fw", b.optString("fw_next"));
                b.remove("fw_next");
                a.store.putBoard(g.optString("id"), b);
            }
        }
    }

    private JSONObject board(String n) { JSONObject g = a.store.groupOf(n); return g == null ? null : Store.boardIn(g, n); }

    private String name(String n) { JSONObject b = board(n); return b == null ? n : b.optString("name", n); }

    private void pick() {
        if (LinkCheck.inUse(a)) return;
        if (busy || now == null || UpdateText.going(now)) { a.toastPage(busy || now != null ? "An update is going already" : said); return; }
        final String[] ns;
        synchronized (rxs) { ns = rxs.toArray(new String[0]); }
        if (ns.length == 0) { a.toastPage("This TX has no RX yet"); return; }
        if (ns.length == 1) { from(ns[0]); return; }
        String[] names = new String[ns.length];
        for (int i = 0; i < ns.length; i++) names[i] = name(ns[i]);
        new android.app.AlertDialog.Builder(a).setTitle("Which RX?").setItems(names, (d, w) -> from(ns[w])).show();
    }

    /** Which firmware it has now. The phone remembers it from the last time it was plugged in. If that's wrong the RX says so, and nothing happens. */
    private void from(String n) {
        final int have = UpdateText.build(board(n) == null ? "" : board(n).optString("fw")), ours = UpdateText.build(a.bundledVersion());
        if (ours == 0) { a.toastPage("This app has no released firmware in it"); return; }
        if (have > 0 && have < ours) {
            new android.app.AlertDialog.Builder(a).setTitle("Update " + name(n) + "?").setMessage("From 0.1." + have + " to 0.1." + ours + ".")
                    .setPositiveButton("Update", (d, w) -> go(n, have, ours)).setNeutralButton("It has another version", (d, w) -> which(n, ours)).setNegativeButton("Cancel", null).show();
        } else which(n, ours);
    }

    private void which(String n, int ours) {
        final List<Integer> l = new ArrayList<>();
        for (int b = ours - 1; b >= 60 && l.size() < 12; b--) l.add(b);      // 0.1.60 is the first that can be updated this way
        if (l.isEmpty()) { a.toastPage("There's nothing newer to send. The first version that can be updated this way is 0.1.60"); return; }
        String[] s = new String[l.size()];
        for (int i = 0; i < s.length; i++) s[i] = "0.1." + l.get(i);
        new android.app.AlertDialog.Builder(a).setTitle("Which version does " + name(n) + " have now?").setItems(s, (d, w) -> go(n, l.get(w), ours)).show();
    }

    private void go(String n, int have, int ours) {
        busy = true;
        said = "Getting firmware 0.1." + have;
        new Thread(() -> {
            try {
                byte[] was = old(have), next = ours();
                said = "Working out what changed";
                byte[] p = Delta.make(was, next);
                if (!java.util.Arrays.equals(Delta.apply(was, p), next)) throw new IOException("The changes don't give the new firmware back. Nothing was sent");
                for (int at = 0; at < p.length; at += UpdateText.PUT) {
                    if (!on()) throw new IOException("Stopped before anything was sent");
                    said = "Handing it to the TX, " + 100L * at / p.length + "%";
                    ask(new JSONObject().put("cmd", "update").put("do", "put").put("at", at).put("data", UpdateText.put(p, at)));
                }
                now = ask(new JSONObject().put("cmd", "update").put("do", "start").put("size", p.length).put("node", n));
                JSONObject g = a.store.groupOf(n), b = board(n);
                if (b != null) { b.put("fw_next", "lorat 0.1." + ours); a.store.putBoard(g.optString("id"), b); }
            } catch (Exception e) { said = String.valueOf(e.getMessage()); now = null; sleep(4000); }
            busy = false;
        }).start();
    }

    private void stopIt() {
        if (!UpdateText.going(now)) { a.toastPage("No update is going"); return; }
        a.confirm("Stop the update?", "The RX keeps the firmware it has.", () -> new Thread(() -> {
            try { now = ask(new JSONObject().put("cmd", "update").put("do", "stop")); } catch (Exception e) { said = String.valueOf(e.getMessage()); }
        }).start());
    }

    // ---------- firmware files ----------

    private File file(int build) { File d = new File(a.getFilesDir(), "fw"); d.mkdirs(); return new File(d, "lorat-b" + build + ".bin"); }

    /** This app's own firmware: the whole image from 0x10000 on is lorat.bin. */
    private byte[] ours() throws IOException {
        byte[] f = a.asset(Boards.byId("esp32s3-n16r8").image + ".bin");
        byte[] b = java.util.Arrays.copyOfRange(f, 0x10000, f.length);
        if (!Delta.whole(b)) throw new IOException("This app's firmware is damaged. Install the app again");
        return b;
    }

    /** Kept, so the next app can update from it without the internet. */
    private void keep() {
        int n = UpdateText.build(a.bundledVersion());
        try { if (n > 0 && !file(n).exists()) save(file(n), ours()); } catch (IOException ignored) {}
    }

    private static void save(File f, byte[] b) throws IOException {
        File t = new File(f.getPath() + ".part");
        try (FileOutputStream o = new FileOutputStream(t)) { o.write(b); }
        if (!t.renameTo(f)) throw new IOException("Couldn't keep the file");
    }

    private static byte[] all(InputStream in) throws IOException {
        try (InputStream i = in) {
            ByteArrayOutputStream o = new ByteArrayOutputStream();
            byte[] b = new byte[8192];
            for (int n; (n = i.read(b)) > 0; ) { o.write(b, 0, n); if (o.size() > 0x80000) throw new IOException("That isn't LoRat's firmware"); }
            return o.toByteArray();
        }
    }

    private byte[] old(int build) throws IOException {
        File f = file(build);
        if (f.exists()) { byte[] b = all(new java.io.FileInputStream(f)); if (Delta.whole(b)) return b; }
        HttpURLConnection h;
        int code;
        try {
            h = (HttpURLConnection) new URL(UpdateText.url(build)).openConnection();
            h.setConnectTimeout(15000); h.setReadTimeout(30000);
            code = h.getResponseCode();
        } catch (IOException e) { throw new IOException("The phone needs the internet once, to get the RX's firmware 0.1." + build); }
        if (code != 200) throw new IOException("Firmware 0.1." + build + " isn't on GitHub (" + code + ")");
        byte[] b = all(h.getInputStream());
        if (!Delta.whole(b)) throw new IOException("The firmware was damaged on the way. Try again");
        save(f, b);
        return b;
    }
}
