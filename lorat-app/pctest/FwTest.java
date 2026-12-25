package app.lorat;

/** Firmware version checks: which boards are too old, and which commands aren't sent to them. */
public class FwTest {
    public static void main(String[] args) {
        assert Fw.older("ratcomms 0.21.0", "0.26.0");
        assert !Fw.older("ratcomms 0.26.0", "0.26.0");
        assert !Fw.older("ratcomms 0.27.0", "0.26.0");
        assert Fw.older("ratcomms 0.9.4", "0.10.0") : "numbers, not text";
        assert !Fw.older("", "0.26.0") : "unknown is never called old";
        assert !Fw.older("ratcomms 0.21.0", "none");
        // LoRat: every command came in with its first firmware, so a LoRat board is never "too old" for one
        assert Fw.missing("range", "lorat 0.1.0") == null;
        assert Fw.missing("missing", "lorat 0.1.3") == null;
        assert Fw.missing("info", "lorat 0.1.0") == null : "old commands always go";
        assert Fw.older("lorat 0.1.3", "0.1.12") && !Fw.older("lorat 0.1.12", "0.1.12");
        assert Fw.missing("light", "") == null : "unknown version: send it";
        assert !Fw.atLeast("ratcomms 0.24.9", Fw.RX_LINKTEST);
        assert Fw.atLeast("ratcomms 0.25.0", Fw.RX_LINKTEST);
        // a LoRat board can't read the cable while it sends: 2.8 s looking for its peer in slow mode, 14 s for its longest message
        assert Fw.writeMs("lorat 0.1.33", 2000) > 14000 && Fw.answerMs("lorat 0.1.33", 700) > 2800;
        assert Fw.answerMs("lorat 0.1.33", 8000) == 8000 : "never shorter than asked";
        assert Fw.writeMs("ratcomms 0.38.0", 2000) == 2000 && Fw.answerMs("", 700) == 700 : "others as before";
        assert Fw.writeMs("", 2000) > 2800 : "the first question can land while it's looking for its peer";
        System.out.println("FwTest ok");
    }
}
