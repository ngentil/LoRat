package app.lorat;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * What the start screen and a connected board's page show, and in what order (Ratcomms', agreed 19 Dec 2026). LoRat: USB
 * only, no radio menu, gateway, Bluetooth or sequences; a LoRat page and LoRat's own tools instead.
 * No board: only Connect a board and the two scans. Groups, Backup, Settings, the Feature map and Troubleshooting
 * all live on a connected board's page. No Android here, so it's tested on the PC (ratcomms/pctest).
 */
final class Screens {
    private Screens() {}

    static final String CONNECT = "Connect a board", HELP = "Need help connecting?",
            SCAN_USB = "Scan OTG USB interface", SCAN_BLE = "Scan Bluetooth interface";

    /** Rows on a connected board's page, and in its Board and Troubleshooting menus. */
    static final String GROUP = "group", LINK_TEST = "Link test", OUTPUTS = "Outputs", STATS = "Board stats",
            SECURITY = "Security", TOOLS = "Tools", BOARD = "Board", TROUBLE = "Troubleshooting", GROUPS = "Your groups",
            DISCONNECT = "Disconnect Bluetooth", SWITCH = "Connect to another board", THROUGH = "Connect through this board", RADIO = "Radio",
            UPDATE = "Update firmware", COPY = "Copy this setup", LOAD = "Load a setup", FEATURE_MAP = "Feature map",
            BACKUP = "Backup", SETTINGS = "Settings", LIGHTS = "What the light means", RESTART_THIS = "Restart a board",
            RULES = "Rules", READINGS = "Readings", REWIRE = "Rewire this board",
            SURVEY = "Site survey", RELAYS = "Relay finder", CARDS = "Card reader tester", NFC = "Write an NFC tag", GATEWAY = "Gateway", ADD_GATEWAY = "Add a gateway", DETAILED = "Detailed setup",
            LORAT = "LoRat", RANGE = "Range test", LONG = "Long test", LOUDNESS = "Signal report";

    /** The plain line under Rewire this board (item 39). */
    static String rewireLine(boolean tx) {
        return tx ? "Change what's plugged in and what each button does." : "Change what this board switches on, and from which buttons.";
    }

    /** A board that answered but isn't running Ratcomms. Try again comes first: a set-up board may just be slow to start. */
    static final String UPDATE_STOPPED = "The update stopped part way", UPDATE_AGAIN = "Try the update again, keeping its settings",
            UPDATE_STOPPED_SAYS = "The board's settings are still on it. Try again. If that fails too, unplug it, plug it back in and try once more.",
            UPDATE_FIRST = "If this board had " + Product.NAME + " on it before, try this first. It puts the firmware back and leaves its settings alone.";
    static final String NOT_YET = "This board isn't running " + Product.NAME + " yet", TRY_AGAIN = "Try again", RESTART = "Restart the board",
            INSTALL = "Install " + Product.NAME;

    /** The start screen with nothing connected: the buttons under Connect a board. */
    static List<String> start() { return Arrays.asList(SCAN_USB); }   // LoRat: USB only

    /** A board that's plugged in but not running Ratcomms (or not answering yet). */
    static List<String> notRatcomms(boolean canRestart) {
        List<String> l = new ArrayList<>();
        l.add(TRY_AGAIN);
        if (canRestart) l.add(RESTART);
        l.add(INSTALL);
        return l;
    }

    /**
     * The connected board's page, top to bottom, after its live card and Set up / Rewire this board.
     * inGroup: the phone has it in one of its groups. set: it has a group key. groups: this phone has any groups to list.
     */
    static List<String> board(boolean inGroup, boolean set, boolean outputs, boolean ble, boolean groups) {
        return board(inGroup, set, outputs, ble, groups, false);
    }

    /**
     * readings: the board has real analog inputs (item 47), so Readings gets a row of its own. Link test lives in Tools
     * now (item 45).
     */
    static List<String> board(boolean inGroup, boolean set, boolean outputs, boolean ble, boolean groups, boolean readings) {
        List<String> l = new ArrayList<>();
        if (inGroup && set) l.add(LINK_TEST);   // LoRat: right at the top, as it's what you do next after setting two boards up
        if (inGroup) l.add(GROUP);
        if (outputs) l.add(OUTPUTS);
        l.add(STATS);   // Live status is part of it now
        l.add(LORAT);   // the link itself: ping, signal, power, the loudness test, Let LoRat switch outputs
        l.add(TOOLS);
        l.add(BOARD);
        l.add(TROUBLE);
        // LoRat: no Bluetooth, so no Connect to another board or Disconnect Bluetooth
        if (groups) l.add(GROUPS);
        return l;
    }

    /** The Board menu's rows (Details and Wipe and forget sit around them). usb: connected by cable. */
    static List<String> boardMenu(boolean usb, boolean config, boolean discreet) { return boardMenu(usb, config, discreet, false, false); }

    /**
     * Rules (every job but vehicles, agreed 21 Dec 2026) after Copy this setup. Update firmware shows by USB, and over
     * Bluetooth when the board can update itself that way (item 33). The Board profile picker is gone (item 48).
     */
    static List<String> boardMenu(boolean usb, boolean config, boolean discreet, boolean rules, boolean bleUpdate) {
        List<String> l = new ArrayList<>();
        if (usb) l.add(UPDATE);   // LoRat: over the cable only
        if (config && rules) l.add(RULES);
        if (config) l.add(COPY);
        if (usb) l.add(LOAD);
        l.add(BACKUP);
        l.add(SETTINGS);
        l.add(RESTART_THIS);   // this board or another it can reach now; asks "Are you sure?" first (the owner, 21 Dec 2026)
        return l;
    }

    /** With "Add a gateway" (item 53) after Load a setup: every job but vehicles, on TXs and RXs alike (the row says what to do first). */
    static List<String> boardMenu(boolean usb, boolean config, boolean discreet, boolean rules, boolean bleUpdate, boolean gateway) {
        return boardMenu(usb, config, discreet, rules, bleUpdate);   // LoRat: a LoRat board can't be a gateway
    }

    /** A gateway's own page: nothing to rewire, nothing to switch. Gateway comes first. */
    static List<String> gateway(boolean inGroup, boolean ble, boolean groups) {
        List<String> l = board(inGroup, true, false, ble, groups);
        l.add(0, GATEWAY);
        return l;
    }

    /** The Tools page's rows (item 45: Link test moved here, for a set-up board in one of the phone's groups). */
    static List<String> tools(boolean linkTest, boolean nfc, boolean detailed) {
        List<String> l = new ArrayList<>();
        if (linkTest) { l.add(RANGE); l.add(LONG); }   // LoRat: the link test is on the board's page
        if (nfc) l.add(NFC);
        if (detailed && !Product.VEHICLES) l.add(DETAILED);
        return l;
    }

    /** The Tools row's grey line on the board page. */
    static String toolsLine(boolean linkTest) { return (linkTest ? "Range test, long test, " : "") + "NFC tag"; }

    /** The Troubleshooting menu. */
    static List<String> trouble() { return Arrays.asList(LIGHTS); }

    /** The row that opens the board's own group. */
    static String groupRow(String name) { return "Group: " + name; }
}
