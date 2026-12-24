package app.lorat;

/**
 * The pilot carrier's picture: a retro-futuristic lighthouse, the tone as a straight green line, and where on the dial everything is.
 * No Android in it: it draws through Pen, so the PC tests can draw it too (pctest/PilotArtTest). Sizes are in dp.
 */
final class PilotArt {
    private PilotArt() {}

    /** What it draws with. Colours are ARGB. */
    interface Pen {
        void line(float x1, float y1, float x2, float y2, float wide, int colour);
        void circle(float x, float y, float r, float wide, int colour);   // wide 0: filled
        void shape(int colour, float... xy);
        void text(String s, float x, float y, float size, int align, int colour);   // align -1 left, 0 middle, 1 right
    }

    static final int OFF = 0, LOOKING = 1, FOLLOWING = 2, HANDSHAKE = 3, FOUND = 4;
    static final float HEIGHT = 300;
    private static final int GREEN = 0x5CFF9D, TEAL = 0x3FC1A8, PALE = 0xD9FFF0, NIGHT = 0x0D1F1E;
    private static final float SPAN = 54;   // kHz each side on the dial

    static final class State {
        int doing;
        double sendHz, listenHz, toneHz, partnerHz;   // 0: not known
        boolean wide;                                 // listening across the whole dial, not at one place
        long sentAgo = 1 << 30, toneAgo = 1 << 30;     // ms
    }

    private static int a(int rgb, float alpha) { return Math.max(0, Math.min(255, Math.round(alpha * 255))) << 24 | rgb; }

    /** A line with a glow. */
    private static void neon(Pen p, float x1, float y1, float x2, float y2, float wide, int rgb, float k) {
        p.line(x1, y1, x2, y2, wide * 7, a(rgb, .07f * k));
        p.line(x1, y1, x2, y2, wide * 3.2f, a(rgb, .18f * k));
        p.line(x1, y1, x2, y2, wide, a(rgb, k));
    }

    private static void beam(Pen p, float x, float y, float tx, float ty, float spread, float k) {
        float dx = tx - x, dy = ty - y, len = (float) Math.hypot(dx, dy);
        if (len < 1) return;
        float nx = -dy / len, ny = dx / len;
        for (int i = 4; i >= 1; i--) {
            float s = spread * i / 4;
            p.shape(a(GREEN, .085f * k), x + nx * 2, y + ny * 2, tx + nx * s, ty + ny * s, tx - nx * s, ty - ny * s, x - nx * 2, y - ny * 2);
        }
        p.line(x, y, tx, ty, 1.2f, a(PALE, .55f * k));
    }

    /** One tower: s is its size, lit how bright its lamp is. (x, y) is the middle of its foot. */
    private static void tower(Pen p, float x, float y, float s, float lit) {
        // swept fins
        for (int side = -1; side <= 1; side += 2) {
            p.shape(a(0x123C38, 1), x + side * 9 * s, y - 42 * s, x + side * 30 * s, y + 4 * s, x + side * 21 * s, y + 4 * s, x + side * 11 * s, y - 14 * s);
            p.line(x + side * 9 * s, y - 42 * s, x + side * 30 * s, y + 4 * s, 1.3f * s, a(TEAL, .9f));
        }
        // the body, lit from one side
        p.shape(a(NIGHT, 1), x - 14 * s, y + 4 * s, x - 7 * s, y - 92 * s, x + 7 * s, y - 92 * s, x + 14 * s, y + 4 * s);
        p.shape(a(0x1C5C54, 1), x - 14 * s, y + 4 * s, x - 7 * s, y - 92 * s, x - 2 * s, y - 92 * s, x - 5 * s, y + 4 * s);
        p.line(x - 14 * s, y + 4 * s, x - 7 * s, y - 92 * s, 1.3f * s, a(TEAL, 1));
        p.line(x + 14 * s, y + 4 * s, x + 7 * s, y - 92 * s, 1.3f * s, a(TEAL, .7f));
        for (int i = 0; i < 3; i++) {                                    // portholes
            float py = y - (26 + 22 * i) * s;
            p.circle(x + 2 * s, py, 3.1f * s, 0, a(GREEN, .25f + .5f * lit));
            p.circle(x + 2 * s, py, 3.1f * s, 1f * s, a(TEAL, 1));
        }
        // the gallery: two flying-saucer rings
        p.shape(a(0x1C5C54, 1), x - 19 * s, y - 95 * s, x - 11 * s, y - 100 * s, x + 11 * s, y - 100 * s, x + 19 * s, y - 95 * s, x + 11 * s, y - 91 * s, x - 11 * s, y - 91 * s);
        p.line(x - 19 * s, y - 95 * s, x + 19 * s, y - 95 * s, 1.4f * s, a(PALE, .8f));
        // the lamp under its glass dome
        float ly = y - 108 * s;
        for (int i = 4; i >= 1; i--) p.circle(x, ly, (6 + 6 * i) * s, 0, a(GREEN, .07f * lit));
        p.circle(x, ly, 9.5f * s, 0, a(0x0A2A24, 1));
        p.circle(x, ly, 9.5f * s, 1.3f * s, a(TEAL, 1));
        p.circle(x, ly, 5 * s, 0, a(lit > .6f ? PALE : GREEN, .3f + .7f * lit));
        // cap, spire and ray-gun rings
        p.shape(a(0x1C5C54, 1), x - 11 * s, y - 115 * s, x, y - 125 * s, x + 11 * s, y - 115 * s);
        p.line(x - 11 * s, y - 115 * s, x + 11 * s, y - 115 * s, 1.3f * s, a(PALE, .8f));
        p.line(x, y - 125 * s, x, y - 152 * s, 1.4f * s, a(TEAL, 1));
        for (int i = 0; i < 3; i++) p.line(x - (8 - 2.4f * i) * s, y - (131 + 6 * i) * s, x + (8 - 2.4f * i) * s, y - (131 + 6 * i) * s, 1.6f * s, a(TEAL, 1));
        p.circle(x, y - 154 * s, 2.6f * s, 0, a(lit > .3f ? GREEN : TEAL, 1));
    }

    static void draw(Pen p, float w, long t, State s) {
        final float sea = 188, tx = w * .27f, lampY = sea + 2 - 108, px = w * .86f, ps = .42f, pLampY = sea - 4 - 108 * ps;
        final boolean on = s.doing != OFF, locked = s.doing >= FOLLOWING;
        // night sky, lighter towards the sea
        for (int i = 0; i < 12; i++) p.shape(a(0x1F8F7C, .012f * i), 0, sea * i / 12, w, sea * i / 12, w, sea * (i + 1) / 12, 0, sea * (i + 1) / 12);
        for (int i = 0; i < 34; i++) {
            float x = (i * 97 % 101) / 101f * w, y = (i * 53 % 89) / 89f * sea * .72f;
            p.circle(x, y, i % 5 == 0 ? 1.1f : .7f, 0, a(PALE, .25f + .25f * (float) Math.sin(t / 900.0 + i * 1.7)));
        }
        // a striped moon coming up
        float mx = w * .60f, mr = 46;
        for (int i = 0; i < 9; i++) {
            float y0 = sea - mr + i * mr / 9, y1 = y0 + mr / 9 * (1 - i * .085f), h0 = sea - y0, h1 = sea - y1;
            float x0 = (float) Math.sqrt(Math.max(0, mr * mr - h0 * h0)), x1 = (float) Math.sqrt(Math.max(0, mr * mr - h1 * h1));
            p.shape(a(TEAL, .34f - .018f * i), mx - x0, y0, mx + x0, y0, mx + x1, y1, mx - x1, y1);
        }
        // the sea, as a grid rolling in
        p.shape(a(0x04100F, 1), 0, sea, w, sea, w, HEIGHT, 0, HEIGHT);
        for (int i = -9; i <= 9; i++) p.line(w / 2 + i * w * .055f, sea, w / 2 + i * w * .19f, 232, .8f, a(TEAL, .22f));
        for (int i = 0; i < 6; i++) {
            float z = (i + (t % 2400) / 2400f) / 6;
            p.line(0, sea + 44 * z * z, w, sea + 44 * z * z, .8f, a(TEAL, .1f + .22f * z));
        }
        neon(p, 0, sea, w, sea, 1, TEAL, .8f);

        float flash = s.sentAgo < 900 ? 1 - s.sentAgo / 900f : 0;
        // the beam: it sweeps while it's looking, and stops on the partner once there's a tone to follow
        if (locked) {
            beam(p, tx, lampY, px, pLampY, 13, 1);
            if (s.doing == FOUND) beam(p, px, pLampY, tx, lampY, 13, .8f);
        } else if (on) {
            double turn = t / 5200.0 * 2 * Math.PI;
            for (int k = 0; k < 2; k++) {
                float c = (float) Math.cos(turn + k * Math.PI), d = (float) Math.sin(turn + k * Math.PI);
                beam(p, tx, lampY, tx + c * w * .8f, lampY - 14 + d * 20, 10 + 18 * Math.abs(c), .55f + .45f * d);
            }
        }
        // rings going out as the carrier is sent
        for (int i = 0; i < 3 && s.sentAgo < 1500; i++) {
            float r = 14 + s.sentAgo / 1500f * 110 - i * 15;
            if (r > 12) p.circle(tx, lampY, r, 1.4f, a(GREEN, .6f * (1 - s.sentAgo / 1500f)));
        }
        tower(p, px, sea - 4, ps, s.doing == FOUND ? 1 : s.doing == HANDSHAKE ? .75f : s.toneAgo < 1500 ? .9f : .08f);
        tower(p, tx, sea + 2, 1, on ? .75f + .25f * flash : .12f);

        // the carrier itself: a steady tone is a straight line
        float ly = 246, x0 = 14, x1 = w - 14;
        float k = on ? .55f + .45f * flash : .14f;
        neon(p, x0, ly, x1, ly, 2, GREEN, k);
        if (on) for (int i = 0; i < 14; i++) {
            float run = (t % 1600) / 1600f, x = x0 + (x1 - x0) * run - i * 4;
            if (x > x0) p.line(x, ly, Math.min(x + 4, x1), ly, 3, a(PALE, k * (1 - i / 14f)));
        }

        // the dial: where on the band it listens, and where it heard something
        float dy = 276, mid = w / 2, half = (x1 - x0) / 2 - 4;
        float per = half / SPAN;
        if (s.wide) p.shape(a(TEAL, .16f), mid - 48 * per, dy - 9, mid + 48 * per, dy - 9, mid + 48 * per, dy, mid - 48 * per, dy);
        else if (on && s.listenHz > 0) {
            float at = clamp(mid + (float) ((s.listenHz - s.sendHz) / 1000) * per, x0 + 5, x1 - 5), r = Math.max(4, 3.4f * per);
            p.shape(a(TEAL, .4f), at - r, dy - 9, at + r, dy - 9, at + r, dy, at - r, dy);
        }
        p.line(x0, dy, x1, dy, 1, a(TEAL, .8f));
        for (int khz = -48; khz <= 48; khz += 8) p.line(mid + khz * per, dy, mid + khz * per, dy + (khz % 24 == 0 ? 6 : 3), 1, a(TEAL, .8f));
        for (int khz = -48; khz <= 48; khz += 24)
            p.text(khz == 0 ? "0 kHz" : (khz > 0 ? "+" : "\u2212") + Math.abs(khz), mid + khz * per, dy + 17, 9.5f, 0, a(0x9FD8CB, 1));
        double hz = s.partnerHz > 0 ? s.partnerHz : s.toneAgo < 4000 ? s.toneHz : 0;
        if (hz > 0) {
            float at = clamp(mid + (float) ((hz - s.sendHz) / 1000) * per, x0 + 2, x1 - 2);
            neon(p, at, dy - 15, at, dy, 2, GREEN, 1);
        }
    }

    private static float clamp(float v, float lo, float hi) { return Math.max(lo, Math.min(hi, v)); }
}
