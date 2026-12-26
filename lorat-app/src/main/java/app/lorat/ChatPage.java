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

    private String typed = "", near;               // what to start the box with, and which board is on the cable: tx or rx
    private final java.util.Map<String, Integer> known = new java.util.concurrent.ConcurrentHashMap<>();   // "rxdbm": the last power or gain seen, for the drop-down
    private volatile Object[] undo;                // {board, thing, what it was}

    ChatPage(MainActivity a) { this(a, ""); }
    ChatPage(MainActivity a, String typed) {
        super(a);
        this.typed = typed;
        near = role(a);
        l = new LoRat(a);
        l.owner = this;
        me = a.info.optString("node");
        try { kept = new JSONArray(prefs().getString(me, "[]")); } catch (Exception e) { kept = new JSONArray(); }
    }

    static String role(MainActivity a) {
        JSONObject c = a.info == null ? null : a.info.optJSONObject("config");
        return c != null && c.optString("role").equalsIgnoreCase("RX") ? "rx" : "tx";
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
            String b = t.startsWith("/rx") ? "rx" : "tx";
            List<ChatCommands.Row> m = ChatCommands.rows(t, near, known.get(b + (t.contains("gain") ? "gain" : "dbm")));
            menu.removeAllViews();
            menu.setVisibility(m.isEmpty() ? View.GONE : View.VISIBLE);
            for (ChatCommands.Row c : m) a.row(menu, c.text, c.says, v -> {
                if (c.run) { if (send(c.text)) box.setText(""); return; }
                boolean whole = c.text.length() > 5;                     // "/tx" goes on to a name, "/txpower" to its options
                box.setText(whole ? c.text + " " : c.text);
                box.setSelection(box.length());
            });
        };
        box.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int st, int c, int n) {}
            @Override public void onTextChanged(CharSequence s, int st, int b, int c) {}
            @Override public void afterTextChanged(Editable s) { upd.run(); }
        });
        if (!typed.isEmpty()) {
            box.setText(typed.matches("/(tx|rx).+") ? typed + " " : typed);
            box.setSelection(box.length());
            typed = "";
        }
        a.button(a.page, "All commands", v -> commands());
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
            try { return command(ChatCommands.parse(t, near)); }
            catch (IllegalArgumentException e) { a.toastPage(e.getMessage()); return false; }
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

    private void commands() { new CommandsPage(a, () -> new ChatPage(a).show()).show(); }

    /** Runs one. True if the box can be emptied. */
    private boolean command(ChatCommands.Cmd c) {
        if (c.name.equals("help")) { commands(); return true; }
        if (c.name.equals("clear")) {
            a.confirm("Clear this chat?", "It goes from this phone and from your board, with anything still waiting to be sent. The other phone keeps its own.", () -> go(() -> {
                l.ask(l.cmd("cmd", "lorat", "do", "chat").put("clear", true).put("after", Integer.MAX_VALUE), patience());
                synchronized (lock) { kept = new JSONArray(); keep(); }
            }));
            return true;
        }
        if (LinkCheck.inUse(a)) return false;
        if (busy) { a.toastPage("Wait for the last command to finish"); return false; }
        if (c.name.equals("restart") || c.name.equals("scratch")) {
            boolean scratch = c.name.equals("scratch");
            int who = c.board.equals("both") ? 0 : c.board.equals(near) ? 2 : 1;
            String w = new String[]{"both", "peer", "me"}[who];
            a.confirm(c.shown() + "?", LoRatText.restartSays(scratch, who), () -> job(c.shown(), () -> {
                JSONObject r = scratch ? told("restart", "who", w, "scratch", "1") : told("restart", "who", w);
                add("answer", LoRatText.result(r) + (LoRat.err(r).isEmpty() ? "" : ": " + LoRat.err(r)));
            }));
            return true;
        }
        if (c.name.equals("undo")) {
            Object[] u = undo;
            if (u == null) { a.toastPage("Nothing to put back"); return false; }
            ChatCommands.Cmd b = new ChatCommands.Cmd();
            b.board = (String) u[0]; b.thing = (ChatCommands.Thing) u[1]; b.name = b.thing.name; b.op = "s";
            job("/undo", () -> set(b, (Integer) u[2]));
            return true;
        }
        if (c.thing != null && !c.op.equals("q")) job(c.shown(), () -> set(c, null));
        else job(c.shown(), () -> ask(c));
        return true;
    }

    /** One command at a time, off the screen's thread. */
    private void job(String shown, Job j) {
        if (busy) { a.toastPage("Wait for the last command to finish"); return; }
        busy = true;
        add("command", shown);
        go(() -> {
            try { j.run(); }
            catch (IllegalArgumentException e) { add("answer", e.getMessage()); }
            finally { busy = false; }
        });
    }

    private void ask(ChatCommands.Cmd c) throws Exception {
        if (c.name.equals("ping")) { add("answer", LoRatText.result(told("ping"))); return; }
        if (c.thing == null) { l.readLink(); add("answer", ChatCommands.plain(c.name, l.link)); return; }
        for (String b : c.board.equals("both") ? new String[]{"tx", "rx"} : new String[]{c.board}) {
            if (!running) return;
            String name = b.toUpperCase(java.util.Locale.ROOT) + ": ";
            if (b.equals(near)) {
                JSONObject st = l.ask(l.cmd("cmd", "status"), patience());
                if (!LoRat.err(st).isEmpty()) { add("answer", name + LoRat.err(st)); continue; }
                if (c.name.equals("stats")) {
                    JSONObject s = l.ask(l.cmd("cmd", "stats"), patience());
                    add("answer", name + (!LoRat.err(s).isEmpty() ? LoRat.err(s) : LoRatText.statsHealth(s, st.optLong("uptime_s", -1))));
                    continue;
                }
                l.readLink();
                if (l.link != null) { known.put(b + "dbm", l.link.optInt("dbm")); known.put(b + "gain", ChatCommands.now("gain", l.link)); }
                add("answer", name + ChatCommands.near(c.name, l.link, st.optLong("uptime_s")));
                continue;
            }
            StringBuilder s = new StringBuilder();
            for (String w : ChatCommands.asks(c.name)) {
                JSONObject r = told(w);
                seen(b, r);
                s.append(s.length() > 0 ? "\n" : "").append(ChatCommands.far(c.name, r));
                if (!r.optBoolean("answered")) break;                 // no answer to one: don't wait for the rest
            }
            add("answer", name + s);
        }
    }
    private void seen(String b, JSONObject r) {
        if (r != null && r.has("their_gain")) { known.put(b + "dbm", r.optInt("their_power_dbm")); known.put(b + "gain", r.optInt("their_gain")); }
    }

    /** Changes a setting. What it is now is read first: up and down need it, and so does /undo. to: exactly this, for /undo. */
    private void set(ChatCommands.Cmd c, Integer to) throws Exception {
        String key = c.thing.key, name = c.board.toUpperCase(java.util.Locale.ROOT) + ": ";
        boolean far = !c.board.equals(near);
        int now;
        if (far) {
            JSONObject r = told("levels");
            seen(c.board, r);
            if (!r.has("their_gain")) { add("answer", name + ChatCommands.far(c.name, r)); return; }
            now = key.equals("dbm") ? r.optInt("their_power_dbm") : key.equals("gain") ? r.optInt("their_gain") : r.optString("their_levels").equals("automatic") ? 2 : 0;
        } else {
            l.readLink();
            if (l.link == null) { add("answer", name + "No answer over USB"); return; }
            now = ChatCommands.now(key, l.link);
        }
        int want = to != null ? to : ChatCommands.value(c, now);
        if (want == now) { add("answer", name + ChatCommands.words(key, now) + " already"); return; }
        String sure = ChatCommands.sure(key, now, want);
        if (sure.isEmpty()) { change(c, far, now, want); return; }
        ui.post(() -> { if (running) a.confirm(name + ChatCommands.words(key, want) + "?", sure, () -> {
            if (busy) { a.toastPage("Wait for the last command to finish"); return; }
            busy = true;
            go(() -> { try { change(c, far, now, want); } finally { busy = false; } });
        }); });
    }

    private void change(ChatCommands.Cmd c, boolean far, int was, int to) throws Exception {
        String key = c.thing.key, name = c.board.toUpperCase(java.util.Locale.ROOT) + ": ";
        if (far) {
            JSONObject r = told("levels", key, String.valueOf(to));
            if (r.optBoolean("answered") && r.optString("answer").equals("done")) { undo = new Object[]{c.board, c.thing, was}; seen(c.board, r); }
            add("answer", name + ChatCommands.farSet(key, to, r));
            return;
        }
        Object v = key.equals("slow") || key.equals("switch") ? (Object) Boolean.valueOf(to == 1) : Integer.valueOf(to);
        JSONObject r = l.ask(new JSONObject().put("cmd", "set").put("lorat", new JSONObject().put(key, v)), patience());
        if (LoRat.err(r).isEmpty()) {
            if (!key.equals("switch")) undo = new Object[]{c.board, c.thing, was};      // turning outputs on needs its own page
            if (c.thing.steps()) known.put(c.board + key, to);
        }
        add("answer", name + (LoRat.err(r).isEmpty() ? ChatCommands.words(key, to) : LoRat.err(r)));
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
