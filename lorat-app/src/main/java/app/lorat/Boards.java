package app.lorat;

/** Boards we have firmware for. Ids match the firmware builds (RC_BOARD / release file names). */
class Boards {
    /** Discreet mode: never show what hardware is inside (set from Settings). */
    static volatile boolean discreet = true;

    static class Board {
        final String id, name, image, ledType;
        final int flashSize, ledPin;
        boolean ledLow;          // status LED lights when the pin is LOW
        boolean gateway;         // a network port and no inputs or outputs: only ever a gateway (item 53)
        final int[] pins;        // pins offered for inputs and outputs
        final int[] suggestIn;   // first guess for push-button inputs
        final int[] suggestOut;  // first guess for relay outputs

        Board(String id, String name, String image, int flashMb, String ledType, int ledPin,
              int[] pins, int[] suggestIn, int[] suggestOut) {
            this.id = id; this.name = name; this.image = image; this.flashSize = flashMb * 1024 * 1024;
            this.ledType = ledType; this.ledPin = ledPin; this.pins = pins;
            this.suggestIn = suggestIn; this.suggestOut = suggestOut;
        }

        private final java.util.Map<Integer, String> labels = new java.util.HashMap<>();
        private String alias = Product.NAME + " module";

        Board ledLow() { ledLow = true; return this; }

        Board gateway() { gateway = true; return this; }

        /** Name shown in Discreet mode (no maker or chip). */
        Board alias(String a) { alias = a; return this; }

        /** Name for the screen: the Ratcomms name in Discreet mode, the real board otherwise. */
        String shown() { return discreet ? alias : name; }

        /** Names printed on the board for expander or special pins (e.g. "Relay 3"). */
        Board label(int pin, String name) { labels.put(pin, name); return this; }

        /** Labels a run of expander pins: first pin, count, prefix ("Relay" → Relay 1, Relay 2 …). */
        Board labels(int first, int count, String prefix, int startNo) {
            for (int i = 0; i < count; i++) labels.put(first + i, prefix + " " + (startNo + i));
            return this;
        }

        /** How the pin is shown: its board label, else "GPIO n". */
        String label(int pin) {
            String l = labels.get(pin);
            return l != null ? l : (discreet ? "Pin " : "GPIO ") + pin;
        }

        /** What else a pin can do, for the pin list (ESP32-S3: ADC on GPIO 1-20, touch on 1-14). */
        String extras(int pin) {
            StringBuilder s = new StringBuilder();
            if (pin >= 100 || discreet) return "";
            if (pin >= 1 && pin <= 20) s.append("analog");
            if (pin >= 1 && pin <= 14) s.append(s.length() > 0 ? ", " : "").append("touch");
            return s.toString();
        }
    }

    /** LoRat: only the ESP32-S3 N16R8. It needs the 8 MB of PSRAM for its patterns, and plain S3s only: no other radio chip. */
    static final Board[] ALL = {
        new Board("esp32s3-n16r8", "ESP32-S3 DevKitC (N16R8)", "fw/lorat-esp32s3-n16r8", 16, "rgb", 48,
                new int[]{4, 5, 6, 7, 15, 16, 17, 18, 8, 9, 10, 11, 12, 13, 14, 1, 2, 21, 38, 39, 40, 41, 42, 47},
                new int[]{4, 5, 6, 7}, new int[]{15, 16, 17, 18}).alias(Product.NAME + " Core"),
    };

    private static int[] range(int first, int n) {
        int[] r = new int[n];
        for (int i = 0; i < n; i++) r[i] = first + i;
        return r;
    }

    private static int[] concat(int[]... parts) {
        int n = 0;
        for (int[] p : parts) n += p.length;
        int[] r = new int[n];
        int k = 0;
        for (int[] p : parts) for (int v : p) r[k++] = v;
        return r;
    }

    static Board byId(String id) {
        if (id == null) return null;
        for (Board b : ALL) if (b.id.equals(id)) return b;
        return null;
    }

    /** Best guess from the USB chip: Heltec V3 boards use a CP2102. */
    static Board guess(UsbSerial s) {
        return ALL[0];   // LoRat: the N16R8 is the only board
    }
}
