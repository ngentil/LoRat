package app.lorat;

import java.io.ByteArrayOutputStream;
import java.security.MessageDigest;
import java.util.Arrays;
import java.util.zip.Deflater;
import java.util.zip.Inflater;

/**
 * The changes between two firmwares, for an update over LoRat: the same format as tools/delta.py, and firmware/src/delta.c puts it together.
 * No Android, so the PC tests check it (pctest/DeltaTest).
 */
final class Delta {
    private Delta() {}
    private static final int K = 8, MOST = 40;
    static final int HEAD = 108;

    static byte[] sha(byte[] b) {
        try { return MessageDigest.getInstance("SHA-256").digest(b); } catch (java.security.NoSuchAlgorithmException e) { throw new IllegalStateException(e); }
    }

    /** A LoRat lorat.bin, and whole: firmware ends with the SHA-256 of the rest of it. */
    static boolean whole(byte[] b) {
        return b != null && b.length > 64 && b.length <= 0x80000 && (b[0] & 255) == 0xE9 && b[23] == 1
                && Arrays.equals(sha(Arrays.copyOf(b, b.length - 32)), Arrays.copyOfRange(b, b.length - 32, b.length));
    }

    private static void vu(ByteArrayOutputStream o, int x) { while (x > 127) { o.write(x & 127 | 128); x >>= 7; } o.write(x); }
    private static void vi(ByteArrayOutputStream o, int x) { vu(o, x >= 0 ? x * 2 : -x * 2 - 1); }
    private static int hash(byte[] b, int i) { int h = 0; for (int k = 0; k < K; k++) h = h * 0x01000193 ^ b[i + k] & 255; return (h ^ h >>> 15) & 0xFFFF; }
    private static boolean eq(byte[] a, int i, byte[] b, int j) { for (int k = 0; k < K; k++) if (a[i + k] != b[j + k]) return false; return true; }

    private static byte[] pack(byte[] b) {
        Deflater d = new Deflater(9, true);
        d.setInput(b); d.finish();
        ByteArrayOutputStream o = new ByteArrayOutputStream();
        byte[] t = new byte[8192];
        while (!d.finished()) o.write(t, 0, d.deflate(t));
        d.end();
        return o.toByteArray();
    }

    static byte[] make(byte[] o, byte[] n) {
        int[] head = new int[65536], next = new int[o.length];
        Arrays.fill(head, -1);
        for (int i = o.length - K; i >= 0; i--) { int h = hash(o, i); next[i] = head[h]; head[h] = i; }      // so each list runs from the front
        ByteArrayOutputStream ctl = new ByteArrayOutputStream(), ext = new ByteArrayOutputStream(), where = new ByteArrayOutputStream(), val = new ByteArrayOutputStream();
        int i = 0, lit = 0, shift = 0, exp = 0, gap = 0;
        while (i < n.length) {
            int best = 0, len = 0, from = 0;
            for (int c = -1, seen = 0, j = -2; seen <= MOST; seen++) {
                if (c < 0) { c = 0; j = i + shift; if (j < 0 || j >= o.length) { j = -2; continue; } }       // first: carry on from the last one
                else {
                    if (i + K > n.length) break;
                    j = c == 0 ? head[hash(n, i)] : next[j];
                    c = 1;
                    while (j >= 0 && !eq(o, j, n, i)) j = next[j];
                    if (j < 0) break;
                }
                int s = 0, b = 0, end = 0;
                for (int k = 0; i + k < n.length && j + k < o.length; ) {
                    s += n[i + k] == o[j + k] ? 1 : -1; k++;
                    if (s > b) { b = s; end = k; } else if (s < b - 24) break;
                }
                if (b > best || b == best && (end > len || end == len && j > from)) { best = b; len = end; from = j; }
            }
            if (best < 12) { i++; continue; }
            vi(ctl, i - lit); vi(ctl, len); vi(ctl, from - exp);
            ext.write(n, lit, i - lit);
            for (int k = 0; k < len; k++) {
                int d = n[i + k] - o[from + k] & 255;
                if (d != 0) { vu(where, gap); val.write(d); gap = 0; } else gap++;
            }
            shift = from - i; exp = from + len; i += len; lit = i;
        }
        vi(ctl, n.length - lit); vi(ctl, 0); vi(ctl, 0);
        ext.write(n, lit, n.length - lit);
        ByteArrayOutputStream out = new ByteArrayOutputStream(), z = new ByteArrayOutputStream();
        byte[][] raw = {ctl.toByteArray(), ext.toByteArray(), where.toByteArray(), val.toByteArray()};
        int[] v = new int[10];
        v[0] = o.length; v[1] = n.length;
        for (int k = 0; k < 4; k++) { byte[] p = pack(raw[k]); v[2 + k] = raw[k].length; v[6 + k] = p.length; z.write(p, 0, p.length); }
        out.write('L'); out.write('R'); out.write('D'); out.write('1');
        for (int x : v) for (int k = 0; k < 32; k += 8) out.write(x >>> k);
        for (byte[] b : new byte[][]{sha(o), sha(n), z.toByteArray()}) out.write(b, 0, b.length);
        return out.toByteArray();
    }

    /** Puts them together again, to be sure before anything is sent. Null when they don't fit. */
    static byte[] apply(byte[] o, byte[] p) {
        try {
            if (!Arrays.equals(sha(o), Arrays.copyOfRange(p, 44, 76))) return null;
            int[] v = new int[10];
            for (int i = 0; i < 40; i++) v[i / 4] |= (p[4 + i] & 255) << i % 4 * 8;
            byte[][] s = new byte[4][];
            for (int k = 0, at = HEAD; k < 4; at += v[6 + k++]) {
                Inflater f = new Inflater(true);
                f.setInput(p, at, v[6 + k]);
                s[k] = new byte[v[2 + k]];
                for (int n = 0, g; n < s[k].length; n += g) if ((g = f.inflate(s[k], n, s[k].length - n)) == 0) return null;
                f.end();
            }
            byte[] out = new byte[v[1]];
            int[] c = {0}, w = {0};
            int at = 0, e = 0, exp = 0, q = 0, gap = s[2].length > 0 ? num(s[2], w) : -1;
            while (at < out.length) {
                int l = sgn(num(s[0], c)), len = sgn(num(s[0], c)), dj = sgn(num(s[0], c));
                System.arraycopy(s[1], e, out, at, l);
                e += l; at += l;
                int j = exp + dj;
                for (int k = 0; k < len; k++) {
                    int d = 0;
                    if (gap == 0) { d = s[3][q++]; gap = w[0] < s[2].length ? num(s[2], w) : -1; } else if (gap > 0) gap--;
                    out[at++] = (byte) (o[j + k] + d);
                }
                if (len > 0) exp = j + len;
            }
            return Arrays.equals(sha(out), Arrays.copyOfRange(p, 76, HEAD)) ? out : null;
        } catch (java.util.zip.DataFormatException | IndexOutOfBoundsException | IllegalArgumentException x) { return null; }
    }
    private static int num(byte[] b, int[] i) { int x = 0, s = 0, c; do { c = b[i[0]++]; x |= (c & 127) << s; s += 7; } while (c < 0); return x; }
    private static int sgn(int x) { return x % 2 == 0 ? x / 2 : -(x + 1) / 2; }
}
