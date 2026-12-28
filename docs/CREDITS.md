# Credits

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

They showed what the chips can do. Code from two of them is in this repo, with their notices kept:

- **esp32-sdr-trx** (0BSD), from commit e1aebbf: the capture, the on-chip decimator, the radio bring-up, the steered tone and the
  flash boot, in `firmware/sdr`, with its `LICENSE` and `NOTICE`. LoRat's changes are marked in the files. It came from eSpDR (0BSD).
  Its prebuilt ESP-IDF v5.5 bootloader is in `firmware/flash` (ESP-IDF is Apache-2.0).
- **Ratcomms** (AGPL-3.0, same owner as LoRat), from commit d98e430: the Android app in `lorat-app` and the router, rules, missing-partner
  and clock code in `firmware/ratcomms`. Copied, not shared: the two can change apart.
- **ESP-IDF** (Apache-2.0): headers, a few start-up sources, the octal PSRAM driver and the vendor PHY library are used at build time
  from an ESP-IDF v5.5 installation and aren't in this repo.

- **esptool-js** 0.8.0 (Apache-2.0), by Espressif: how the web flasher talks to a board. It isn't in this repo: `tools/webflasher/make.py`
  fetches that exact version, checks it, and publishes it with its licence.

Check any other project's licence before borrowing from it.

- [ESP-SDR](https://github.com/ESPARGOS/esp-sdr): raw receive on ESP32 chips
- [eSpDR](https://github.com/h0m3us3r/eSpDR) and [esp32-sdr-trx](https://github.com/jochenhammes/esp32-sdr-trx) (0BSD): receive and steered-tone transmit on a plain ESP32-S3
- [esp-sdr-zephyr](https://github.com/cyber-murmel/esp-sdr-zephyr): raw transmit on the ESP32-S3
- [lr2021-sdr](https://github.com/SAMS0N1TE/lr2021-sdr) and [lr2021-re](https://github.com/beala/lr2021-re): raw signal in and out of the LR2021
- [SoapyLR20xx](https://github.com/RadioFoundry/SoapyLR20xx): measured limits of the LR2021's raw transmit
- HMAC: Bellare, Canetti and Krawczyk, 1996
