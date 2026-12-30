package app.lorat;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.List;
import java.util.zip.Inflater;

/** Stands in for the USB port: an S3's own installer with 16 MB of flash behind it, for EspLoaderTest. */
class UsbSerial {
    final byte[] flash = new byte[1 << 24];
    final List<Integer> wrote = new ArrayList<>();   // where each write began, in order
    int unplugAfter = -1;                            // the cable comes out after this many writes
    private byte[] out = new byte[0];
    private int at, size;
    private ByteArrayOutputStream z;

    boolean nativeUsb() { return true; }
    void setBaud(int b) {}
    void setLines(boolean dtr, boolean rts) {}
    int read(byte[] to, int ms) {
        int n = Math.min(to.length, out.length);
        System.arraycopy(out, 0, to, 0, n);
        out = java.util.Arrays.copyOfRange(out, n, out.length);
        return n;
    }
    private static int u32(byte[] b, int i) { return (b[i] & 255) | (b[i + 1] & 255) << 8 | (b[i + 2] & 255) << 16 | (b[i + 3] & 255) << 24; }
    void write(byte[] b, int n) throws IOException {
        ByteArrayOutputStream p = new ByteArrayOutputStream();
        for (int i = 1; i < n - 1; i++) if (b[i] == (byte) 0xDB) p.write(b[++i] == (byte) 0xDC ? 0xC0 : 0xDB); else p.write(b[i]);
        byte[] q = p.toByteArray();
        if (q.length < 8) return;
        byte[] body = {};
        try {
            switch (q[1]) {
                case 0x10:
                    if (wrote.size() == unplugAfter) throw new IOException("unplugged");
                    size = u32(q, 8); at = u32(q, 20); z = new ByteArrayOutputStream(); wrote.add(at);
                    java.util.Arrays.fill(flash, at, at + (size + 4095) / 4096 * 4096, (byte) 0xFF);
                    break;
                case 0x11: z.write(q, 24, q.length - 24); break;
                case 0x13:
                    if (z != null) { Inflater f = new Inflater(); f.setInput(z.toByteArray()); f.inflate(flash, at, size); z = null; }
                    MessageDigest m = MessageDigest.getInstance("MD5"); m.update(flash, u32(q, 8), u32(q, 12));
                    body = EspLoader.hex(m.digest(), 0, 16).getBytes("US-ASCII");
                    break;
                default:
            }
        } catch (IOException e) { throw e; } catch (Exception e) { throw new IOException(e); }
        ByteArrayOutputStream r = new ByteArrayOutputStream();
        r.write(0xC0);
        byte[] a = new byte[8 + body.length + 4];
        a[0] = 1; a[1] = q[1]; a[2] = (byte) (body.length + 4);
        System.arraycopy(body, 0, a, 8, body.length);
        for (byte x : a) if (x == (byte) 0xC0) { r.write(0xDB); r.write(0xDC); } else if (x == (byte) 0xDB) { r.write(0xDB); r.write(0xDD); } else r.write(x);
        r.write(0xC0);
        byte[] w = new byte[out.length + r.size()];
        System.arraycopy(out, 0, w, 0, out.length); System.arraycopy(r.toByteArray(), 0, w, out.length, r.size());
        out = w;
    }
}
