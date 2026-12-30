package app.lorat;

import java.util.Arrays;
import java.util.Random;

/** An update over USB: the right parts, in an order the board survives, and the settings and the black box left alone. */
public class EspLoaderTest {
    private static byte[] image(long seed) {
        byte[] f = new byte[0x10000 + 70001];
        new Random(seed).nextBytes(f);
        Arrays.fill(f, 0x9000, 0x10000, (byte) 0xFF);
        return f;
    }
    private static boolean same(byte[] flash, byte[] img, int from, int to) { return Arrays.equals(Arrays.copyOfRange(flash, from, to), Arrays.copyOfRange(img, from, to)); }

    public static void main(String[] a) throws Exception {
        EspLoader.Progress quiet = (s, pc) -> {};
        byte[] old = image(1), img = image(2);
        UsbSerial u = new UsbSerial();
        new Random(3).nextBytes(u.flash);                    // settings and black box: anything
        System.arraycopy(old, 0, u.flash, 0, 0x9000); System.arraycopy(old, 0x10000, u.flash, 0x10000, old.length - 0x10000);
        byte[] before = u.flash.clone();
        new EspLoader(u).update(img, 1 << 24, quiet);
        assert u.wrote.equals(Arrays.asList(0x10000, 0xE000, 0x8000, 0)) : u.wrote;
        assert same(u.flash, img, 0, 0x9000) && same(u.flash, img, 0x10000, img.length) && same(u.flash, img, 0xE000, 0x10000);
        assert same(u.flash, before, 0x9000, 0xE000) : "the settings";
        assert same(u.flash, before, 0x210000, 1 << 24) : "the black box and the second firmware";
        // the next one leaves the table and the startup program alone
        u.wrote.clear();
        byte[] next = img.clone(); next[0x12345] ^= 1;
        new EspLoader(u).update(next, 1 << 24, quiet);
        assert u.wrote.equals(Arrays.asList(0x10000, 0xE000)) : u.wrote;
        assert same(u.flash, next, 0x10000, next.length);
        // the cable comes out after each part: the startup program is always whole, and never newer than the table
        for (int n = 1; n < 4; n++) {
            UsbSerial v = new UsbSerial();
            System.arraycopy(before, 0, v.flash, 0, before.length); v.unplugAfter = n;
            boolean threw = false;
            try { new EspLoader(v).update(img, 1 << 24, quiet); } catch (java.io.IOException e) { threw = true; }
            assert threw && v.wrote.size() == n;
            assert same(v.flash, before, 0, 0x8000) && same(v.flash, n < 3 ? before : img, 0x8000, 0x9000) && same(v.flash, before, 0x9000, 0xE000);
        }
        System.out.println("EspLoader ok");
    }
}
