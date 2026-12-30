# Glossary

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

One word for each thing. New things get the standard radio term where there is one, not a made-up or themed name. The app uses the same words, with a line under each saying what it is.

## The two boards

| Word | Means | Not |
|---|---|---|
| **TX** | The board sending a message | sender, transmitter |
| **RX** | The board receiving it and answering | receiver, listener |
| **Peer** | The other board, whichever job it's doing. Both boards send and both listen: a ping goes one way and its answer comes back | partner |

## The signal

| Word | Means | Not |
|---|---|---|
| **Tone** | One short burst on one frequency | pip |
| **Pattern** | 64 tones in a row, chosen by HMAC with the key | tune |
| **Spot** | One of the 128 frequencies a tone can be on, 458 Hz apart | |
| **Normal mode** | Each tone lasts 2.2 ms | normal speed |
| **Slow mode** | Each tone lasts four times as long, so weaker signals get through | slow speed |
| **RSSI** | How strong a signal is. Received signal strength indicator | loudness, strength |
| **SNR** | How far a signal stands out from the noise. Signal-to-noise ratio, in dB | dB above the noise |
| **Signal report** | The test that measures a tone's RSSI and SNR | loudness test |
| **TX power** | How hard a board sends | power |
| **RX gain** | How much a board turns up what it hears | listening gain |
| **Receive filter** | The part of the radio that keeps out signals either side of the channel. A bigger code is narrower | |

## Finding each other

| Word | Means | Not |
|---|---|---|
| **Pairing** | Setting two boards up with the same link key. Done once | |
| **Signal acquisition** | Finding where the peer is on the dial. "Acquisition" for short | first meeting, search |
| **Scan** | The usual way to acquire: listening in 17 places, one after another | normal search |
| **Pilot carrier** | The quicker way: a plain steady tone sent just before a message, to show where to listen. It carries no information, so it's only a hint. Used by itself until two boards have met | beacon, quick find |
| **Locked** | The peer has been found, and proved with the right key | met, found |
| **Lock time** | How long a board took to lock with a peer, from power-up or from losing the last lock. Each board counts its own | |
| **Lock dropped** | A locked peer stopped answering: five tries, and nothing. The board starts looking for it again at once. `drops` in the board's numbers | disconnected |
| **Check-in** | A ping a locked board sends by itself when it's been quiet for a while, to see that its peer is still there. It isn't counted as a ping | heartbeat, keep-alive |
| **CFO** | Carrier frequency offset: how far the peer's frequency is from this board's. No two crystals match, so it can be up to 48 kHz | crystal error, how far off |
| **Drift** | The CFO changing over time, mostly with heat | |

## Security

| Word | Means | Not |
|---|---|---|
| **Link key** | The secret both boards get when they're paired | group key, shared key |
| **Pair key** | Made from the link key and the two boards' names, so every pair has its own | |
| **Session key** | Made fresh from the pair key and random bytes from both boards when they lock, or after a power cut, so old recordings don't work | |
| **Trial session** | A new session with a board that's already locked. If nothing arrives in it, the old one carries on | |
| **Auth tag** | The proof of who a message is from. In LoRat the whole pattern is the auth tag. Nothing extra is sent | signature |

## Testing

| Word | Means | Not |
|---|---|---|
| **Link test** | The app's one-tap test of two boards: check, lock by scan, pings, signal both ways, a message, then lock by pilot carrier | test report |
| **Link test report** | What it writes: the results, how they compare with the last 10, and the raw log | |

## Keeping up

| Word | Means | Not |
|---|---|---|
| **Dead time** | When a board can't hear: breaks between listening runs, sending, and turning round | deaf time |
| **RX duty cycle** | How much of the time it can hear, in percent. `heard_pct` in the board's numbers | heard percentage |
| **Report** | Everything a peer can say about itself, asked for over LoRat every so often. The board keeps the last day of them. Not the link test report | full report |
| **Background noise** | How loud the band usually is around a board, leaving out any 5 seconds in which the boards themselves were talking. On the board's own scale, in dB. `noise_x2` in the board's numbers is twice that | noise floor in dBm |
| **Bursts** | How much of the time the whole band is at least 3 dB louder than usual, as Wi-Fi or a microwave oven makes it. `bursts_pct` | |
| **Health** | A message that asks a peer how it's doing: chip temperature, uptime, locks dropped and clock jumps. It only reads, and changes nothing | |
| **Automatic power and gain** | A board picking its own TX power and RX gain, from how well the two hear each other. **Watch** logs what it would do and changes nothing | |
| **Start from scratch** | A restart where a board also forgets its peers' frequencies and its RX gain, as if new. The key, peers, TX power and mode stay | factory reset |
| **On trial** | A TX power or RX gain set by a peer over LoRat, and not proven yet. The board goes back to the old one if no ping is answered in 300 seconds. `trial_s` in the board's numbers is the time left | |
| **Part** | A piece of a chat message that fits in one LoRat message: 20 bytes in slow mode, 60 in normal | chunk, packet |
| **Delivered** | The other board has the whole chat message. It doesn't mean anyone has read it | read, seen |
| **Update over LoRat** | New firmware for an RX, sent by its TX. Only the changes are sent | OTA |
| **Changes** | What's different between two firmwares. The RX builds the new one from these and the one it has | patch, delta |
| **Slot** | A place in the flash for one firmware. There are two, so a new one can be tried and undone. `slot` in the board's numbers. Not a time slot | bank |
| **Clock jump** | The chip's timer suddenly showing a different time, forwards or back. LoRat notices, as the CPU's cycle counter doesn't agree, and puts it right. `clock_jumps` in the board's numbers | clock reset |

The code still says `pip` for a tone and `xtal` for a CFO in places. Pages in [`experiments`](experiments/README.md) keep the words they were written with, because they aren't edited after a test.
