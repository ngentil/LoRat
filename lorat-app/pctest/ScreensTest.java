package app.lorat;

import java.util.Arrays;
import java.util.List;

/** The start screen and the connected board's page: Ratcomms' (agreed 19 Dec 2026), with LoRat as the only link. */
public class ScreensTest {
    public static void main(String[] args) {
        // Nothing connected: only the USB scan. LoRat takes the whole radio, so there's no Bluetooth.
        assert Screens.start().equals(Arrays.asList("Scan OTG USB interface")) : Screens.start();
        assert Screens.CONNECT.equals("Connect a board");
        for (String r : Screens.start())
            assert !r.equals(Screens.GROUPS) && !r.equals(Screens.BACKUP) && !r.equals(Screens.SETTINGS) && !r.equals(Screens.TROUBLE) : r;

        // Plugged in but not running LoRat: try again first, never install first.
        assert Screens.notRatcomms(true).equals(Arrays.asList("Try again", "Restart the board", "Install LoRat"));
        assert Screens.notRatcomms(false).equals(Arrays.asList("Try again", "Install LoRat"));

        // A set-up board in a group, with outputs and other groups on the phone: the LoRat page, and no radio menu,
        // security sequences or Bluetooth rows.
        List<String> b = Screens.board(true, true, true, false, true);
        assert b.equals(Arrays.asList("Link test", Screens.GROUP, "Outputs", "Board stats", "LoRat", "Tools", "Board", "Troubleshooting", "Your groups")) : b;
        for (String gone : new String[]{"Radio", "Security", "Disconnect Bluetooth", "Connect to another board", "Readings"})
            assert !b.contains(gone) : gone + " can't work over LoRat";
        // asking for Bluetooth rows changes nothing: there's no Bluetooth
        assert Screens.board(true, true, false, true, true).equals(Arrays.asList("Link test", Screens.GROUP, "Board stats", "LoRat", "Tools", "Board", "Troubleshooting", "Your groups"));

        // A blank board: stats, the LoRat page (it says what's missing), tools, board and troubleshooting.
        b = Screens.board(false, false, false, false, false);
        assert b.equals(Arrays.asList("Board stats", "LoRat", "Tools", "Board", "Troubleshooting")) : b;

        // Board menu: update over the cable only, no feature map, no gateway.
        List<String> m = Screens.boardMenu(true, true, false);
        assert m.equals(Arrays.asList("Update firmware", "Copy this setup", "Load a setup", "Backup", "Settings", "Restart a board")) : m;
        m = Screens.boardMenu(false, true, true, false, true, true);
        assert m.equals(Arrays.asList("Copy this setup", "Backup", "Settings", "Restart a board")) : "no USB: " + m;

        // Tools: LoRat's link test, range test and long test for a set-up board. No site
        // survey, relay finder or card reader tester.
        assert Screens.tools(true, true, false).equals(Arrays.asList("Range test", "Long test", "Write an NFC tag"))
                : Screens.tools(true, true, false);
        assert !Screens.tools(false, false, false).contains("Range test") && !Screens.board(false, false, false, false, false).contains("Link test");
        assert Screens.toolsLine(true).startsWith("Range test") && !Screens.toolsLine(false).contains("Range test");
        assert Screens.REWIRE.equals("Rewire this board") && !Screens.rewireLine(true).equals(Screens.rewireLine(false));

        assert Screens.trouble().equals(Arrays.asList("What the light means"));
        assert Screens.groupRow("Front gate").equals("Group: Front gate");
        System.out.println("ScreensTest ok");
    }
}
