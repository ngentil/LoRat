package app.lorat;

/**
 * Which product this app is: LoRat, a copy of the Ratcomms app (ngentil/RATCOMMS at d98e430) with LoRat as its only link.
 * Not shared code: a fix in one has to be made again in the other. No Android here, so the PC tests use it.
 */
final class Product {
    private Product() {}

    static final String NAME = "LoRat";
    /** The only link. Bluetooth, ESP-NOW, LoRa and the cable link aren't in this app. */
    static final boolean LORAT = true;
    /** Vehicle jobs only: no gates, alarms, pumps, access cards or card readers. LoRat isn't for vehicles at all. */
    static final boolean VEHICLES = false;
    /** The first open shows the Permissions page. */
    static final boolean ASK_FIRST = true;
    /** Must differ from Ratcomms', or Android won't install both. The manifest has the same ones. */
    static final String SHARE = "app.lorat.share", TAG_MIME = "application/vnd.lorat.board";
    /** Where the encrypted backup goes: never the same file as Ratcomms'. */
    static final String BACKUP_REPO = "ngentil/APPS", BACKUP_PATH = "data/lorat-backup.json", BACKUP_OLD_PATH = "data/lorat-backup-old.json";
}
