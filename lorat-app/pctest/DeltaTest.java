package app.lorat;

import java.nio.file.Files;
import java.nio.file.Paths;
import java.util.Arrays;
import java.util.Random;

/** The changes for an update over LoRat: they give the new firmware back exactly, are small, and damaged or wrong ones are refused. */
public class DeltaTest {
    public static void main(String[] a) throws Exception {
        if (a.length == 3) {                                  // old new out: for comparing with tools/delta.py
            byte[] o = Files.readAllBytes(Paths.get(a[0])), n = Files.readAllBytes(Paths.get(a[1]));
            assert Delta.whole(o) && Delta.whole(n);
            long t = System.nanoTime(); byte[] p = Delta.make(o, n);
            assert Arrays.equals(Delta.apply(o, p), n);
            Files.write(Paths.get(a[2]), p);
            System.out.println(p.length + " bytes, " + (System.nanoTime() - t) / 1000000 + " ms");
            return;
        }
        Random r = new Random(7);
        byte[] o = new byte[60000], n = new byte[61000];
        r.nextBytes(o);
        System.arraycopy(o, 0, n, 0, 20000);
        for (int i = 20000; i < 21000; i++) n[i] = (byte) r.nextInt();
        System.arraycopy(o, 20000, n, 21000, 40000);
        for (int i = 0; i < 300; i++) n[r.nextInt(n.length)] += 4;
        byte[] p = Delta.make(o, n);
        assert Arrays.equals(Delta.apply(o, p), n) && p.length < 2500 : p.length;
        assert Delta.apply(n, p) == null : "another version";
        for (int i = 0; i < 200; i++) {
            byte[] bad = p.clone(); bad[Delta.HEAD + r.nextInt(p.length - Delta.HEAD)] ^= 1 << r.nextInt(8);
            byte[] got = Delta.apply(o, bad);
            assert got == null || Arrays.equals(got, n);
        }
        for (int len : new int[]{0, 1, 7, 8, 9, 40}) {        // tiny ones
            byte[] x = Arrays.copyOf(o, len), y = Arrays.copyOf(n, 30);
            assert Arrays.equals(Delta.apply(x, Delta.make(x, y)), y) : len;
        }
        assert !Delta.whole(n) && !Delta.whole(null);
        System.out.println("Delta ok");
    }
}
