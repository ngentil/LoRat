package app.lorat;

import android.text.Editable;
import android.text.TextWatcher;
import android.view.View;
import android.widget.EditText;
import android.widget.LinearLayout;

import java.util.Locale;

/** Every chat command with its options, to look up. Made from the same table as the drop-down (ChatCommands), so it can't fall behind. */
final class CommandsPage extends LivePage {
    private final Runnable back;

    CommandsPage(MainActivity a, Runnable back) { super(a); this.back = back; }

    @Override void build() {
        ((android.widget.ScrollView) a.page.getParent()).scrollTo(0, 0);
        a.title("Commands");
        a.text(a.page, "Type these in chat. /tx is always the TX and /rx the RX, whichever one your phone is on. With no option it asks, and /txpower 6 is the same as /txpower --s 6.\n\nTap one to use it.", 14, false).setTextColor(Cine.DIM);
        EditText find = a.edit(a.page, "", "Look for one, like temp");
        LinearLayout list = a.list();
        String near = ChatPage.role(a);
        Runnable fill = () -> {
            String t = find.getText().toString().trim().toLowerCase(Locale.ROOT).replace("/", "");
            list.removeAllViews();
            String head = null;
            boolean any = false;
            for (String[] c : ChatCommands.all(near)) {
                if (c.length == 1) { head = c[0]; continue; }
                if (!(c[0] + " " + c[1]).toLowerCase(Locale.ROOT).replace("/", "").contains(t)) continue;
                if (head != null) { a.text(list, head, 13, true).setPadding(0, 14 * a.dp, 0, 4 * a.dp); head = null; }
                a.row(list, c[0], c[1], v -> new ChatPage(a, c[2]).show());
                any = true;
            }
            if (!any) a.text(list, "Nothing matches that", 14, false);
        };
        find.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int st, int c, int n) {}
            @Override public void onTextChanged(CharSequence s, int st, int b, int c) {}
            @Override public void afterTextChanged(Editable s) { fill.run(); }
        });
        fill.run();
        a.back(back);
    }
}
