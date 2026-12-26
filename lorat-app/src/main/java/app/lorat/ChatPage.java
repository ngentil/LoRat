package app.lorat;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.text.Editable;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import org.json.JSONArray;
import org.json.JSONObject;

import java.util.List;

/**
 * Chat with whoever has the other board. The board does the sending (firmware/src/chat.c), so a message carries on after this page
 * is left. What's been said is kept on this phone, and never goes in a backup or a shared log (Trace masks it).
 */
final class ChatPage extends LivePage {
    private final LoRat l;                         // its tools: /ping, /rssi and the rest
    private final String me;
    private JSONArray kept;                        // guarded by lock
    private volatile boolean changed = true, busy, locked;
    private volatile String peer = "";
    private LinearLayout said;
    private ScrollView scroll;

    ChatPage(MainActivity a) {
        super(a);
        l = new LoRat(a);
        l.owner = this;
        me = a.info.optString("node");
        try { kept = new JSONArray(prefs().getString(me, "[]")); } catch (Exception e) { kept = new JSONArray(); }
    }

    private SharedPreferences prefs() { return a.getSharedPreferences("lorat_chat", Context.MODE_PRIVATE); }

    /** Call with lock held. */
    private void keep() {
        kept = ChatText.trim(kept);
        prefs().edit().putString(me, kept.toString()).apply();
        changed = true;
    }

    private void add(String state, String text) {
        synchronized (lock) {
            try { kept.put(new JSONObject().put("state", state).put("text", text).put("at", System.currentTimeMillis())); } catch (Exception ignored) {}
            keep();
        }
    }

    private boolean slow() { return l.link != null && l.link.optBoolean("slow"); }

    @Override void build() {
        a.title("Chat");
        TextView top = a.text(a.page, "Reading the board…", 14, true);
        top.setPadding(0, 0, 0, 10 * a.dp);

        scroll = new ScrollView(a);
        said = new LinearLayout(a);
        said.setOrientation(LinearLayout.VERTICAL);
        said.setPadding(10 * a.dp, 10 * a.dp, 10 * a.dp, 10 * a.dp);
        scroll.addView(said);
        scroll.setBackground(Cine.box(Cine.CARD, Cine.LINE, 8 * a.dp, Math.max(1, a.dp / 2 + 1)));
        scroll.setOnTouchListener((v, e) -> { v.getParent().requestDisallowInterceptTouchEvent(true); return false; });   // it scrolls inside a page that scrolls
        a.page.addView(scroll, new LinearLayout.LayoutParams(-1, a.getResources().getDisplayMetrics().heightPixels * 42 / 100));

        LinearLayout menu = new LinearLayout(a);
        menu.setOrientation(LinearLayout.VERTICAL);
        menu.setBackground(Cine.box(Cine.CARD, Cine.LINE, 8 * a.dp, Math.max(1, a.dp / 2 + 1)));
        menu.setVisibility(View.GONE);
        LinearLayout.LayoutParams ml = new LinearLayout.LayoutParams(-1, -2);
        ml.setMargins(0, 8 * a.dp, 0, 0);
        a.page.addView(menu, ml);

        TextView note = a.text(a.page, " ", 11, false);
        note.setTextColor(MainActivity.AMBER_TEXT);
        note.setPadding(4 * a.dp, 8 * a.dp, 0, 0);
        LinearLayout row = new LinearLayout(a);
        row.setGravity(Gravity.CENTER_VERTICAL);
        a.page.addView(row, new LinearLayout.LayoutParams(-1, -2));
        EditText box = a.edit(row, "", "Message or /");
        box.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1));
        box.setSingleLine(false);
        box.setMaxLines(4);
        box.setImeOptions(EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        TextView count = a.text(row, "", 11, false);
        count.setTextColor(Cine.DIM);
        count.setPadding(8 * a.dp, 0, 8 * a.dp, 0);
        Button go = a.mainButton(row, "Send", v -> { if (send(box.getText().toString().trim())) box.setText(""); });
        go.setLayoutParams(new LinearLayout.LayoutParams(-2, -2));

        Runnable upd = () -> {
            String t = box.getText().toString();
            String n = ChatText.note(t, slow());
            note.setText(n.isEmpty() ? " " : n);
            count.setText(t.isEmpty() || t.startsWith("/") ? "" : ChatText.letters(t) + "/" + ChatText.MOST);
            List<String[]> m = ChatText.matching(t);
            menu.removeAllViews();
            menu.setVisibility(m.isEmpty() ? View.GONE : View.VISIBLE);
            for (String[] c : m) a.row(menu, c[0], c[1], v -> {
                if (ChatText.number(c)) { box.setText(ChatText.stem(c)); box.setSelection(box.length()); }
                else { box.setText(""); command(c); }
            });
        };
        box.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int st, int c, int n) {}
            @Override public void onTextChanged(CharSequence s, int st, int b, int c) {}
            @Override public void afterTextChanged(Editable s) { upd.run(); }
        });
        TextView foot = a.text(a.page, "Kept on this phone. \"Delivered\" means it reached the other board, not that it's been read.", 11, false);
        foot.setTextColor(Cine.DIM);
        a.back(a::boardPage);

        work(() -> {
            LinkCheck.tellPeers(l);
            for (long n = 0; running; n++) {
                if (n % 3 == 0) {
                    l.readLink();
                    JSONArray ps = l.link == null ? null : l.link.optJSONArray("partners");
                    JSONObject p = ps == null || ps.length() == 0 ? null : ps.optJSONObject(0);
                    locked = p != null && LoRatText.locked(p);
                    peer = p == null ? "" : p.optString("node");
                }
                read();
                sleep(1000);
            }
        });
        every(400, () -> {
            top.setText(l.link == null ? "Reading the board…" : peer.isEmpty() ? "Your board hasn't been told about the other one yet"
                    : locked ? "● Connected to " + who() : "● Looking for " + who() + ". Messages wait until it's found");
            top.setTextColor(locked ? 0xFF7FD08A : MainActivity.AMBER_TEXT);
            if (changed) { changed = false; draw(); }
        });
    }

    private String who() {
        JSONObject g = a.store.groupOf(peer);
        return g == null ? "the other board" : l.name(peer);
    }

    // ================= talking to the board =================

    /** How long a board can take to answer: it can't while it's sending, which is up to 14 seconds in slow mode. */
    private int patience() { return slow() ? 20000 : 6000; }

    /** What's new on the board, and how the ones on their way are going. Off the UI thread. */
    private void read() {
        try {
            long boot, after;
            synchronized (lock) {
                boot = prefs().getLong(me + " boot", 0);
                after = ChatText.after(kept, boot);
            }
            for (int i = 0; i < 20 && running; i++) {              // a few at a time: only so many fit in an answer
                JSONObject r = l.ask(l.cmd("cmd", "lorat", "do", "chat").put("after", after), patience());
                if (r == null || !r.optBoolean("ok")) return;
                if (r.optLong("boot") != boot) {                   // it has restarted, so its counts have too
                    boot = r.optLong("boot");
                    prefs().edit().putLong(me + " boot", boot).apply();
                    if (after != 0) { after = 0; continue; }
                }
                synchronized (lock) { if (ChatText.merge(kept, r, System.currentTimeMillis()) | (!r.optBoolean("more") && ChatText.lost(kept, System.currentTimeMillis()))) keep(); }
                JSONArray s = r.optJSONArray("said");
                if (!r.optBoolean("more") || s == null || s.length() == 0) return;
                after = s.optJSONObject(s.length() - 1).optLong("seq");
            }
        } catch (Exception ignored) {}
    }

    /** True if the box can be emptied. */
    private boolean send(String t) {
        if (t.isEmpty()) return false;
        if (t.startsWith("/")) {
            String[] c = ChatText.command(t);
            if (c == null) { a.toastPage("There's no " + t + ". Type / to see them all"); return false; }
            command(c);
            return true;
        }
        if (!ChatText.fits(t)) { a.toastPage(ChatText.note(t, slow())); return false; }
        if (peer.isEmpty()) { a.toastPage("Your board hasn't been told about the other one yet"); return false; }
        final JSONObject m;
        try { m = ChatText.written(t, System.currentTimeMillis()); } catch (Exception e) { return false; }
        synchronized (lock) { kept.put(m); keep(); }
        go(() -> {
            JSONObject r = l.ask(l.cmd("cmd", "lorat", "do", "chat", "node", peer, "text", t).put("after", Integer.MAX_VALUE), patience());
            if (r != null && r.has("ok") && !r.optBoolean("ok")) {      // it said no. With no answer at all it may still have it: read() finds out
                synchronized (lock) { m.remove("local"); m.put("state", "not delivered"); keep(); }
                String e = LoRat.err(r);
                ui.post(() -> a.toastPage(e.contains("lorat: do is") ? "Update your board's firmware for chat" : e));
            }
        });
        return true;
    }

    private interface Job { void run() throws Exception; }

    private void go(Job j) {
        new Thread(() -> { try { j.run(); } catch (Exception e) { status = String.valueOf(e.getMessage()); } }).start();
    }

    private void command(String[] c) {
        if (c[2].equals("clear")) {
            a.confirm("Clear this chat?", "It goes from this phone and from your board, with anything still waiting to be sent. The other phone keeps its own.", () -> go(() -> {
                l.ask(l.cmd("cmd", "lorat", "do", "chat").put("clear", true).put("after", Integer.MAX_VALUE), patience());
                synchronized (lock) { kept = new JSONArray(); keep(); }
            }));
            return;
        }
        if (LinkCheck.inUse(a)) return;
        if (busy) { a.toastPage("Wait for the last command to finish"); return; }
        if (c[2].equals("restart")) {
            boolean scratch = c[4].equals("1");
            String title = scratch ? "Start from scratch?" : "Restart?";
            a.confirm(title, LoRatText.restartSays(scratch, c[3].equals("both") ? 0 : c[3].equals("peer") ? 1 : 2),
                    () -> { if (scratch) run(c, "restart", "who", c[3], "scratch", "1"); else run(c, "restart", "who", c[3]); });
            return;
        }
        if (c[2].equals("set")) {
            set(c);
            return;
        }
        run(c, c[2]);
    }

    /** One that changes a setting. Up and down need to know what it is now, so the other board is asked first. */
    private void set(String[] c) {
        boolean theirs = ChatText.theirs(c), ask = theirs && !c[3].equals("auto");
        busy = true;
        add("command", c[0]);
        go(() -> {
            try {
                JSONObject r = null;
                if (ask) {
                    r = told("levels");
                    if (!r.has("their_gain")) { add("answer", ChatText.answer(c[0], r)); return; }
                } else l.readLink();
                JSONObject k = l.link == null ? new JSONObject() : l.link;
                int now = c[3].equals("dbm") ? (ask ? r.optInt("their_power_dbm") : k.optInt("dbm")) : c[3].equals("gain") ? (ask ? r.optInt("their_gain") : k.optInt("gain", LoRatText.USUAL_GAIN)) : 0;
                int to = ChatText.value(c, now);
                if (ask && to == now) { add("answer", "It's " + now + " already"); return; }
                String sure = ChatText.sure(c, now, to);
                if (sure.isEmpty()) change(c, theirs, to);
                else ui.post(() -> { if (running) a.confirm(c[0] + "?", sure, () -> {
                    if (busy) { a.toastPage("Wait for the last command to finish"); return; }
                    busy = true;
                    go(() -> { try { change(c, theirs, to); } finally { busy = false; } });
                }); });
            } catch (IllegalArgumentException e) {
                add("answer", e.getMessage());
            } finally { busy = false; }
        });
    }

    private void change(String[] c, boolean theirs, int to) throws Exception {
        if (theirs) { add("answer", ChatText.answer(c[0], told("levels", c[3], String.valueOf(to)))); return; }
        Object v = c[3].equals("slow") || c[3].equals("switch") ? (Object) Boolean.valueOf(to == 1) : Integer.valueOf(to);
        JSONObject r = l.ask(new JSONObject().put("cmd", "set").put("lorat", new JSONObject().put(c[3], v)), patience());
        add("answer", LoRat.err(r).isEmpty() ? ChatText.done(c[3], to) : LoRat.err(r));
        l.readLink();
    }

    /** Asks the other board. If part of a message is on its way, there's a gap after it. */
    private JSONObject told(String what, String... extra) throws Exception {
        if (!peer.isEmpty()) l.aim(peer);
        JSONObject r = l.tool(what, extra);
        for (long until = System.currentTimeMillis() + 90000; running && LoRat.err(r).contains("still going out") && System.currentTimeMillis() < until; ) {
            sleep(400);
            r = l.tool(what, extra);
        }
        return r == null ? new JSONObject().put("error", "No answer from your board") : r;
    }

    private void run(String[] c, String what, String... extra) {
        busy = true;
        add("command", c[0]);
        go(() -> {
            try {
                if (what.equals("link")) { l.readLink(); add("answer", ChatText.mine(c[0], l.link)); return; }
                if (c[0].equals("/myuptime")) {
                    JSONObject st = l.ask(l.cmd("cmd", "status"), patience());
                    add("answer", !LoRat.err(st).isEmpty() ? LoRat.err(st) : "Up for " + LoRatText.took(st.optLong("uptime_s")));
                    return;
                }
                if (what.equals("me")) {
                    JSONObject st = l.ask(l.cmd("cmd", "status"), patience()), s = l.ask(l.cmd("cmd", "stats"), patience());
                    add("answer", !LoRat.err(s).isEmpty() ? LoRat.err(s) : LoRatText.statsHealth(s, st == null ? -1 : st.optLong("uptime_s", -1)));
                    return;
                }
                JSONObject r = told(what, extra);
                l.readLink();
                add("answer", ChatText.answer(c[0], r) + ChatText.here(c[0], r, l.link));
            } finally { busy = false; }
        });
    }

    // ================= drawing =================

    private void draw() {
        JSONArray k;
        synchronized (lock) { try { k = new JSONArray(kept.toString()); } catch (Exception e) { return; } }
        boolean end = said.getChildCount() == 0 || scroll.getScrollY() + scroll.getHeight() >= said.getHeight() - 60 * a.dp;
        said.removeAllViews();
        if (k.length() == 0) a.text(said, "Nothing said yet. Short messages arrive soonest.", 14, false).setTextColor(Cine.DIM);
        for (int i = 0; i < k.length(); i++) bubble(k.optJSONObject(i));
        if (end) scroll.post(() -> scroll.fullScroll(View.FOCUS_DOWN));
    }

    private void bubble(JSONObject m) {
        String state = m.optString("state"), text = m.optString("text");
        boolean mine = !state.equals("got") && !state.equals("answer"), note = state.equals("command") || state.equals("answer");
        LinearLayout r = new LinearLayout(a);
        r.setGravity((mine ? Gravity.END : Gravity.START) | Gravity.CENTER_VERTICAL);
        r.setPadding(mine ? 40 * a.dp : 0, 4 * a.dp, mine ? 0 : 40 * a.dp, 4 * a.dp);
        if (mine && !note && !ChatText.settled(m)) {
            Ring ring = new Ring(a, ChatText.percent(m), a.dp);
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(34 * a.dp, 34 * a.dp);
            lp.rightMargin = 8 * a.dp;
            r.addView(ring, lp);
        }
        LinearLayout b = new LinearLayout(a);
        b.setOrientation(LinearLayout.VERTICAL);
        b.setPadding(12 * a.dp, 7 * a.dp, 12 * a.dp, 7 * a.dp);
        b.setBackground(Cine.box(note ? 0xFF17171A : mine ? 0xFF12332D : 0xFF1E2126, note ? Cine.LINE : 0, 12 * a.dp, note ? Math.max(1, a.dp / 2) : 0));
        TextView t = a.text(b, text, note ? 13 : 15, !note);
        if (note) t.setTypeface(Cine.MONO);
        String u = ChatText.under(m, locked);
        String at = android.text.format.DateFormat.getTimeFormat(a).format(new java.util.Date(m.optLong("at")));
        TextView s = a.text(b, u.isEmpty() ? at : at + " · " + u, 10, false);
        s.setTextColor(state.equals("not delivered") || state.equals("old firmware") ? 0xFFF0A29B : Cine.DIM);
        r.addView(b, new LinearLayout.LayoutParams(-2, -2));
        if (state.equals("not delivered")) b.setOnClickListener(v -> { if (send(text)) { synchronized (lock) { drop(m); } } });
        said.addView(r, new LinearLayout.LayoutParams(-1, -2));
    }

    /** The one being sent again goes. Call with lock held. */
    private void drop(JSONObject m) {
        JSONArray n = new JSONArray();
        boolean gone = false;
        for (int i = 0; i < kept.length(); i++) {
            JSONObject x = kept.optJSONObject(i);
            if (!gone && x.optLong("at") == m.optLong("at") && x.optString("text").equals(m.optString("text")) && x.optString("state").equals("not delivered")) gone = true;
            else n.put(x);
        }
        kept = n;
        keep();
    }

    /** How much has arrived: a ring that fills as the other board confirms each part, with the percentage in it. */
    private static final class Ring extends View {
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final int percent, dp;

        Ring(Context c, int percent, int dp) {
            super(c);
            this.percent = percent;
            this.dp = dp;
            setContentDescription(percent + " percent sent");
        }

        @Override protected void onDraw(Canvas c) {
            float w = 3 * dp, x = getWidth(), y = getHeight();
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(w);
            p.setColor(0xFF3A3A3F);
            c.drawArc(w, w, x - w, y - w, 0, 360, false, p);
            p.setColor(Cine.AMBER);
            c.drawArc(w, w, x - w, y - w, -90, 3.6f * percent, false, p);
            p.setStyle(Paint.Style.FILL);
            p.setTextSize(9 * dp);
            p.setTextAlign(Paint.Align.CENTER);
            p.setColor(Cine.TEXT);
            c.drawText(percent + "%", x / 2, y / 2 + 3 * dp, p);
        }
    }
}
