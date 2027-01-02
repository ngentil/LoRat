# Challenges thus far

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

What has gone wrong while building LoRat, why, and what was done about it. **LoRat isn't finished, and neither is this list.** It's added to after every board test. It was put together from the commits up to 31 December 2026, and each entry links to them.

By their logs, two real boards two rooms apart answered 750 of 750 messages in slow mode at the settings that worked, and locked in under 2 minutes, four times out of four. The longest lock so far is about 15 hours. A strong signal used to be read worse than a faint one, which was a fault in our own receiver ([43](#43-a-strong-signal-was-read-worse-than-a-faint-one)). The receiver's filter had been wide open all along, and narrowing it made one board hear much better ([33](#33-the-receive-filter-was-wide-open)). A first lock, with neither knowing where the other was, took nearly 11 minutes. Since then two more faults have been fixed, and all of the latest 18 took under 2, both indoors ([35](#35-the-first-answer-went-out-too-late)). With one board in a parked car, they reached about 60 metres. Carried on foot, about 180, and 250 was the very edge ([32](#32-the-lock-drops-when-the-car-drives-off)). Each entry says how far its fix has been checked:

- **Simulated:** tests on a computer, simulated boards or an emulator only.
- **Board:** a real board's log shows it working.
- **Board, indirectly:** later commits use timings from a real board that it couldn't have given without getting past this point.
- **Open:** not solved, or not measured.

| | Challenge | Where it stands |
|---|---|---|
| 1 | [Is the tone strong enough?](#1-is-the-tone-strong-enough) | Looks like it, by the chip's own reading. Not measured at the antenna |
| 2 | [Listening was too much work for the chip](#2-listening-was-too-much-work-for-the-chip) | Fits on paper |
| 3 | [Core 0 can't keep up in normal mode](#3-core-0-cant-keep-up-in-normal-mode) | Simulated |
| 4 | [Boards could never have heard each other](#4-boards-could-never-have-heard-each-other) | Simulated |
| 5 | [The receiver was nearly deaf](#5-the-receiver-was-nearly-deaf) | Not measured |
| 6 | [New sessions threw themselves away](#6-new-sessions-threw-themselves-away) | Simulated |
| 7 | [Boards wouldn't start](#7-boards-wouldnt-start) | Board, indirectly |
| 8 | [Every try at listening stopped early](#8-every-try-at-listening-stopped-early) | Board |
| 9 | [Slow mode lost a tenth of its samples](#9-slow-mode-lost-a-tenth-of-its-samples) | Board, 6 minutes |
| 10 | [Old recordings after a power cut](#10-old-recordings-after-a-power-cut) | Not enough by itself: see [44](#44-old-recordings-could-still-work) |
| 11 | [The signal report missed the tone](#11-the-signal-report-missed-the-tone) | Simulated |
| 12 | [App and build faults](#12-app-and-build-faults) | Fixed |
| 13 | [Reading a message stopped the radio](#13-reading-a-message-stopped-the-radio) | Simulated |
| 14 | [Paired boards didn't agree on the time](#14-paired-boards-didnt-agree-on-the-time) | Simulated |
| 15 | [Core 0 was slower than core 1 at the same job](#15-core-0-was-slower-than-core-1-at-the-same-job) | Simulated |
| 16 | [8% dead time, and warm](#16-8-dead-time-and-warm) | Simulated |
| 17 | [The scan for a peer was far too narrow](#17-the-scan-for-a-peer-was-far-too-narrow) | Simulated |
| 18 | [Signal acquisition is slow](#18-signal-acquisition-is-slow) | Simulated |
| 19 | [The chip's fast memory ran out](#19-the-chips-fast-memory-ran-out) | Simulated |
| 20 | [The TX was never told about its RX](#20-the-tx-was-never-told-about-its-rx) | Simulated |
| 21 | [No board's setup could be saved](#21-no-boards-setup-could-be-saved) | TX: board. RX: see 22 |
| 22 | [Saving an RX in slow mode failed](#22-saving-an-rx-in-slow-mode-failed) | Tested on a PC |
| 23 | [Boards wait in the chip's installer at power-up](#23-boards-wait-in-the-chips-installer-at-power-up) | Open |
| 24 | [The first message between two real boards](#24-the-first-message-between-two-real-boards) | Both ways, board |
| 25 | [The radio kept stopping after a lock](#25-the-radio-kept-stopping-after-a-lock) | Board |
| 26 | [The link test gave up on a busy board](#26-the-link-test-gave-up-on-a-busy-board) | Tested on a PC |
| 27 | [The chip's clock jumped](#27-the-chips-clock-jumped) | Seen on a board. Fix simulated |
| 28 | [A dropped lock took 14 minutes to come back](#28-a-dropped-lock-took-14-minutes-to-come-back) | Seen on two boards. Fix simulated |
| 29 | [Too loud, not too quiet](#29-too-loud-not-too-quiet) | Cause found: [43](#43-a-strong-signal-was-read-worse-than-a-faint-one) |
| 30 | [A first lock took nearly 11 minutes](#30-a-first-lock-took-nearly-11-minutes) | Board: under 2 minutes in all of the latest 66 tries, indoors |
| 31 | [Long messages kept failing](#31-long-messages-kept-failing) | Board, for one long message |
| 32 | [The lock drops when the car drives off](#32-the-lock-drops-when-the-car-drives-off) | Open |
| 33 | [The receive filter was wide open](#33-the-receive-filter-was-wide-open) | Board, on one side of the link |
| 34 | [Deaf for most of a minute after every start](#34-deaf-for-most-of-a-minute-after-every-start) | Board, on both |
| 35 | [The first answer went out too late](#35-the-first-answer-went-out-too-late) | Board, on both |
| 36 | [False tones at the edges of the search](#36-false-tones-at-the-edges-of-the-search) | Board, on both |
| 37 | [Both boards called at once](#37-both-boards-called-at-once) | Board, on both |
| 38 | [A board could restart itself just after starting](#38-a-board-could-restart-itself-just-after-starting) | Seen on a board. Fixed there |
| 39 | [Switching the radio took too long](#39-switching-the-radio-took-too-long) | Board, on the TX |
| 40 | [A lost lock started again from nothing](#40-a-lost-lock-started-again-from-nothing) | Simulated. A few tries with it on the TX alone |
| 41 | [The radio sometimes didn't start](#41-the-radio-sometimes-didnt-start) | Board |
| 42 | [A cheap charger spoiled the signal](#42-a-cheap-charger-spoiled-the-signal) | In doubt since [43](#43-a-strong-signal-was-read-worse-than-a-faint-one) |
| 43 | [A strong signal was read worse than a faint one](#43-a-strong-signal-was-read-worse-than-a-faint-one) | Board, on the TX |
| 44 | [Old recordings could still work](#44-old-recordings-could-still-work) | Fix simulated. Two real boards lock with it |
| 45 | [A kept session was thrown away at once](#45-a-kept-session-was-thrown-away-at-once) | Fix simulated |
| 46 | [Both boards tried again at the same moment](#46-both-boards-tried-again-at-the-same-moment) | Fix simulated |
| 47 | [The RSSI doesn't follow the power](#47-the-rssi-doesnt-follow-the-power) | Open: the first fix didn't work on real boards |
| 48 | [Old recordings could break a lock](#48-old-recordings-could-break-a-lock) | Partly fixed, simulated |
| 49 | [Cold air moved the frequency](#49-cold-air-moved-the-frequency) | Fixed in simulation. On both boards, not tried in the cold |
| 50 | [Clear calls, but the answers weren't read](#50-clear-calls-but-the-answers-werent-read) | A fault that fits is fixed in simulation. On both boards, not proven |
| 51 | [Faint signals were rounded away](#51-faint-signals-were-rounded-away) | Fixed in simulation. On both boards, not tried at a distance |
| 52 | [An RX had to be fetched to be updated](#52-an-rx-had-to-be-fetched-to-be-updated) | Done once between real boards, close together. Not tried at a distance |
| 53 | [A nap that didn't end](#53-a-nap-that-didnt-end) | Fixed in an emulator. Never seen on a real board |
| 54 | [Missed messages come in bunches](#54-missed-messages-come-in-bunches) | Open. Both boards now record the noise around them, no answer yet |

## The radio

### 1. Is the tone strong enough?

**Problem.** LoRat sends with the chip's own test tone. The project it builds on, esp32-sdr-trx, put that tone at a few microwatts. ESP-NOW sends up to about 100 mW. By rough sums LoRat hears signals 30 dB weaker, but sends about 40 dB weaker, so it could lose.

**What we found** by reading Espressif's compiled radio library:

- The output stage stayed tuned for Wi-Fi channel 11, whatever channel LoRat was on.
- The tone uses the ninth of 18 gain steps. The top step is 13.75 dB stronger, by the library's table.
- The attenuation was limited to 64. Espressif's test goes to 40, and its calibration goes to 0.

**Done so far.**

- The output stage is tuned with `ram_set_txcap_reg()` for the nearest channel, as `rftest_set_chan()` does.
- Boost steps 1 to 5 climb the gain table. Steps 6 to 10 take off 2 dB of attenuation each.
- Steps 11 to 14 leave the test mode and force the real transmitter on, with the gains it uses for Wi-Fi and Bluetooth packets.
- "Find the strongest setting" tries 25 settings and reads the chip's power detector for each.

**The chip's own reading, 28 December 2026.** The chip has a power detector on its transmit side, and Espressif's library uses it at every start-up. It plays a tone like LoRat's and turns it down until the detector reads 14 dBm. We read that sum out of the library and the chip's ROM, so our detector readings can be turned into the same scale: 14 + 10 × log10(reading ÷ 131,072). On the TX, on firmware 0.1.46, set to 20 dBm, three 0.3 second tones at each step:

| Boost | Reading | On Espressif's scale |
|---|---|---|
| 0, the usual | 479,522 | 19.6 dBm, about 92 mW |
| 1 | 547,372 | 20.2 dBm |
| 2 | 618,880 | 20.7 dBm |
| 3 | 618,880 | 20.7 dBm |

- **So LoRat may already be close to the chip's full Wi-Fi power.** The paper sum below was built on another project's rough reading, and looks far too low.
- **Boost hardly helps.** Step 1 should add 5.75 dB, and the reading went up 0.6. The amplifier seems to be nearly flat out. Steps 2 and 3 read exactly the same, so the detector may be at its limit too.
- **It isn't power at the antenna.** The detector is inside the chip, the scale is Espressif's, and it's one board. The other project's reading of about -26 dBm still doesn't fit.

**Still open.** On paper the boosts added up to about 2.6 mW. Neither figure has been measured from outside. [Test 1](experiments/01-tone-power.md) decides it: more than 30 dB below Wi-Fi, and the plain S3 is the wrong chip. The evidence is in [the radio test notes](FIRST-RADIO-TEST.md#getting-more-power).

Commits: [`9a40d6b`](https://github.com/ngentil/LoRat/commit/9a40d6b), [`0604828`](https://github.com/ngentil/LoRat/commit/0604828), [`a6c2d60`](https://github.com/ngentil/LoRat/commit/a6c2d60), [`fd1ca2d`](https://github.com/ngentil/LoRat/commit/fd1ca2d)

### 4. Boards could never have heard each other

**Problem.** The board stops listening every 50 ms to run everything else. `chain_gap()` wiped the receiver's half-heard listen-ups at each break. A listen-up lasts about 140 ms, so one could never be heard whole. The receiver also lost its place while waiting for an answer.

**Why the tests missed it.** The simulated boards listened without breaks, so everything passed.

**Fix.**

- After a break, samples are dropped up to the next line of the quarter-tone grid. What was heard before it still lines up with what comes after.
- If an answer has already started, the receiver joins on the next quarter and counts how many it missed.
- `air_break_ok()` picks when to break: at least 50 ms into a run when idle. While reading, only after 250 ms and between tones 4 and 47 of a byte.
- The simulated boards now take the same breaks, plus the time to set up the transmitter and go back to listening.

Commit: [`fd1ca2d`](https://github.com/ngentil/LoRat/commit/fd1ca2d)

### 5. The receiver was nearly deaf

**Problem.** `RADIO_GAIN` was 24, left over from esp32-sdr-trx's bench settings. At 24 the noise is only about 2 counts, so the converter limits what can be heard, not the radio.

**Fix.** It went to 60, which that project's own receiver uses, and later to 40, as more lost the link: see [29](#29-too-loud-not-too-quiet). It can be set from 20 to 76. The bigger fault was the filter: see [33](#33-the-receive-filter-was-wide-open).

Commit: [`ac3fcf0`](https://github.com/ngentil/LoRat/commit/ac3fcf0)

### 11. The signal report missed the tone

**Problem.** Two faults. Only the first 0.14 seconds of the 2-second test tone was steady. And the listener reported just the last few milliseconds, so the tone was gone by the time anyone read it.

**Fix.** The tone holds one spot for its whole length. The RX keeps the loudest level that lasted 2.2 ms, the length of one of LoRat's tones, by taking the lowest of four quarters, so a click doesn't count. Reading it clears it.

**Improved since.** That level covered the whole width the radio hears, so Wi-Fi could pass for the tone. The RX now averages 32 spectrums, one every 2.2 ms, over 48 kHz either side and picks the one spot that stands out (`rx_tone()`). It reports how far that is above the noise and how far off frequency, to within a spot (458 Hz). While it does this the board sends nothing. In simulation, tones from 3 to 20 dB above the noise were found up to 48 kHz off, reading up to about 2 dB out. With nothing sending, the clearest was 2.4 dB. Wi-Fi itself wasn't simulated. **A fault in that,** fixed since: a loud message's hopping tones could pass for the test tone. A tone now has to stay in one spot for most of the 32 tones to count.

Not tried on a board. Commit: [`c47003c`](https://github.com/ngentil/LoRat/commit/c47003c)

Commits: [`a6c2d60`](https://github.com/ngentil/LoRat/commit/a6c2d60), [`fce2139`](https://github.com/ngentil/LoRat/commit/fce2139)

## Keeping up

### 2. Listening was too much work for the chip

**Problem.** We guessed that checking 10,240 first-byte patterns would be the hard part. It was the listening: 79% of both cores, or 144% with the sample catching beside it.

**Fix.**

- 16-bit whole numbers on the S3's vector unit, eight at once.
- One zero-padded FFT in place of two.
- 32 frequencies scored in one go, and 2 rankings in place of 19.
- The chip's SHA unit makes the patterns: about 4,800 cycles each, down from 28,700.

Listening fell to 19%, or 84% with everything beside it, and 79% with the SHA unit. It cost about 0.2 dB. These are estimates from an emulator: see [S3-SPEED](S3-SPEED.md) and [SHA-SPEED](SHA-SPEED.md).

Commits: [`457aa9a`](https://github.com/ngentil/LoRat/commit/457aa9a), [`cc3be2a`](https://github.com/ngentil/LoRat/commit/cc3be2a), [`7be5c43`](https://github.com/ngentil/LoRat/commit/7be5c43)

### 3. Core 0 can't keep up in normal mode

**Problem.** The totals above are for both cores together, but the receiver runs on core 0 alone. [The estimate for one core](SHA-SPEED.md#the-two-cores-arent-equally-busy) was 99% for listening and 116% for the first byte. Real timings were worse. With a board's numbers put into the timing model in `firmware/pc/test_feed.c`, normal mode lost about 63% of its samples.

**Fix.** We expected to move work to core 1. Most of it turned out not to be needed.

- **The filter,** which both cores spend most of their time in, takes 52% of the instructions it did (`sdr/dsp_fast.c`). Each block of samples is multiplied by the four quarters of the taps once, and what it owes the next three outputs waits in registers. Before, every block was stored twice and read four times. The answers are the same, bit for bit.
- **The receiver** takes about a third fewer instructions to listen. Mixing, resampling and measuring levels now use the vector unit, and the FFT's first stage is folded into the step before it. It gave the same answers as the old one on 400 simulated messages.
- **Core 1 adds up the patterns** while a message is read: see [13](#13-reading-a-message-stopped-the-radio).

At the times we now expect, the model loses nothing in normal mode, and would cope with everything being 25% slower than that.

**Still open.** Those times are the first board's, scaled by instruction counts from an emulator. A board has to confirm them. So does reading in normal mode: we've only estimated how long core 1 takes to add up a tone.

Commits: [`c202cb7`](https://github.com/ngentil/LoRat/commit/c202cb7), [`6441976`](https://github.com/ngentil/LoRat/commit/6441976), [`a1729d5`](https://github.com/ngentil/LoRat/commit/a1729d5)

### 15. Core 0 was slower than core 1 at the same job

**Problem.** Both cores run the same filter on the same number of samples. A board measured 1,327 µs on core 0 and 1,131 µs on core 1.

**Cause, we think.** The chip's fast memory comes in blocks, and each does one thing at a time. The filter's data for core 0 was in the same 64 KB block as core 0's code, so it kept waiting for itself. Core 1's data was in another block. esp32-sdr-trx keeps them apart. We lost that when we made room for the receiver.

**Fix.** `lorat.ld` puts seldom-used data in the shared block, and everything used for every sample in the next one. Not measured yet.

Commit: [`a1729d5`](https://github.com/ngentil/LoRat/commit/a1729d5)

### 16. 8% dead time, and warm

**Problem.** A board stopped listening for about 4.7 ms in every 55, and sat at 60 to 61 °C. LoRat stops sending at 75 °C.

- About 2 ms of samples were thrown away at the end of every run.
- 112 first-byte patterns were worked out in every break, about 2 ms more.
- Both cores went round in circles at full speed while they waited.
- After a new key, a whole table of 10,240 patterns was worked out for a time slot that doesn't exist.

**Fix.** The last samples are heard. Patterns are worked out 8 at a go in core 0's spare time. The useless table is gone. A waiting core sleeps for up to 30 µs at a time, and its own timer wakes it (`sdr/rest.h`). At start-up the board tests a sleep, then listens with the cores resting. If that goes worse than without, it doesn't rest.

**Still open.** How much cooler it runs, and how much less deaf it is, need a board.

Commits: [`667ab24`](https://github.com/ngentil/LoRat/commit/667ab24), [`a1729d5`](https://github.com/ngentil/LoRat/commit/a1729d5)

### 8. Every try at listening stopped early

**Problem.** Boards started, but every listening run failed. The receiver works in the time left before a capture bank fills, worked out as the mark minus the samples so far. A bank is only noticed to be full slightly past the mark. The sum went below zero, and as an unsigned number it wrapped to about 4 billion. Core 0 thought it had all the time in the world and started work just as it had to switch banks.

**How it was found.** The board now tries listening four ways as it starts: catching only, then with the filter, then the main loop's checks, then the receiver. It logs which fails and why.

**Fix.**

- `stream_pairs_left()` stops at zero, and nothing starts once the bank is full.
- The time allowed for a step is capped. Before, one slow step could have switched the receiver off until a restart.
- Dropped samples are now a gap on the timeline. Before, the receiver read muddled ones.
- Core 0's load is reported properly, and can go over 100%.

**On a board (firmware 0.1.25):** 6,839 runs in a row, none failed.

Commits: [`33c1ef1`](https://github.com/ngentil/LoRat/commit/33c1ef1), [`53b3a13`](https://github.com/ngentil/LoRat/commit/53b3a13)

### 9. Slow mode lost a tenth of its samples

**Problem.** A board in slow mode dropped 10% of its samples at 91% load. Three steps in four are short (about 66 µs) and the fourth is long (281 to 306 µs). Every step waited for room for a long one, so usable time was wasted.

**Fix.** `next_step()` works out which kind is coming, and each kind has its own time allowance. Leftover time goes to 32-sample bites. Using the board's own timings, the PC model now loses nothing.

**A smaller miss on the way.** The first version of the test claimed this held up to 85 µs a step. It failed in CI. The checked limit is 80 µs.

**On a board (firmware 0.1.25):** 7,213 samples lost in 6 minutes of listening, about 0.01%. Core 0 was at 92% and the chip at 61 °C. That was with no peer, so it was listening, not reading. The load should be about 48% now: see [3](#3-core-0-cant-keep-up-in-normal-mode).

Commits: [`6441976`](https://github.com/ngentil/LoRat/commit/6441976), [`03af1e4`](https://github.com/ngentil/LoRat/commit/03af1e4)

### 13. Reading a message stopped the radio

**Problem.** Found by reading the code, before two boards were tried. Core 0 gets about 0.6 ms at a time between samples. Adding up the 10,240 first-byte patterns takes about 1 ms for every tone, and working out the next byte's 512 patterns about 10 ms. Either would have ended the radio's run part way through a message. These times are estimates.

**Why the tests missed it.** The simulated boards did that work in no time at all.

**Fix.**

- `rx_work()` does it in small pieces when there's time. The last 64 tones are kept, so the adding up can fall behind and catch up.
- Core 1 adds up the patterns, in its spare time (`rx_row_piece()`).
- What a message leads to, such as the reply and its keys, is dealt with between runs.
- In slow mode the simulated boards now get only the time a real board has left: about a tenth of core 0 and four tenths of core 1.

**How much it matters,** on simulated boards in slow mode at 3 dB: 26 of 66 messages got through first try with the stops put in, and 64 of 66 with the fix. With a strong signal the old way mostly coped.

Commit: [`667ab24`](https://github.com/ngentil/LoRat/commit/667ab24)

### 25. The radio kept stopping after a lock

**What the log shows.** The link test reports of 25 December 2026, both boards on firmware 0.1.35, in slow mode at 20 dBm and gain 76. Every `stats` answer from a board with no session yet has no failed runs. Every one from a board that has had a session has a lot of them:

| | Failed runs | For each 10-second time slot |
|---|---|---|
| RX, 21:27 to 21:37 | 24,520 | About 417 |
| TX, 22:05 to 22:12 | 16,686 | About 415 |

Nearly all have the same reason: 2, a bank of samples that wasn't swapped in time (`ESP_FAIL_LATE_POLL`). The last one was 1.16 ms old each time it was asked. The limit is 1.02 ms.

**Cause.** With a session, a board works out 10,240 first-byte patterns for every new time slot. It did 8 in core 0's spare time and 16 in the break after it, so 24 for each failed run. That predicts 427 failed runs for each slot, and the logs show about 416. So every single go at that table overran.

A pattern puts one byte in each of the table's 64 rows, and those rows are 10,240 bytes apart. In a data cache of 32 KB with 8 ways, that's only two places for 64 rows, so every byte went out to PSRAM and back: 512 trips for 8 patterns. The table for "lost" is a quarter as wide, and its rows just fit. That's why a board with no session never failed. This part is worked out from the cache's layout and a model of it, not measured on a board.

The feed does learn how long each kind of work takes, but it never allows more than 0.46 ms, or one slow step could stop the receiver for good. So work that always takes longer was always started.

**Why the tests missed it.** The simulated boards took 0.07 ms for a pattern wherever it went. On the board it was nearer 0.15 ms.

**Fix.** Patterns are worked out into a batch of 32, side by side, which the cache can hold. Then each row gets its 32 bytes at once (`rx_table_go()`). One go is either 8 patterns or one batch copied, and the worst one now makes 64 trips, not 512. By our estimate a go drops from 1.16 ms to under 0.2 ms, and a whole table from about 1.5 s to 0.25 s. The batch takes 2 KB of PSRAM and no fast memory.

**Checked** on a PC: the tables are the same, byte for byte, as when they're worked out in one piece, also when the key changes part way through. A new test counts the trips each go makes with a model of the cache, and fails if one makes too many (`firmware/pc/test_tables.c`).

**On real boards,** 26 December 2026, slow mode. The TX on the old firmware, 0.1.35, had 31,327 failed runs by the end of a 28-minute log. On 0.1.38 it had 2 after 40 minutes, with several locks in that time. The RX on 0.1.38 had 1 after about 6 minutes, locked and answering. The fix works.

**Is this what lost the lock?** Partly at most. With the fix, 51 pings in a row were answered, but a ping still fails now and then ([24](#24-the-first-message-between-two-real-boards)). What was written before that test: the timing fits. With no session, the RX heard its TX 14 times in two and a half minutes. After a lock, the TX heard its RX twice in nearly seven minutes. But the share of time spent listening only fell from about 65% to about 60%, so there may be something else too. On the next test, `run_fails` should stay near nothing after a lock.

**Also in the log:** core 0's stack had only 464 bytes left that were never used, out of 6 KB, once a board had had a session. It was 4,592 before. Nothing went wrong, but it's close.

Commit: [`7f67b4e`](https://github.com/ngentil/LoRat/commit/7f67b4e)

### 19. The chip's fast memory ran out

**Problem.** The receiver has to keep up with every sample, so its code and data live in the small memory on the chip itself. The 8 MB of PSRAM is too slow for that. With the pilot carrier in, the main block was 99% full: 344 bytes left of 100 KB.

**Fix.** Things that are only used now and then moved out:

- The pilot carrier's working space (2.1 KB) and the space for reading JSON (6 KB) went to PSRAM.
- The radio's calibration record (1.9 KB) is only needed at power-up. It borrows a block that's free until listening starts.
- The settings buffer and the start-up reports (5.3 KB) went to another block on the chip. The settings can hold the link key, so they stay off PSRAM, which is a separate chip that could be tapped.
- The code that deals with a finished message runs from flash. That happens between listening runs, so it doesn't need the speed.

The main block is now 90% full, with 9.7 KB left. The receiver's big array also moved 2 KB further from core 0's own code, which should help a little: see [15](#15-core-0-was-slower-than-core-1-at-the-same-job).

**Still open.** Not tried on a board. The two stacks take 7.5 KB, and nobody knows how much of that is really used. The board now counts it (`stack0_left` and `stack1_left` in `stats`), so they can be cut to fit.

Commit: [`16dec9d`](https://github.com/ngentil/LoRat/commit/16dec9d)

## Starting up

### 7. Boards wouldn't start

**Problem.** The first firmware passed on a PC and in Espressif's emulator, then crashed or froze on a real board. The emulator has no radio and no PSRAM of this kind. It took several goes, and the commits don't prove which fix mattered most.

| Suspected cause | Fix | Commit |
|---|---|---|
| The PSRAM's start-up code ran from flash while working the bus that flash is on | Runs from fast memory. SPI1 drops to 20 MHz while it starts | [`2a51e9c`](https://github.com/ngentil/LoRat/commit/2a51e9c) |
| The code cache was never set up. esp32-sdr-trx runs only from RAM, so it didn't need to. LoRat keeps code in flash | `flash_code_ready()` sets up both caches from RAM, in ESP-IDF's order, then compares 16 words read through the cache with the flash itself | [`e31a2d8`](https://github.com/ngentil/LoRat/commit/e31a2d8) |
| The PSRAM's data pins and strobe were never set up. Without the strobe the bus can wait for ever | `esp_rom_opiflash_pin_config()` first. If it freezes, it tries 20 MHz, then 20 MHz with gentler pins, then goes on without PSRAM | [`dea05d2`](https://github.com/ngentil/LoRat/commit/dea05d2) |

**Finding out where it stopped** was half the job. A crash used to send one `!` and hang. Now each start-up stage is noted in RTC memory, which survives a restart, and a watchdog catches freezes. The board restarts without the part that failed and reports the stage, step, cause and address ([`2a51e9c`](https://github.com/ngentil/LoRat/commit/2a51e9c), [`0de6d56`](https://github.com/ngentil/LoRat/commit/0de6d56)).

## The protocol

### 6. New sessions threw themselves away

**Problem.** A new session means new patterns on both boards, and they take time to work out. Messages sent before then weren't heard. After five unheard tries, the session was thrown away and it all began again. Two boards with something to say could also keep talking over each other.

**Fix.** Nothing is sent for 4 seconds after a new session (`PROTO_READY_MS`), and its patterns are worked out at the fast pace. The random wait between tries grows by up to 250 ms each time.

Commit: [`d6bcfd9`](https://github.com/ngentil/LoRat/commit/d6bcfd9)

### 10. Old recordings after a power cut

**Problem.** An RX that loses power forgets the time and which messages it has used. A command recorded just before the cut could still fit its time slot. The first draft made the RX ignore commands for up to 30 seconds.

**Fix.** The RX picks 4 random bytes after every power-up, and they're baked into every pattern from then on. Old recordings don't fit, so there's no wait.

**It wasn't enough.** Someone else did check it, and found a way round: see [44](#44-old-recordings-could-still-work).

Commit: [`0f3397d`](https://github.com/ngentil/LoRat/commit/0f3397d)

### 17. The scan for a peer was far too narrow

**Problem.** Each board's crystal can be out by about 10 parts in a million, so two boards can be up to 48 kHz apart. The receiver only looked 3.4 kHz either side. Simulated boards read 40 of 40 messages at 3.4 kHz apart, 20 of 40 at 3.8 kHz and none from 4.2 kHz. So two real boards might never have met, however strong the signal. The limit was listed in the firmware's "Not done", but the plan for the first two-board test didn't allow for it.

**Fix.**

- Until it knows where a peer is, a board retunes its receiver through 17 places, 6.4 kHz apart. That covers 54 kHz either side. It stays 2.5 seconds of listening in each, or 10 in slow mode. Only the receiver moves: boards always send on the channel.
- Once it's locked, the place is remembered, even after a restart. A peer that goes quiet is looked for there first, then everywhere.
- An answer can only be read if you know where the other board is. So a board that has found its peer keeps sending its own "lost" until the peer shows that it can hear it.
- The app shows how far the scan has got, then the CFO.

**How well it works,** on simulated boards, 20 pairs at each setting, up to 48 kHz apart. All of them met.

| Speed | Signal over the noise | Usual time | Longest |
|---|---|---|---|
| Normal | 6 dB | 76 s | 3 min |
| Normal | 4 dB | 142 s | 4 min |
| Slow | 3 dB | 4 min | 11 min |

The 4 dB row was run just before the last small change to when "lost" is sent.

**What went wrong on the way.** At first, a ping straight after meeting failed for 6 of 40 pairs in normal mode. An earlier change to shorten the breaks had also slowed down working out a new session's patterns, so boards were listening before they were ready. A board with no patterns yet now does 512 in a break, not 128. After that, none failed.

**Also fixed.** A TX with several RXs could get stuck waiting on one it had no session with.

**Still open.** Not tried on a board. Heat moves crystals too, and that isn't simulated.

Commit: [`c47003c`](https://github.com/ngentil/LoRat/commit/c47003c)

### 18. Signal acquisition is slow

**Problem.** The scan in 17 works, but it has to sit in each of 17 places long enough to catch a whole message. That usually takes over a minute, or 4 minutes in slow mode.

**Being tried: a pilot carrier.** That's a plain steady tone sent just before a message. It's separate from the scan, and off unless it's started in the app, on both boards.

- Each board puts the tone in front of its "lost": 0.28 seconds, or 1.7 in slow mode.
- A steady tone shows up anywhere in 48 kHz at one listen, so there are no 17 places to go through. The receiver tunes to it in time to hear the "lost" right behind it.
- **The tone is only a hint.** Anyone can send one. Nothing is believed, and nothing about the peer is saved, until a "lost" made with the pair's key is read. A fake tone costs a second or two, and after 4 tones with nothing behind them the board takes a turn at the ordinary scan.
- A board that hears its peer's "lost" calls straight back with its own, while the peer is listening.

**How well it works,** on simulated boards, 40 pairs at each setting, up to 48 kHz apart. All of them met.

| Speed | Signal over the noise | Usual time | Longest | Scan, usual time |
|---|---|---|---|---|
| Normal | 6 dB | 13 s | 39 s | 76 s |
| Normal | 6 dB, with someone else sending tones | 15 s | 32 s | not tried |
| Normal | 4 dB | 20 s | 86 s | 142 s |
| Slow | 3 dB | 36 s | 138 s | 4 min |

Each board usually knows where the other is after about 4 seconds, or 16 in slow mode. The rest is the handshake.

**What went wrong on the way.** The first version found the peer just as fast, but 8 of 40 pings straight afterwards failed at 6 dB. The boards were starting a second session over the top of the first. A board now gives its peer time to use an answer before asking again. After that, 1 of the 160 pings above failed, at 4 dB.

**Still open.** Not tried on a board. A steady signal from something else that never stops could hide the tone. Then only the turns at the ordinary scan are left. It left almost no fast memory on the chip: see [19](#19-the-chips-fast-memory-ran-out).

Commit: [`8763030`](https://github.com/ngentil/LoRat/commit/8763030)

### 14. Paired boards didn't agree on the time

**Problem.** In slow mode 15 of 24 simulated pairings started with the RX's clock 2 to 10 seconds out. An RX that's a whole slot behind looks for patterns it hasn't worked out yet. There were two causes:

- The answer to "lost" gives the TX's time slot, but it takes about 3 seconds to arrive in slow mode. That wasn't counted. The time check after it can only put right half a slot.
- A retried time check got the first try's answer back, so its time was old.

**Fix.** The time on the air is counted, and a time check always gets a fresh answer. An RX that finds itself a slot behind on a first try moves forward one slot. It never moves back, so late playback can't hold its clock back. Now 0 of 24 are more than a second out.

**What didn't work.** We first blamed the crystal estimate. Listening to one side on each retry, and measuring the shift from the message just read, both made things worse: 95 and 96 of 110 first tries in normal mode, against 103 without. Both were taken out.

**Still open.** A 17-byte message takes about 10 seconds to send in slow mode, so its later tries are outside the time slots the RX listens for. Some of them fail.

On 25 December 2026, about 1 simulated pairing in 72 settled with the RX a whole time slot behind: seed 58 before the change in [25](#25-the-radio-kept-stopping-after-a-lock), seed 10 after it. The RX should move forward at the next first try it hears from the TX, but that wasn't tested here. Others looked wrong only because the test checked after 30 seconds, before the time check had got through: 3 of 72 before, 4 after. The test now waits for the time check.

Commit: [`667ab24`](https://github.com/ngentil/LoRat/commit/667ab24)

## App and builds

### 20. The TX was never told about its RX

**Problem.** Found by reading the code, while making the link test. Each board's settings name its peers, because the pair's key is made from both names. The app sets the TX up first, before there is an RX, so its list of peers was empty. Setting up the RX named the TX, but nothing went back and named the RX on the TX. Nor did the app say it had to be plugged in again. Two boards set up in the order the app asks for could never have locked, however good the radio was.

**Fix.** When the app has a TX plugged in on the LoRat page or in the link test, it adds any RX in the same group that follows it. Only the list of peers changes. After setting up an RX the app now asks for the TX and does this by itself, then starts the link test. An RX whose TX hasn't been told says so.

**Checked** on a simulated board: the peers are added, kept through a power cut, and the key, inputs and power stay as they were. Not tried on a real one.

Commit: [`0f00630`](https://github.com/ngentil/LoRat/commit/0f00630)

### 21. No board's setup could be saved

**Problem.** Found on a real board on 24 December 2026. Firmware 0.1.33 installed, was checked and started its radio. Then every save was refused: "this board's firmware is too old for that (it has lorat 0.1.33, it needs 0.28.0 or newer)". The app is a copy of Ratcomms, and 0.28.0 is the Ratcomms version that brought in separate keys. LoRat counts its own versions from 0.1.0, so every LoRat board looked too old, and updating couldn't help.

The same log showed 27 "unknown command" answers in 2.5 seconds. The setup page's live input test asks the board to watch a pin (`peek`), and that command had been left out of the LoRat firmware.

**Fix.** The key check always passes a LoRat board. The firmware has the live input test. It won't watch a pin that's an output or the board's light, and it puts the pins back afterwards. Saving an RX also no longer waits 12 seconds to hear a TX that hasn't been told about it yet.

**Still open.** Some other pages (rules, readings, outputs) still compare against Ratcomms' numbers, and ask for an update that doesn't exist. They don't stop a setup or the link test. The phone doesn't set a LoRat board's clock for the same reason.

**Checked** with the app's tests on a PC and the console tests on a simulated board. On 25 December 2026 a real board's log, on firmware 0.1.34, shows a TX's setup and keys saved and its self test passed. The live input test answered about 200 times. No press shows in that log, so whether it sees one isn't known.

Commit: [`718d1ad`](https://github.com/ngentil/LoRat/commit/718d1ad)

### 22. Saving an RX in slow mode failed

**Problem.** Found on a real board on 25 December 2026, on firmware 0.1.33. The RX took its settings, then the next line, its keys, failed after 2.4 seconds with "USB write failed (unplugged?)". It wasn't unplugged: it answered again 1.7 seconds later.

The settings named a peer, so the board started looking for it within 2 seconds. That first message is five symbols, which is 2.8 seconds in slow mode. Core 0 times every tone itself, so it can't read the cable while it sends. The app gives up after 2 seconds. A TX is saved before it has a peer, and normal mode takes 0.7 seconds, so neither showed it. The log doesn't say when the board was sending: this comes from the code, and the times fit.

**Fix.**

- **Firmware:** after new settings, the radio only listens until the app has been quiet for 2 seconds, or for 15 seconds at most. It also won't start a message of its own while a line from the app is part way in. Answers to a peer still go out on time.
- **App:** it gives a LoRat board 16 seconds to take a line and at least 4.5 to answer one. That covers boards on older firmware too.

**Still open.** The board still can't read the cable while it sends. In slow mode its longest message is 14 seconds, so the app can seem to hang.

The same log showed 31 tries at testing an output during setup, all refused. The firmware has no output test for setup yet, and no output may switch until "Let LoRat switch outputs" is on. The app still shows the button.

**Checked** on a simulated board: with the hold taken out, the new test fails. Not tried on a real one.

Commit: [`0c2e8e1`](https://github.com/ngentil/LoRat/commit/0c2e8e1)

### 23. Boards wait in the chip's installer at power-up

**Problem.** From a real log on 25 December 2026. Three of the four times a board was plugged into the phone, it wasn't running LoRat. The chip was waiting in its own installer, with its boot pins read as 0x0. Both boards did it. The app spots this and restarts the board, so it's easy to miss.

Nothing does that for a board on a charger or a power bank. If it happens there, that board never starts, and the other one looks for a peer that isn't on. That may be why the two haven't locked, but it isn't shown yet.

**Likely cause.** The BOOT pin (GPIO0) still being low when the chip starts, as the power comes up. The chip reads it before any firmware runs, so firmware can't fix it.

**For now.** Once the board has power, press its RST button, not BOOT. A set-up board that's running gives a short green blink every 2 seconds. A pull-up resistor of 10k from GPIO0 to 3.3 V is the usual cure. Neither has been tried here.

**The same log** also shows the boards in different modes when each was last read, the TX in normal and the RX in slow. They can't hear each other like that. The TX sent 90 messages in 4 minutes and heard nothing.

### 24. The first message between two real boards

**What the log shows.** On 25 December 2026, some time between 21:10 and 21:24, an RX saved its TX's frequency offset: -16.5 kHz, about 7 parts per million. It had none at 21:10. The firmware only saves that after reading a listen-up and a whole message, all with that pair's key. So the RX read at least one message from the TX. The RX was in slow mode at 20 dBm and gain 76, which is as high as the gain goes. The TX's settings aren't in the log. It had to be in slow mode too.

The old search only covered 3.4 kHz either side, so it would have missed this TX ([17](#17-the-scan-for-a-peer-was-far-too-narrow)).

**Heard again, live.** At 21:36 the app showed the RX had heard the TX a minute before, on firmware 0.1.35 and after the RX's restart. It wasn't locked. The RX had no session, so what it heard was the TX asking for a new one ("lost"). That means the TX had no session either.

By 21:40 the RX had saved a new offset for the TX, -16.9 kHz against -16.5 kHz before. That's 0.2 parts per million apart, so the two readings agree. The RX was then restarted twice, once by being plugged in again and once by an update to the firmware it already had, so that search never got to finish.

**Both ways.** At 21:55 the TX's own log had an offset for the RX: +15.8 kHz. So the TX has read a message from the RX too. The two should be equal and opposite, and they nearly are: the RX's figure for the TX was between -16.5 and -17.6 kHz that evening. Both boards were in slow mode at 20 dBm and gain 76.

**Saving a setup threw the offset away.** About 20 seconds later, the TX's setup was saved again with the same RX in it. The offset was gone, so it had to scan all 17 places from the start. A peer that was already there now keeps its offset. Tested on a simulated board, not on a real one.

**Connecting could fail too.** Twice at 21:54 the app said "USB write failed" when a board was plugged in. It's most likely the same cause as [22](#22-saving-an-rx-in-slow-mode-failed): the board was sending and couldn't read the cable. The app now waits 6 seconds for a board it doesn't know yet. Not tried on a phone.

**The owner also reports** that the app's link test showed a lock and had started its 20 pings, then stopped and lost it. The app only starts the pings when the board says it's locked both ways. Its report has now been read, and that's what happened: see below.

**Losing the lock.** A restart drops it, as the session is only kept while the board has power. So does one message that gets no answer in five tries: the board then starts a new session, and in slow mode that can take minutes. Which one it was isn't known.

**In the app.** The link test used to stop when its page was left. It now carries on, and its report includes the earlier tests with their raw logs ([`37ca530`](https://github.com/ngentil/LoRat/commit/37ca530)). It compiles, but hasn't been tried on a phone.

**The first pings.** At 21:26 the RX was locked and sent five pings, in slow mode at 20 dBm. Four were answered, after 2, 3, 1 and 1 tries. The two that got through first try took 1.8 s there and back. The slowest took 6.0 s. The fifth had no answer in five tries, which ended the session. That's 4 answers from 12 tries, so most tries still fail, with an SNR of 22.5 dB and an RSSI of -68 dBm shown on the RX. Neither figure is calibrated.

**Half a lock.** At 22:05 the TX, scanning from the start, heard its RX and started a session: RSSI -86 dBm, SNR about 25 dB. It never had proof that the RX could hear it, and the 40 answers it then waited for weren't read. The report called that "no lock".

**Which one loses the lock?** The unanswered ping did, that time. Why so many tries fail isn't settled. [25](#25-the-radio-kept-stopping-after-a-lock) is one reason.

**Longer runs.** On 26 December 2026 the TX sent pings from a laptop, in slow mode at 20 dBm and gain 76. Each run stopped at a ping that got no answer in five tries, or after 10 minutes.

| TX firmware | RX firmware | Answered | First try | How it ended |
|---|---|---|---|---|
| 0.1.35 | Not in this log | 68 of 69 | 39 | Ping 22 failed and it locked again by itself. The 10 minutes ran out |
| 0.1.38 | 0.1.37 | 7 of 8 | 5 | Ping 8 failed. The lock was lost |
| 0.1.38 | 0.1.38 | 51 of 52 | 41 | 51 in a row, then ping 52 failed. The lock was lost |

That's 126 of 129 answered, 85 of them first try. A first-try answer takes 1.8 s there and back. The TX showed the RX at -74 to -86 dBm, and the RX showed the TX at -68 to -74 dBm. Neither is calibrated.

**Still open.** Why a ping now and then fails five times in a row. The RX's figure for the TX's offset wandered by about 1.4 kHz over the evening. On simulated boards an offset that's 400 Hz out one way, or 600 Hz the other, stops answers being read, so drift may be the reason. That isn't shown yet.

**Not shown yet.** The signal each way in one test, or how far apart the boards were.

### 26. The link test gave up on a busy board

**Problem.** From the same reports. Two tests got a lock, then stopped at the pings with "A message is still going out. Try again in a moment".

- **Straight after a lock,** the board sends a time check of its own, 4 seconds later. The app's first ping came 50 ms after the lock, so it was turned down. It would be nearly every time a scan finds a peer that way.
- **After a ping with no answer,** the board starts looking for its peer again, and the next ping was turned down too.

**Fix.** The app waits and tries again, for up to 3 minutes in slow mode or 1 in normal mode. After a ping with no answer it waits for the lock to come back before the next one, for up to 10 minutes or 3. The report says how many times the lock was lost.

**Two lines in the report misled.**

- "No lock" also covered half a lock. It now says "one way only" when the board has heard its peer, with no proof that the peer hears it.
- "Too weak to read: 43" was mostly answers that weren't read. The board counts those as too weak even if none was sent, and 40 of the 43 were that. They now have a line of their own.

**Also fixed.** "RX duty cycle" always said 0%. The app looked for a number the firmware sends under another name. Tested on a PC.

**Checked** with the app's tests on a PC, except the waiting itself, which only compiles in CI. Not tried on a phone.

Commit: [`3ab14c8`](https://github.com/ngentil/LoRat/commit/3ab14c8)

### 27. The chip's clock jumped

**Problem.** From a real RX's log on 26 December 2026, on firmware 0.1.38. The board kept running and wasn't unplugged, but the chip's own timer was suddenly wrong:

- **Back.** At 01:01 its uptime was 385 seconds, where about 1,208 was expected. The app said the TX was last heard "1192 h ago".
- **Forwards.** The board was restarted at 01:04. By 01:08 its uptime was 2,359 seconds, where about 249 was expected: about 35 minutes ahead.

After the first jump the RX still heard its TX asking for a new session, but it never answered. It holds each answer until the right moment, and by its clock that moment was minutes away. The TX ran all evening with no jump.

**Fix.** The chip's CPU counts its own cycles, from the same crystal as the timer. The firmware now checks one against the other each time it reads the clock. If they disagree by more than a millisecond it believes the cycle count, and carries on from the right time. It counts the jumps, with when the last one was and how far it went. Board stats and the link test's report show them.

**Checked, simulated only.** Two simulated boards, with each one's timer jumped back to zero twice and then 35 minutes forwards. With the fix all 16 pings were answered and the lock was kept, in both normal and slow mode. Without it, after the RX's timer went back, no ping was answered. Not tried on a real board yet.

**Still open.** Why the timer jumps. Nothing in the firmware sets it. Both jumps came while the app wasn't talking to the RX, so the phone's USB power or sleep may have something to do with it. That's a guess. It doesn't explain the ping that failed at 00:49 either, as the clock was right after that.

Commit: [`e558c95`](https://github.com/ngentil/LoRat/commit/e558c95)

### 28. A dropped lock took 14 minutes to come back

**Problem.** On 26 December 2026, on firmware 0.1.38 in slow mode, the app's link test on the RX got 2 of 20 pings answered. The lock dropped at about 01:18 and came back at about 01:32. Nobody was told when it dropped, as a board only finds out when it next has something to send. The logs of both boards show:

- **They still heard each other.** The TX heard 30 of the RX's "lost" calls in that time, and the RX 14 of the TX's. The answers were what didn't get read.
- **The offsets moved.** The RX's figure for the TX went between -17.4 and -18.8 kHz within minutes, and had been -20.4 kHz earlier. The TX's figure for the RX went between 16.9 and 20.8 kHz.

It dropped again about 3 minutes later. The TX heard the RX at -86 dBm then, against -62 before.

**Causes, found in simulation.**

- **An answer was only looked for where the last one was.** Drift past a few hundred Hz, and it's missed.
- **In slow mode, two boards that sent at the same moment did it again on every try.** The random wait between tries was up to about 1 second, but wasn't made longer for slow mode, where even a one-byte message lasts over 1.1 seconds. After five tries the new session was thrown away.
- **After a drop, both boards went back to a slow scan** of the whole 48 kHz, though the other was close to where it had just been.

**Fix.** Four parts, all of them on both boards:

- The receiver reads an answer's first byte at seven shifts, up to 1.4 kHz either way, and each later byte at three. The extra shifts have a higher pass mark.
- The waits between tries are four times as long in slow mode.
- A locked pair that's been quiet sends a [check-in](PROTOCOL.md#check-ins-and-getting-a-lock-back), so a drop is noticed. The board's light and the app then say so.
- For 2 minutes after a drop, a board calls more often, and listens where the other one was. The second fix, below, changed this.

**Checked, simulated only.**

| Test, at 10 dB | Normal mode | Slow mode |
|---|---|---|
| Offset jumps 1.4 kHz | 6 of 6 pings answered, lock held | The same |
| Offset drifts 2 kHz as a board warms up | Not run | 6 of 6 answered, lock held. The old code lost the lock and answered none |
| Offset jumps 2.8 kHz | Locked again in 14 and 15 seconds, 2 runs | The lock held in one run. In three it was back in 33, 55 and 131 seconds |
| Offset jumps 5 kHz | Back in 272 seconds, 1 run | Back in 206 seconds, 1 run |
| Real messages sent while boards check in | 10 of 10 answered, no drops | 22 of 22 answered, no drops |

The times count from when a board noticed, which took 9 to 38 seconds. The next ping was answered every time. Before the longer waits, it wasn't in 2 of 4 slow runs.

**Tried, and taken out.** Waiting only 45 seconds before looking either side, not 2 minutes, to get back sooner after a 5 kHz jump. On simulated boards it was worse: in 3 of 4 runs they never locked again within 10 minutes, and the fourth took 357 seconds against 152.

**Second fix, for big jumps.** After a 5 kHz jump, one board soon heard the other and answered it. But the asking board only listened for answers where its partner used to be, so it missed them until its own scan came round. That's also why the 45 second wait didn't help. Now:

- While relocking, a board listens for answers in five places in turn: where its partner was, and 2.7 and 5.5 kHz either side.
- Once it hears its partner, it goes straight there.
- After a drop it listens where its partner was for 10 seconds, not 2 minutes, then goes back and forth between there and one step either side.

Checked on simulated boards at 10 dB. These replace the relock times in the table above:

| Test | Normal mode | Slow mode |
|---|---|---|
| Offset jumps 2.8 kHz | Back in 6 and 8 seconds, 2 runs | The lock held in two runs. In four it was back in 11, 19, 74 and 94 seconds |
| Offset jumps 5 kHz | Back in 60 to 76 seconds, 4 runs | Back in 54, 69, 73 and 141 seconds, 4 runs |

The next ping was answered every time. Two mistakes were found on the way. The first version tuned to the new place but still looked for the answer at the old one. The second always listened in the right place on the same try, one that got no answer, and took 201 seconds.

**On a real board.** One board, the TX, runs 0.1.39 with its settings kept and no failed runs in its first minutes. It hasn't locked on this version yet, as its RX was silent.

**Still open.** Whether drift is what drops the lock on real boards. A 1 kHz drift didn't drop it in the old code on simulated boards, so it takes a big one. A sudden 5 kHz jump can still take over 2 minutes in slow mode. Neither fix has been tried between two real boards yet.

Commits: [`e558c95`](https://github.com/ngentil/LoRat/commit/e558c95), then [`aa270ff`](https://github.com/ngentil/LoRat/commit/aa270ff) for big jumps

### 29. Too loud, not too quiet

**Problem.** On 26 December, with firmware 0.1.42 on both boards and the boards two rooms apart, they went over half an hour without a lock. The RX was at gain 76, the most there is. The TX heard the RX clearly, but the RX hardly ever heard the TX. When they did lock, it lasted under a minute.

**What fixed it.** The RX's gain was turned down from 76 to 40, with the TX already at 40. The RX's own log says it then locked 80 seconds after it restarted. Three more restarts took about 58, under 90 and under 98 seconds. The boards already roughly knew each other's frequency, so **this isn't a first lock**, which will take longer.

**The link test.** A script then changed one setting at a time: the TX's by USB, the RX's over LoRat. Slow mode, 2425.019 MHz, boards not moved. Each message was a Signal, with up to five tries. "Clarity" is the SNR score, out of 128.

| TX power, gain | RX power, gain | Answered | First try | Clarity at the RX | Clarity at the TX |
|---|---|---|---|---|---|
| 20 dBm, 40 | 20 dBm, 40 | 250 of 250 | 95% | 59 | 65 |
| 20 dBm, 40 | 20 dBm, 35 | 125 of 125 | 95% | 63 | 63 |
| 20 dBm, 35 | 20 dBm, 40 | 25 of 25 | 72% | 50 | 62 |
| 20 dBm, **50** | 20 dBm, 40 | **Link lost** | | | |
| 20 dBm, 40 | 20 dBm, **50** | **Link lost** | | | |
| 16 dBm, 40 | 20 dBm, 40 | 25 of 25 | 92% | 54 | 62 |
| 12 dBm, 40 | 20 dBm, 40 | 25 of 25 | 100% | 65 | 66 |
| 8 dBm, 40 | 20 dBm, 40 | 25 of 25 | 88% | 69 | 65 |
| 4 dBm, 40 | 20 dBm, 40 | 25 of 25 | 100% | 83 | 70 |
| 0 dBm, 40 | 20 dBm, 40 | 25 of 25 | 92% | 93 | 75 |
| 20 dBm, 40 | 16 dBm, 40 | 25 of 25 | 96% | 53 | 63 |
| 20 dBm, 40 | 12 dBm, 40 | 25 of 25 | 88% | 57 | 74 |
| 20 dBm, 40 | 8 dBm, 40 | 25 of 25 | 92% | 57 | 81 |
| 20 dBm, 40 | 4 dBm, 40 | 25 of 25 | 92% | 54 | 93 |
| 20 dBm, 40 | 0 dBm, 40 | 25 of 25 | 88% | 54 | 96 |
| **4 dBm, 40** | **4 dBm, 35** | **100 of 100** | **99%** | **91** | **101** |

- **All 750 messages were answered** in the runs that finished, 705 of them first try. The two that lost the link aren't in that count. Both boards came back by themselves.
- **Turning a board down made it clearer at the other end,** both ways round. More gain broke the link.
- **The lowest power still worked,** so there's at least 20 dB in hand over this distance, by the maker's scale.

**What we thought.** That the radio was being swamped, by LoRat's own signal or by Wi-Fi nearby. It wasn't. On 29 December the cause turned out to be in the receiver's code: see [43](#43-a-strong-signal-was-read-worse-than-a-faint-one).

**What else it shows.**

- **The dBm reading can't be trusted.** It said about -95 whether the TX sent 0 or 20 dBm. Earlier RSSI figures in this log came from the same reading.
- The usual gain, 60, was above the 50 that failed here, so a new pair might never have locked. It became 40 ([`767871b`](https://github.com/ngentil/LoRat/commit/767871b)), and is 60 again with the fix in 43.
- Automatic power and gain takes an unclear signal to mean a weak one. Here it meant the opposite, so leave it off. On 26 December, with it on at the RX, the lock dropped once, and of two messages to the RX one took 3 tries and one got no answer. With it off, the next 8 were all answered first try. That's a short test, not proof. A peer can turn it off over LoRat from 0.1.46, which is only simulated so far.

**A longer hold.** From 27 to 28 December, 0.1.46 on the TX indoors and 0.1.47 on the RX in a parked car about 20 metres away, both at 20 dBm and gain 40 in slow mode. The lock held for about 15 hours with no drops, by both boards' counts, until the TX was updated. In the last hour and a half, 180 of 180 checks were answered, 135 first try. The RX's chip went from 69 °C in the morning to 40 °C at night, and the offset between the boards stayed within about 19 to 21.5 kHz.

**Still open.** One pair of boards. Whether a lock holds for days, and how far it reaches.

### 30. A first lock took nearly 11 minutes

**Problem.** On 26 December, with firmware 0.1.43 on both boards, both were told over LoRat to start from scratch. Both restarted, and neither knew the other's frequency. By the TX's log they locked **645 seconds** later. The target is 120. Slow mode, 4 dBm on the TX, RX gain 40 on both, two rooms apart, about 17.4 kHz between them.

**Why.** The TX first heard the RX after 329 seconds, and from then on it knew where the RX was. In the next 4½ minutes it heard it at least 18 times more, clearly, and kept answering. But a board only ever sent on its own frequency, and the RX could only read an answer if its scan was in the right one of 17 places just then.

**Why the tests missed it.** The simulated restarts were 2.5 kHz apart, where the scan starts, and took 32 to 44 seconds. At 17.4 kHz the same firmware took 105, 110, 120 and 396 seconds in simulation.

**Fix.**

- An answer to "lost" is sent [on the caller's own frequency](PROTOCOL.md#signal-acquisition), and says how far it was moved. So hearing the other board once is enough, either way round.
- A board that has never heard its peer uses the [pilot carrier](#18-signal-acquisition-is-slow) by itself.

**How well it works,** on simulated boards in slow mode:

| | Tries | Time |
|---|---|---|
| 17.4 kHz apart, 10 dB | 16 | 27 to 76 s |
| 17.4 kHz apart, 3 or 6 dB | 10 | 26 to 57 s |
| 5 to 48 kHz apart, 3 or 6 dB | 4 | 53 to 93 s |
| 17.4 kHz apart, one restarted from scratch | 2 | 27 and 50 s |

Answering on the caller's frequency wasn't enough by itself: 104, 114, 117 and 370 seconds. Most of the wait is for the first time either is heard.

It also helps with a dropped lock ([28](#28-a-dropped-lock-took-14-minutes-to-come-back)). With the frequency moved 2.8 kHz, in slow mode, the lock came back 12 to 24 seconds after it was noticed, in 20 tries. Before, 6 tries took 42 to 162.

**What went wrong on the way.** In 1 of 12 of those tests the boards locked, and then a ping failed. Both had a message ready as soon as they locked, and talked over each other for all five tries. Now the board that answered "lost" lets the other one send first. After that, none of 20 failed.

**On real boards so far,** by the TX's log, with 0.1.44 on the TX only and 0.1.43 on the RX: after the TX restarted, they locked in 89, 59, 79, 79 and 153 seconds. That isn't a first lock, as both still knew the other's frequency. Then 50 of 50 messages were answered, 48 of them first try, and the lock held for at least 1 hour 14 minutes with no drops. Before the update, on 0.1.43, a lock held for 1 hour 12 minutes until it was ended on purpose.

**Then a first lock took even longer: 694 seconds.** That was the first one tried with the pilot carrier on real boards, on 26 December, with 0.1.45 on both. The search for a tone runs for 10 minutes. By the TX's log it followed 132 tones in that time, and every one the log shows was at exactly its own frequency, 9 to 14 dB above the noise. The RX's is about 17 kHz away. They locked soon after the search gave up.

- **Cause.** The step that changes the sample rate rounds down. Heard as sound, that's a tiny steady tone right in the middle. A real radio's signals are only a few steps high in its numbers, so the tone stood well clear of the noise. Each time, the TX stopped its search to wait there.
- **Why the tests missed it.** The simulated noise was about 200 steps high. At 3 to 5 steps, with nothing sending, the simulation shows the same false tone, 11 to 15 dB above the noise.
- **Fix.** The search leaves out the 1.4 kHz either side of the middle. A partner that close is heard without its tone.
- **What the simulation says,** at 4 steps, 17.4 kHz apart, slow mode: with both boards from scratch: 704 and 708 seconds without the fix, close to the real 694, and 34 and 36 with it. Three more, with weaker signals or 30 kHz apart, took 36 to 44. Three tests at this level now run with the rest. Not tried on a board yet.
- **A wrong turn.** The first check of this restarted only one board from scratch. The other still knew where to look, so it locked in 23 to 41 seconds even with the false tones, and the cause looked wrong.

The signal report still counts that false tone, so its reading with nothing sending is too high on a quiet radio.

**On real boards with that fix,** on the TX only: 0.1.46 there and 0.1.45 on the RX, in slow mode, on 26 December. The TX was indoors and the RX in a parked car about 20 metres away, both at 20 dBm and gain 40. Both were told to start from scratch, 10 times. By the TX's log they locked in 172, 99, 97, 89, 114, 156, 165, 151, 117 and 112 seconds. That's 7 of 10 under 2 minutes. In the last 7, the first contact took 65 to 135 seconds of it.

**Third fix: the board got in its own way.** Those are still far slower than the simulation. The TX's log of what it followed showed three faults, and the simulation shows all three once its radio is as quiet as the real one:

- **The false tone had ripples.** Leaving out the middle wasn't enough. The tone also shows about 1.6 kHz either side, just past the part left out. The real TX followed it there again and again, at 1.3 to 2.1 dB, while the RX's real tone was near 19 kHz at 5.5 to 9.4 dB. Each time cost 2 to 3 seconds. Now the average is taken off the samples before looking for a peer's tone, so there's nothing left to ripple.
- **It talked over the message it was waiting for.** A tone comes just before a "lost". A board that heard the tone went to listen for the "lost", but its own next call could fall due in the meantime, and it sent that. Now it waits.
- **Part of an old tone counted as a new one.** The adding up wasn't cleared after a break to send. Now it is.

Simulated only, slow mode, both boards new, at the noise heights the real radio seems to have:

| Offset, signal, noise height | Before | With the third fix |
|---|---|---|
| 18.5 kHz, 15 dB, 1 step | 34 to 68 s, average 48, 6 runs | 26 to 54 s, average 34, 8 runs |
| 18.5 kHz, 15 dB, 2 steps | 34 to 90 s, average 46, 6 runs | 26 to 54 s, average 35, 8 runs |
| 18.5 kHz, 1 dB, 2 steps | 37 to 102 s, average 73, 6 runs | 34 to 106 s, average 58, 6 runs |
| 1.8 kHz, 15 dB, 2 steps | 33 to 53 s, average 40, 6 runs | 26 to 34 s, average 31, 6 runs |
| 22 kHz, 10 dB, 4 steps | 32 to 46 s, average 36, 6 runs | 26 to 34 s, average 31, 6 runs |

At 18.5 kHz the old code followed 149 false tones in 18 runs, and the new code none in 22. New tests cover all of this.

**Tried, and left out: searching four places at once.** The receiver has the time for it: about 10% more listening work, counted on an emulator. Without the pilot carrier it was much faster, 38 seconds against 107 at 22 kHz and 10 dB. With the carrier, which real boards use, it was no faster, and slower for weak signals.

**The third fix on the TX only: no quicker.** On 26 December, with 0.1.47 on the TX and 0.1.45 still on the RX, in the same places, six first locks took 148, 134, 165, 135, 95 and 101 seconds. Its own false tone was gone from the TX's log. In its place was a steady tone 19 to 20 kHz below its channel, 7 to 10 dB above the noise, which it followed again and again. The RX's tone was the same distance above.

**Fourth fix: a tone that never stops isn't a peer.**

- **It's a real signal.** With the boards locked and the RX quiet, the TX still heard it, and louder with more RX gain. It's at 2425.000 MHz, as near as we can measure. A clock in the board, the laptop or something nearby would fit. Which one isn't known.
- **Why it cost so much.** An RX on 0.1.45 can still get stuck on its own false tone. So the TX had to do all the finding, and the steady tone kept pulling it away, 2 to 3 seconds at a time.
- **Fix.** A peer's tone stops, as its "lost" comes next. If a tone is still in the same place when the board gets back from following it, that place is left out for 30 seconds.
- **Simulated,** slow mode, with that steady tone at the TX and an RX that can't find tones, 8 runs each: 32 to 350 seconds before, average 141, and 32 to 52 with the fix, average 38. With an RX that can find tones it hardly matters: 34 seconds on average before, 32 after, 6 runs each.
- **Nearly didn't fit.** The first version was 16 bytes too big for the chip's fast memory. The build for the chip caught it. There's none to spare there now.

**On real boards: no quicker.** On 27 December, 0.1.46 and 0.1.48 took turns on the TX, with 0.1.47 on the RX, in the same places. 0.1.48, with the third and fourth fixes, locked in under 2 minutes 8 times out of 12, 122 seconds on average, 198 at worst. 0.1.46, without them, did it 9 times out of 12, 109 on average, 144 at worst. So those fixes help on simulated boards, and not here.

- **What still goes wrong.** The TX often hears the RX's real tone early, once at 27 seconds, but misses the "lost" right behind it, and then follows noise. The simulation doesn't miss messages like that.
- **Tried, and left out:** comparing a tone with its neighbours, and calling sooner after two misses. Six locks with them took 97 to 156 seconds, and four without took 96 to 130.
- **The receive filter** ([33](#33-the-receive-filter-was-wide-open)) made it no quicker either. On 28 December, a test build of 0.1.49 took turns with the filter as it was and narrowed. Narrowed: 4 of 6 under 2 minutes, 111 seconds on average, 138 at worst. As before: 5 of 6, 100 on average, 124 at worst. Together, 9 of 12 took under 2 minutes, and all 12 under 2 and a half.
- **A clue.** In those 12, the TX heard the RX's tone within the first minute in 11, but nothing was read before about 58 seconds in any of them. That was a fault in the receiver, since found: see [34](#34-deaf-for-most-of-a-minute-after-every-start).

**With that fix on both boards,** both indoors, 10 first locks took 48 to 83 seconds. Two more faults, in [35](#35-the-first-answer-went-out-too-late) and [36](#36-false-tones-at-the-edges-of-the-search), were behind much of that.

**Still open.** How quick it is from further away. A peer within 1.4 kHz of a steady tone is harder to find while that place is left out. Why one restart took 153 seconds isn't known. Real Wi-Fi could hide the tone, which leaves the ordinary scan.

Commits: [`0ec9319`](https://github.com/ngentil/LoRat/commit/0ec9319), [`fb09ecc`](https://github.com/ngentil/LoRat/commit/fb09ecc) for the false tone, [`566e4d7`](https://github.com/ngentil/LoRat/commit/566e4d7) for the third fix, [`a75f622`](https://github.com/ngentil/LoRat/commit/a75f622) for the fourth

### 31. Long messages kept failing

**Problem.** Chat needs messages of up to 140 characters, so they're split into parts that fit. The first version sent full-length parts, and on simulated boards most of them either got through first time or failed all five tries. In slow mode one message was still going after 6 minutes. Every test until then had used short messages, on real boards too, so nothing had shown it.

**Why.** Three things, all from a part taking up to 14 seconds on air in slow mode, and 9 in normal:

- **Tries went out of date.** Every try of a message keeps the time slot it started in, and a board listens for this slot and the one either side. A slot is 10 seconds, so by the third long try nobody was listening for it.
- **The other board wasn't ready.** After a long message it has the next slots' patterns to work out, which takes a few seconds. The next part came sooner than that.
- **Both sides talked at once.** Two boards with long parts to send clashed, waited about the same time, and clashed again.

**Fix.** Only for chat:

- Each try goes in the slot it's sent in. That would be unsafe for a command, as it could be acted on twice. Each chat message has a number, so the board can tell a part it already has.
- A quiet gap before each part: 4 seconds in slow mode, 2.2 in normal.
- The boards take turns. After a part, the one that heard it can go first. After a clash, the TX does.

**How well it works,** on simulated boards: a 140-character message took 143 to 145 seconds in slow mode, with every part through first time in 4 tries, and about 30 in normal. With both sides sending one at the same moment, all of them arrived, once each and word for word, but the slowest took nearly 7 minutes in slow mode, and just over 1 in normal.

**On real boards,** by the TX's log, 26 December, 0.1.45 on both, slow mode: three short messages, one of 52 characters in 3 parts (54 seconds, all first try) and one of 140 all arrived, word for word. The 140 took about 4 minutes, with automatic power and gain on at the RX. The app could say "Not delivered" when its board was only busy sending, and took a few seconds to show a message. Both are fixed in the app, not tried on a phone yet.

**Still open.** Full-length messages from the TX, and both sides at once, on real boards. Other messages longer than about 20 bytes, such as raw data, still keep one slot for every try, so their later tries can fail the same way. Nothing in the app sends those now.

Commit: [`dab46df`](https://github.com/ngentil/LoRat/commit/dab46df)

### 32. The lock drops when the car drives off

**The test.** On 26 December, slow mode, 0.1.45 on both, 20 dBm on both. The TX was indoors at a desk. The RX was inside a car on a battery bank, with houses in between. The TX sent it a check every few seconds. Distances are straight lines off a map, so they're rough.

| Distance | Result |
|---|---|
| About 20 metres | 47 of 47 answered, 43 first try |
| About 50 to 60 metres | 32 of 33, 31 first try |
| About 60 metres, second time | 30 of 31, 24 first try |
| About 90 metres | No lock in about 2½ minutes |
| About 100 metres | Can't say: the RX was restarted too often to tell |
| About 180 metres | No lock. The TX heard the RX several times, but the RX never heard the TX |

So **about 60 metres, from inside a parked car.** It's one evening, one pair of boards and their own small antennas. It isn't a range test against ESP-NOW.

**Problem.** The lock dropped nearly every time the car drove off, four times in all. It went straight from clear to silent, with no fading first. The cause isn't known. After the drive home it took 308 seconds to lock again.

**The frequencies wander.** The offset between the boards went from about 16.7 to 22.4 kHz during the evening, as they warmed up and cooled down. After a restart it could be up to 5 kHz from where it was saved, which makes a lock slow to come back: 34 to 312 seconds.

**Standing still it's solid.** Afterwards, with the car parked about 20 metres away, 0.1.46 on the TX and 0.1.45 on the RX, 900 of 900 messages were answered in 29 rounds at different settings, 877 of them first try, with no drops:

- 0 dBm still worked, 25 of 25, either way round. So there's at least 20 dB in hand over that distance, by the maker's scale.
- Every gain from 35 to 70 worked there, though above 40 it was less clear. Two rooms apart, 50 lost the link ([29](#29-too-loud-not-too-quiet)).

**Seen on the way, and still open.**

- The RX's self test at start-up once said its message patterns didn't match the test vectors. It worked normally after that.
- On the RX's second USB socket, replies arrived with the start cut off.

**On foot, 29 December.** The same boards in slow mode, now on 0.1.55 (the TX on a test build of the same code), 20 dBm and gain 60. The TX was indoors, behind two walls and a garage door. The RX was carried in the open air on a battery bank, with houses in between. The TX sent a ping about every 6 seconds. Distances are straight lines off a map, give or take about 10 metres.

| Where | Pings answered | Tries missed |
|---|---|---|
| Up to about 100 metres, as the RX cooled ([49](#49-cold-air-moved-the-frequency)) | 25 | 28 |
| About 100 metres, once it had cooled | 17 | 3 |
| About 180 metres | 16 | 3 |
| About 250 metres | None | 37 |
| About 250 metres, with the RX held above the head | 11 | 27 |
| Walking home from about 130 metres | 31 | None |

- **So about 180 metres works, and 250 is the very edge,** with the boards' own small antennas.
- **It lost touch nine times by the TX's log,** and came back by itself every time: after 1, 2, 5, 25, 25, 39, 81, 178 and 240 seconds.
- **Moving doesn't always drop it.** It dropped both times the RX was carried on from a stop on the way out, and not once on the way home. On the way home the RX was held up high and the person carrying it faced the TX, so their body may have been in the way before. That's a guess, as the distance changed too.
- **The TX to RX way was the weak one.** The TX made about 236 tries, and by its own count the RX heard about 116.
- **Not a fair comparison with the 60 metres above.** That was from inside a car, with older firmware and less gain. And it isn't a range test against ESP-NOW.

**Next.** The same walk with the TX up high and clear of the walls, follow the offset as it wanders ([49](#49-cold-air-moved-the-frequency)), and try an external antenna.

### 33. The receive filter was wide open

**Problem.** The chip has a filter that keeps out what's either side of the channel. Its setting is a code from 0 to 63, and a bigger code is narrower. esp32-sdr-trx leaves it at 0, and LoRat kept that. By the library's own sum, a code of 0 passes about 88 MHz on our TX. LoRat's signal is about 0.06 MHz wide. So noise and Wi-Fi from the whole band went into the samples.

**How it was found.** By reading Espressif's compiled radio library. Its `phy_rx_band_set()` works the code out as (k + 8) × 19 ÷ MHz - 8, and never goes below 2. k is the code for a 19 MHz filter, which each chip works out for itself at start-up. On our TX it's 32.

**Fix.** LoRat now uses the code the chip worked out. There's also a test command to change it on a running board: see [the firmware's page](../firmware/README.md).

**On the TX,** on 28 December 2026: slow mode, both boards at 20 dBm and gain 40, the RX in a parked car about 20 metres away. The three settings took turns, four times over.

| Code | Passes, by the library's sum | Noise, against full scale | Clarity at the TX | Answered |
|---|---|---|---|---|
| 0, as before | About 88 MHz | -108 dB | 106, from 101 to 109 | 12 of 12 |
| **32, the chip's own** | About 19 MHz | -114 dB | 125, from 118 to 128 | 12 of 12 |
| 60, the narrowest | About 10 MHz | -114 dB | 125, from 113 to 128 | 12 of 12 |

Clarity is the SNR score, out of about 128. It isn't a measured SNR.

**A wrong turn first.** The library's gain table has a coarse stage of 9 steps and a fine one. At gain 40 the coarse one is only on step 5, so turning it up looked like the way to hear better. It made things worse: clarity fell from about 103 at gain 40 to 77 at 49, and 52 at 67.

**Still open.**

- Only the TX has it so far, so only one direction has improved.
- At gain 60 the filter made no difference to clarity: about 58 with any of the three. That was the fault in [43](#43-a-strong-signal-was-read-worse-than-a-faint-one).
- Whether it adds range. That needs a walk.

Commit: [`da9eb8e`](https://github.com/ngentil/LoRat/commit/da9eb8e)

### 34. Deaf for most of a minute after every start

**Problem.** After a start or a restart, a board in slow mode couldn't read any message for about 42 to 52 seconds. It could still hear a steady tone, as that has its own detector. So in a first lock it heard its peer's tone, tuned to it, and then missed the "lost" behind it.

**Cause.** The receiver ranks each spot by how loud it is against how loud it usually is. It took "usual" from the first 8 ticks of its clock, about 17 ms, and creeps after that. On a real board the clock has been going for about a second before the radio starts, so those ticks had gone. "Usual" started from 0, everything looked as loud as can be, and nothing stood out until it had crept all the way up.

**Why the tests missed it.** The simulated boards' radios were on from the first tick.

**Fix.** "Usual" now comes from the first 8 spectrums that are really heard, however late they come. A new test starts the radio 1.2 seconds late, in both modes. The old code fails it and the new code passes. All 76 checks passed.

**On the TX,** on 28 December 2026, with test builds that kept the best "lost" score after each tone. Slow mode, 20 dBm, gain 40, the RX on 0.1.47 in a parked car about 20 metres away:

| | Without the fix | With it, on the TX only |
|---|---|---|
| First locks | 5 | 8 |
| Best score in the first 40 seconds | 0, when noise alone gives thousands | Never 0 |
| The RX's real tone heard, and the "lost" behind it read | 5 of 14 | 9 of 9 |
| First session | 57 to 93 s, 79 on average | 25 to 112 s, 55 on average |
| Full lock | 81 to 124 s, 110 on average | 69 to 144 s, 102 on average |

**Still open.**

- How much of the gain below is the fix. The RX had also moved closer.
- The TX still followed about 6 false tones in each first lock, all of them more than 40 kHz off, at 2.4 seconds each. That's [36](#36-false-tones-at-the-edges-of-the-search).
- **Tried, and left out:** judging each tone against its neighbours, not the whole band. In simulation it was quicker 3 times out of 3. On the TX, eight more locks with it took 63 to 163 seconds, 93 on average, and it followed 58 false tones, against 48 without. The start-up fix was in those too, and "lost" was read after all 7 real tones that were recorded. It couldn't have worked alone: see [36](#36-false-tones-at-the-edges-of-the-search).

**On both boards,** later that day, with 0.1.50 and the RX brought indoors: 10 first locks took 48 to 83 seconds, 62 on average. The "lost" behind the RX's real tone was read all 10 times. The RX's tone was about 30 dB above the noise there, up from 13 to 17 dB in the car.

Commit: [`c8a8729`](https://github.com/ngentil/LoRat/commit/c8a8729)

### 35. The first answer went out too late

**Problem.** In a first lock on real boards, one board answered the other's "lost", and the other kept calling. In 10 locks the TX sent about 24 answers to "lost" where 10 should have done. On simulated boards the first answer always got through.

**Cause.** When a board hears its peer for the first time, it saves how far off the peer's frequency is. Writing to flash stops the board for tens of milliseconds. That came just as the answer was due, 90 ms after the "lost" ended. The answer went out about 30 ms late, and a board only listens for one at one moment. A test build that logged each call and answer showed it: the 2 answers that failed were both the first after finding the peer, and both late. The other 4 were on time, and worked.

**Why the tests missed it.** Simulated boards don't stop while they save.

**Fix.** The save waits until nothing is being sent or read. A new test tries to save while an answer is waiting: the old code fails it. The board's first guess at how long the transmitter takes to get ready is also 40 ms now, not 33, as real ones take 36 to 37. That had made the first send after every start late, which did no harm.

**On the TX only,** on 28 December 2026, both indoors, slow mode, 20 dBm, gain 40:

| First locks | How many | Time | Average |
|---|---|---|---|
| 0.1.50 on both boards | 10 | 48 to 83 s | 62 s |
| With this fix on the TX | 8 | 29 to 73 s | 41 s |
| With this one and [36](#36-false-tones-at-the-edges-of-the-search) on the TX | 10 | 28 to 56 s | 38 s |

The TX's first answer was used in all 18 of the locks with the fix.

**Still open.** The RX has the same fault until it's updated. In the slower locks the TX called it several times before it could read an answer. Next: both fixes on both boards.

Commit: [`69e7bd6`](https://github.com/ngentil/LoRat/commit/69e7bd6)

### 36. False tones at the edges of the search

**Problem.** Looking for its peer, the TX kept following tones that weren't there, nearly all of them 41 to 48.5 kHz off, at 2.4 seconds each. The RX's real tone was at least 13 dB above the noise, and the false ones 2 to 6.

**Cause.** The radio adds a small steady offset (DC) to all it hears. LoRat keeps that 62.5 kHz below the middle, out of the way. But by then the sample rate is down to 117 kHz, so it folds round to 54.7 kHz above the middle, just past the top of the search, and leaks in there. Slow noise around the offset does the same at the bottom. The offset on the real TX changed at each restart. While it was searching it was about 2 to 15 steps, against about 1 for the noise.

**Why the tests missed it.** The simulated radio had an offset of about 3 steps. And the test for false tones hardly tested slow mode: a board told to keep quiet waited for ever to send, and stopped looking.

**Fix.** Before looking for a tone, the receiver works out how much of the offset is in what it heard, and takes it off. Then it judges each place against its own neighbours, not the whole band. Neither depends on the pattern. The test now has a bigger offset, and quiet boards go on looking. With an offset of 14 the old code follows 48 false tones in slow mode, and the new code none. All 78 checks passed.

**On the TX only,** in the 10 locks in the last row above: no tone was followed at the edges, where nearly all of them had been. In the 10 locks before, on 0.1.50, there were 17. The RX's real tone was heard, and followed, every time.

**Still open.** The TX now follows a weak tone at about -18 kHz, 5 times in those 10 locks, at 1.3 to 1.8 dB. It may be the steady one seen near the TX before ([30](#30-a-first-lock-took-nearly-11-minutes)). The slowest lock took 56 seconds with no false tones at all. The RX still has the old code. And slow noise much bigger than was measured still gets through at the bottom edge, in simulation.

**On both boards,** 0.1.51, indoors: 10 first locks took 22 to 67 seconds, 38 on average. That's the same as with the fixes on the TX only, so something else was taking the time: see [37](#37-both-boards-called-at-once).

Commit: [`69e7bd6`](https://github.com/ngentil/LoRat/commit/69e7bd6)

### 37. Both boards called at once

**Problem.** With the fixes for [35](#35-the-first-answer-went-out-too-late) and [36](#36-false-tones-at-the-edges-of-the-search) on both boards, a first lock still took 38 seconds on average. One call and its answer take about 8.

**Cause.** Four things, seen in the TX's log and in simulation:

- **Two boards started together called together.** Neither can hear while it sends, so the first call from each was always lost.
- **Every second call asked for the old kind of answer,** the one firmware before 0.1.44 gives. A board that hasn't heard its peer yet can't read that, so the call was wasted.
- **The first message waited 4 seconds** after a new session, for the other board to work out its patterns ([6](#6-new-sessions-threw-themselves-away)).
- **After one board restarted, the other could be part way through a check-in** from the old session. The two went on talking over each other until both gave up. One simulated relock took 40 seconds this way.

**Fix.**

- The RX calls straight away and calls often. The TX listens for longer than a call takes before it makes one of its own, or for less if it has met its RX before.
- The old kind of call isn't sent any more. It's still answered, so older firmware can still lock.
- The patterns a new session needs first are worked out first. So the first message waits 1 second in slow mode, and 2 in normal.
- A board drops an old check-in when its peer starts a new session.

**In simulation,** slow mode, 18.5 kHz apart:

- **First lock, clear signal:** about 10 seconds, down from 29.
- **First lock, weak signal (3 dB):** about 28 seconds, down from 41. The slowest of 8 took 71.
- **Relock after the RX restarts:** about 9 seconds in 4 tries of 5, down from about 13. The other took 26.
- **Relock after the TX restarts:** about 11 seconds, down from about 13.
- **Relock after both lose the signal:** 24 seconds on average, slowest 37. That's no better than before.

**On real boards,** with it on the TX only and 0.1.51 on the RX: the first version took 18 to 73 seconds, 39 on average over 8 first locks, which is no quicker. The version described here took 16 to 37 seconds, 24 on average, but that's only 5 locks. A simulated pair with only the TX updated is slow when the signal is weak, so the RX needs it too.

**On both real boards,** 0.1.52, indoors: 11 to 42 seconds, 19 on average over 10 first locks. That's half the 38 it took before. Two of the restarts asked for between those tries never happened: one was refused and one got no answer. Why isn't known.

**Commit:** [`fffc3ab`](https://github.com/ngentil/LoRat/commit/fffc3ab).

**What didn't work.** A wait of 0.3 seconds before the first message looked best at first. But in normal mode, with a weak signal and the boards 30 kHz apart, some pairs didn't meet in 15 minutes. At 2 seconds all 6 met within 23. A shorter tone in front of each call saved time too, but was missed more often.

**A test that relied on luck.** Two quiet boards must not follow false tones, and the test allowed none in 90 seconds. Noise alone makes about one in 10 minutes: 3 in 24 minutes with the old code, 2 with the new. The test now allows one.

### 38. A board could restart itself just after starting

**Problem.** With quicker calls, the TX restarted by itself about 8 seconds after a start, twice in two tries.

**Cause.** A watchdog restarts a board that hangs while starting. It allows 8 seconds, and turns off once the board has listened for 5. An answer in slow mode takes about 3.4 seconds to send. If one began just before the 5 seconds were up, the watchdog ran out while it was still sending. The board then thought that resting its cores had hung, and left that out. Releases up to 0.1.51 have the same fault, but rarely answer that early.

**Fix.** The watchdog starts its count again before each send. No restart like it was seen in the 13 first locks timed after that.

**Found on the way.** The start-up check of the message patterns said they were wrong after most restarts. They weren't. It ran in memory that the radio was already writing to. It now runs before the radio starts, and passes on the TX.

**Commit:** [`fffc3ab`](https://github.com/ngentil/LoRat/commit/fffc3ab).

### 39. Switching the radio took too long

**Problem.** Going from listening to sending took about 36 ms, and going back took about 21. A board is deaf for all of it, on every message.

**Cause.** Each time the radio changes frequency, it tries all 512 settings of its tuner to find the ones that hold. That takes about 17 ms, and one message needs three of them. The answer hardly ever changes.

**Fix.** The board remembers the tuner setting for the last four frequencies. It searches again after 2 minutes, because the best setting moves with temperature, or if the tuner says it isn't holding.

**On a real board,** the TX: 36 ms down to 0.8 to send, and 21.5 down to 3.7 to listen again. Messages were sent on time and check-ins went on being answered. Once every 2 minutes or so, one message still takes the old time.

Commit: [`670d20b`](https://github.com/ngentil/LoRat/commit/670d20b)

### 40. A lost lock started again from nothing

**Problem.** After five tries with no answer, a board threw its session away. Getting back in touch then took a whole new session, even if the signal had only gone for a few seconds.

**Fix.** The board keeps the session for up to 10 minutes and goes on trying with it, which takes a far shorter message. The RX tries more often than the TX, so they don't talk over each other. Every fifth try is the old "lost" call, in case the other board has restarted. After 10 minutes it starts again as before.

**In simulation,** slow mode, 18.5 kHz apart, both boards losing the signal for a while:

- **Clear signal:** back in 12 seconds on average, slowest 25. Before: 21, slowest 42. 12 tries each.
- **Weak signal (2 dB):** back in 21 seconds on average, slowest 76. Before: about 76, slowest 146. 12 tries with the fix and 8 without, as the slower runs hit the test's time limit.
- **With only one board updated,** they still find each other. The attack, power cut and restart tests pass.

**On real boards,** with it on the TX only. The TX was made deaf by tuning its receiver 3 MHz away until the lock dropped, then put back:

- **With the fix:** 4, 6, 9 and 14 seconds.
- **Without it:** 8, 12, 12, 14 and 15 seconds.

That's too few to be sure of, and only one side lost its signal. It hasn't been tried on both boards, or with a board really going out of range. This brings a lock back sooner. It doesn't stop it dropping.

Commit: [`670d20b`](https://github.com/ngentil/LoRat/commit/670d20b)

### 41. The radio sometimes didn't start

**Problem.** A test build with [39](#39-switching-the-radio-took-too-long) and [40](#40-a-lost-lock-started-again-from-nothing) in it left the radio off after 16 of 36 restarts. The board answered over USB, but sent and heard nothing until it was restarted again.

**Cause.** The radio's tuner didn't hold the first time it was set, straight after the start-up calibration. The code tried once and gave up. It depends on the exact build: adding a line anywhere else made it go away. Release 0.1.52 didn't do it in 39 restarts. Why the first try fails isn't known.

**Fix.** It tries up to five times.

**How it was checked.** The retry was patched into the failing build without moving anything else. The first try failed in 10 of 20 starts, and the second worked every time. Without the patch, the same build failed 6 of 15.

Commit: [`670d20b`](https://github.com/ngentil/LoRat/commit/670d20b)

### 42. A cheap charger spoiled the signal

**Problem.** The TX heard the RX far less clearly after the RX was hung up in a new place.

**Cause.** The RX's USB charger, or its cable and the mains wiring behind it. In the same spot, with 35 readings each over 15 minutes, the middle clarity score was 92 on a battery bank and 48 on the charger. An earlier run on the charger gave 47.

**In doubt.** The next day we found that the receiver gave *strong* signals a low score ([43](#43-a-strong-signal-was-read-worse-than-a-faint-one)). So a lower score here may have meant a stronger signal, not a spoiled one. It needs measuring again with that fixed.

### 43. A strong signal was read worse than a faint one

**Problem.** With both boards on 0.1.53, in slow mode at 20 dBm and gain 40, two rooms apart, the TX's log showed 57 answers missed, 39 read and 5 drops over two 10 minute stretches. With its RX gain at the very lowest, it missed 9, read 44 and had no drops. Later that night, at the usual gain, it read none of 12.

**The first idea was wrong.** It looked like the radio was overloaded. So a test build recorded what the converter gives while an answer was coming in. Nothing was clipped: the signal used about 25 steps out of 512 at gain 60. And the more gain, the *cleaner* the signal was.

**Cause.** The receiver keeps how loud each spot is, against its usual level, in 8 bits. In slow mode that stopped at 12 dB over, and in normal mode at 24. A strong tone went past the top, and so did the spots beside it, as some of every tone spills over. They all got the same number, and a tie counts against the right spot. So the stronger the signal, the more spots tied with it.

**Why the tests missed it.** They looked at how faint a signal could be read. Nobody had tried sending messages with a strong one. The project's checks do that now.

**Fix.** The numbers get coarser as they get louder, so they now reach about 55 dB over before they stop. Loudness still only decides the order, and nothing looks at which spots are expected, so the odds of a false trigger are the same. The S3's fast version gives the same answers as the plain one, for 1.5% more work.

**In simulation,** slow mode:

- **Messages at 50 dB:** none read before, all with the fix. At 3 and 10 dB it's the same as before.
- **First lock at 35 dB:** 10.5 seconds on average, down from 15.5. At 60 dB it never locked within 10 minutes, and now takes 10.5.
- **Relock after one board restarts, at 35 dB:** 9 seconds on average, down from 40.

**On a real board,** with the fix on the TX only and nothing moved, minutes apart:

| TX's RX gain | Answers read before | With the fix | Clarity with the fix |
|---|---|---|---|
| Coarse stage at its lowest | 7 of 8 | 5 of 7 | 83 |
| 40, the usual | 0 of 12 | 6 of 7 | 117 |
| 60 | 0 of 12 | 6 of 6 | 128 |

A longer run with the fix read 18 at each gain from 40 to 70, and missed 3 to 7. The RX, still without the fix, will have caused some of those.

**First locks are no quicker yet.** With the fix on the TX only, at gain 60, ten first locks from scratch took 13 to 46 seconds, 22 on average. Five before that, at gain 40, took 13 to 20. The ten before the fix averaged 19. The TX heard the RX about 9 seconds in every time, but the RX often missed its first answers, and each miss costs about 6 seconds. A simulated pair with the fix on the TX only does the same: 10, 17 or 22 seconds. With it on both, each takes 10 to 11.

**More gain does help.** With the RX turned down to 0 dBm, the TX's converter showed how far the tone stood out from the noise either side of it:

- **Gain 40:** 22 dB
- **Gain 50:** 31 dB
- **Gain 60:** 39 dB
- **Gain 70:** 40 dB

So the usual gain is now 60. That's about 17 dB better than 40 at hearing a faint signal, on one board and in one place. Whether it adds range needs a walk.

**It held overnight.** With the fix on the TX only, and the RX's gain at 20 to get round the fault, the TX's log for 29 December shows no drops from 02:53 to 07:04. It read 567 check-ins and missed 12, so 98% got through. The boards weren't moved.

**Still open.** The RX needs it too. A board without the fix shouldn't be set above 40.

Commit: [`5295817`](https://github.com/ngentil/LoRat/commit/5295817)

### 44. Old recordings could still work

**Problem.** A security review by another AI tool said that a recorded command could be made to work again. We wrote our own test, and it was right. Firmware up to the version after 0.1.53 has this fault. Nobody is known to have used it.

**Cause.** When a board loses the time it sends "lost" with 4 random bytes, and only those bytes went into the session key ([10](#10-old-recordings-after-a-power-cut)). So playing back an old "lost" made the other board bring the old session back, with its list of used messages wiped. A command recorded in that session then worked a second time. It could also knock a locked pair apart. The protocol said a board keeps its old session until a message arrives in the new one, but the firmware didn't do that.

**Fix.**

- **Both boards put in random bytes,** so an old "lost" always makes a new session.
- **A "lost" to a locked board is only a trial.** If no message arrives in the new session, the board goes back to the old one, with no drop.
- **The session ends if the time slots go backwards,** which happens about every 46 days, or when a phone sets the time back.
- **A peer's frequency is only saved while it's locked,** and at most every 10 minutes. Before that, playbacks at other frequencies could wear out the flash.

**In simulation:** the test that worked on the old firmware fails on the new, in normal and slow mode, from many random starts. It's now one of the project's checks. A first lock in slow mode takes 12.2 seconds on average, up from 10.6, as the answer is longer.

**Both boards must be updated together.** One with the fix and one without can't lock.

**A second review** of the fix, by the same AI tool, couldn't make an old command work again in simulation, in normal or slow mode, with power cuts on either board or both. We ran its tests here with other random seeds and got the same. It did find ways to break a lock: see [48](#48-old-recordings-could-break-a-lock).

**On real boards,** 0.1.55 on both, slow mode, gain 60, indoors: ten first locks from scratch by the TX's log on 29 December took 13 to 15 seconds, 14.8 on average. That's the quickest so far, down from 19 on average.

**Found on the way.** Just after a lock, a board's clock is only roughly right. Putting it right could take it back over the edge of a slot, and then its next message looked older than the last and all five tries were ignored. A board now never uses an earlier slot than the last one it sent in.

**Still open.** Every board holds the group key, so anyone who gets into one board can work out the keys of the others. The keys can also be read from a board's flash. And nobody has tried playing recordings back to real boards. **Don't use LoRat for a gate, a lock or anything that matters yet.**

Commit: [`e303411`](https://github.com/ngentil/LoRat/commit/e303411)

### 45. A kept session was thrown away at once

**Problem.** In simulation, a few locks took a minute or more to come back after the signal was lost.

**Cause.** A board keeps its session for 10 minutes after a drop ([40](#40-a-lost-lock-started-again-from-nothing)). The time of the drop could be a millisecond ahead of the clock it was checked against. The sum then came out as about 49 days, so one board threw its session away at once. The other went on sending pings that it couldn't read.

**Fix.** The two times are compared in a way that allows for either being ahead.

**In simulation,** slow mode, 60 relocks each: 9.9 seconds on average and 27 at worst. Before, it was 13.6 and 60. Whether it ever happened on a real board isn't known, as the clocks there should be the other way round.

Commit: [`e303411`](https://github.com/ngentil/LoRat/commit/e303411)

### 46. Both boards tried again at the same moment

**Problem.** If both boards sent a message at once, their tries could go on clashing. In slow mode at 10 dB, simulated boards answered 119 of 144 and dropped the lock 26 times.

**Cause.** The random waits between tries were shorter than a message, so both often started again together.

**Fix.** The RX waits long enough to leave its TX a turn. Now 144 of 144 are answered, with no drops. How often real boards clash isn't known.

Commit: [`e303411`](https://github.com/ngentil/LoRat/commit/e303411)

### 47. The RSSI doesn't follow the power

**Problem.** On real boards the RSSI read about -95 dBm whatever the power.

**What we thought.** By the code, the level was taken once the message had ended, when there was only noise left. So it was changed to the loudest level while the message was coming in.

**On real boards it still doesn't follow.** On 29 December, with that change on both boards, the RX's power was turned down from 20 to 10 and then 0 dBm. The TX read -80, -80, then -80 to -86.

**Likely cause.** By the code, the level is the peak of everything the radio picks up, not only LoRat's tones, so noise and other radios can set it. It also moves in steps of 6 dB. It should be measured from LoRat's own spots.

Every message was still answered on the first try at the lowest setting, two rooms apart. So the SNR is the one to go by for now, though it stops at 64 dB.

Commit: [`e303411`](https://github.com/ngentil/LoRat/commit/e303411)

### 48. Old recordings could break a lock

**Problem.** The second security review found that a stranger with no key can still get in the way by playing recordings back. None of these made a board act on anything. We ran them again and found the last one was worse than the review said. In simulation, with 0.1.55:

- **A message played back off frequency.** A locked board followed it, a step at a time, and then couldn't hear its real peer for 42 to 135 seconds.
- **Four old "lost"s in a row.** They got past the limit of three trials and put the pair in different sessions, for about 6 to 12 seconds.
- **An old "lost" every 7 seconds.** Only 8 to 10 of 18 commands were answered.
- **An old "lost" every 2.5 seconds, off to one side, during a first lock.** 2 of 12 first locks hadn't happened after 400 seconds.

**Fix.** A board now checks that a message is new before it follows it, limits how long a trial can go on, and takes no notice of "lost" for a while once one has turned out to be false. [The protocol](PROTOCOL.md#lost-clocks) has the rules.

**In simulation, with the fix,** normal mode:

- The message off frequency moves nothing, and the next command is answered in about a second.
- Four "lost"s leave the pair in its own session.
- 12 of 18 commands are answered under the "lost" every 7 seconds.
- Every first lock under attack happened, in 7 to 37 seconds. That's often slower than before, but it no longer gets stuck.
- In slow mode every one happened too, but one set of three took 117 seconds on average, against 18 with no attack.

**What didn't work.** Several versions stopped the attacks but made real relocks slower with a weak signal: 48 seconds against 22 when the TX had restarted. The RX was asking with pings whether its old session was still good, and a board can't hear while it sends, so it talked over the TX's real calls. It now listens first. In 45 relocks the final version took the same 22 seconds as before.

A real board also showed us something the simulation had left out: its frequency moved 2.7 kHz when it restarted. The simulation can do that now.

The first build for the chip didn't fit: the compiler had merged a function that belongs in flash into one that has to be in fast memory. It's kept apart now.

**Still open.** Playing "lost" back can still make a board miss messages for a few seconds at a time, much like jamming. This isn't on a real board yet. It doesn't change what's sent, so a board with it should lock with 0.1.55.

Commit: [`47b7780`](https://github.com/ngentil/LoRat/commit/47b7780)

### 49. Cold air moved the frequency

**Problem.** On the walk of 29 December ([32](#32-the-lock-drops-when-the-car-drives-off)), the RX went from a warm room into the night air. The offset between the boards moved from 21.5 to 30.7 kHz in about three minutes, by up to 3.7 kHz in 26 seconds. The lock dropped twice in that time, with the RX about 100 metres away. Once the offset settled, 17 pings were answered there with 3 tries missed.

**Cause.** The RX's crystal, most likely. By its own report the chip went from 46 °C to 26 °C. A board looks for an answer up to 1.4 kHz from where the last one was. Boards that have nothing to say check in about twice a minute, and by then the peer can have moved further than that.

**In simulation,** slow mode at 15 dB, with an offset that moves about as fast and only check-ins to follow it by, 10 runs each:

- **0.1.55:** the lock was lost in all 10, for 53 seconds out of 300 on average.
- **0.1.56:** lost in all 10, for 64 seconds on average. The fix in [48](#48-old-recordings-could-break-a-lock) lets a locked board follow by only 0.9 kHz a message, so it's worse here.
- **With no change in temperature:** neither lost it, in 10 runs each.

**Fix.** When a peer's frequency moves, a board checks in three times as often. If answers don't come, some tries look for them either side of the usual place. It may also move further towards a message than 0.1.56 let it, the longer it is since the last one. [The protocol](PROTOCOL.md#check-ins-and-getting-a-lock-back) has the rules.

**In simulation, with the fix:** the same 10 cold walks lost the lock in none. With no change in temperature it does no harm, even with a signal so weak that most tries miss.

**What didn't work.**

- **Looking either side without checking in more often.** The lock still dropped in both runs tried.
- **Keeping 0.1.56's limit of 0.9 kHz a message.** The lock was lost in 4 of 10. The RX heard the TX, but wasn't allowed to follow far enough, and couldn't hear the next one.
- **Looking either side after any two misses.** Just after a first lock, tries can miss for other reasons, and then good answers were missed too. A peer that was heard a moment ago can't have drifted far, so now it waits.
- **Letting a message move a board 1.8 kHz at any time.** Someone could jam a few real messages and play them back somewhere else, and the pair took 22 to 107 seconds to find each other again. The limit now depends on the time since the last message, and the board remembers where its peer was before. Four of those in a row now cost about a second in normal mode, and 23 to 34 in slow. That's still slower than 0.1.56, at 2 to 4.

**Still open.** It's on the TX only, and hasn't been out in the cold. The boards now log their temperature and frequency day and night, and [the spreadsheets](https://github.com/ngentil/LoRat/tree/data) are updated about once a day. That should show how much of the drift really is temperature. Whether this is part of why the lock drops when a car drives off isn't known either.

### 50. Clear calls, but the answers weren't read

**Problem.** Late in the same walk the lock took 240 seconds to come back. In the last two and a half minutes of that, the TX heard the RX call "lost" six times, all clearly, with an SNR score of 78 to 126 out of 128. It answered each one. The RX didn't use the first five answers.

**Cause.** There's a real fault that fits, but it can't be proven, as the RX's own figures weren't saved. A board that calls "lost" can ask for the answer to be moved to its own frequency, and an answer can be moved by 29.3 kHz at most. If the boards were further apart than that, the answer wasn't moved at all. Each board went by its own figure for the offset. So if one thought they were just inside the limit and the other just past it, the answer went to one place and was listened for in another, every time. On the walk the offset had just been past 29.3 kHz, and was coming back.

**In simulation,** slow mode at 5 dB, before the fix:

- **28.0 kHz apart, and the RX believes 30.5:** not back in 10 minutes.
- **31.0 kHz apart, and the RX believes 28.8:** back in 48 and 196 seconds.
- **31.0 kHz apart, both right, and the RX restarts:** 92 seconds.

**Fix.** An answer is now moved as far as it can be, even when that isn't all the way, and the board that asked listens where that would land. Close to the limit, every other call also listens 2.3 kHz further on. A board that hears a "lost" from a peer that far off may also call back, which doesn't depend on the figures.

**In simulation, with the fix:** 16 to 49 seconds, 2 to 59, and 18 to 52, in that order. Boards closer together relock as quickly as before. All 102 checks pass, and it stands up to recorded calls as well as the last version.

**What didn't work.**

- **Taking turns between the two places** near the limit. A pair that agreed took 43 seconds instead of about 16, and one 31 kHz apart took 205.
- **My first test of it.** It gave the RX the wrong sign, so it believed -29.8 kHz when it was +28.0. Those results were thrown away and done again.

**Update both boards.** Past 29.3 kHz a board with the fix and one without can't read each other's moved answers.

**Still open.** The fix is on both boards since 30 December, but hasn't had a walk. The next walk's figures will be saved by each board itself: see the [black box](../firmware/README.md#the-black-box).

### 51. Faint signals were rounded away

**Problem.** Close to the edge of its range, the simulated receiver needed a signal about 2 dB stronger than the sums said it should.

**Cause.** The chip takes 16 million samples a second and adds them up into 250,000. Adding them up gives finer steps than the radio's own, and then the last four bits were dropped. That left noise only a step or two high, so a faint signal was partly lost to rounding. The setting had been there since the first version of the sample feed, with no reason written down.

**Fix.** Only one bit is dropped now, so samples are eight times finer. The loudest possible signal still fits, with half the scale to spare. The way the boards talk hasn't changed, it's no more work for the chip, and a board with the fix works with one without. The signal strength readings are corrected to match.

**In simulation,** slow mode, with noise as low as a real board's:

- **Pings read at the edge (0 dB), between two half spots:** 63 of 89, up from 21 of 69. A radio with perfect samples read 68 of 95.
- **The same, right on a half spot:** 78 of 97, up from 36 of 79. The perfect one read 97 of 106. That's 12 points short, and the pass mark was 10.
- **Ten walks with a weak signal:** the boards locked in all ten, up from five. They had 3 drops of 2 seconds each, against 13 in the five that locked before.

All 102 checks pass.

**On real boards,** it's been on the TX since the morning of 30 December. The TX locked again in 10 seconds. In the 48 minutes after, it read 138 answers and missed 8, with no drops. In 45 minutes on the old code that morning, it read 124 and missed 10. So it does no harm, but two boards this close can't show whether it adds range.

**What didn't work.**

- **Keeping the bits one step later,** where the sample rate changes. It helped about half as much, as the rounding had already been done.
- **The first build on the TX.** It changed the setting, but the chip's own fast version of that step (`sdr/dsp_fast.S`) has the number built in, so nothing was gained. The signal strength read 18 dB too low, which gave it away. The two are now changed together, and `tools/dsp_check.sh` fails if they differ.

It's been on both boards since the evening of 30 December, with 0.1.59.

**Still open.** The rest of the gap seems to come from the radio's own steady offset (DC) leaking into the spots. And it needs a walk with the fix on both boards.

### 52. An RX had to be fetched to be updated

**Problem.** New firmware only went in by USB. An RX up a pole or in a shed had to be fetched every time. Sending all of it over LoRat, about 180 KB, would take half a day or more.

**What was built.**

- **Only the changes are sent.** From 0.1.58 to 0.1.59 that's 2,665 bytes. A bigger step, from 0.1.55 to 0.1.58, is 26,750. The phone or a PC works them out, and the RX puts its new firmware together from them and its old one.
- **Only a TX can start one.** It tests the signal first, and won't start under an SNR score of 40. If the signal is good enough, both boards agree to go to normal mode, test that too, then give an estimate of the time left. Both go back to slow mode afterwards, or if they lose each other.
- **Room for two firmwares.** The new one is written beside the old one, checked with SHA-256, then started on trial. If the RX can't find its TX again within 10 minutes, or crashes, it goes back to the old one by itself.

How it works byte by byte is in [the protocol](PROTOCOL.md#updating-an-rx).

**Simulated.** 97 updates between two simulated boards. With a good signal all 10 arrived, and so did all of those with a 3 minute blackout, a lost answer at the worst moment, or the RX's power cut half way. When normal mode didn't work, or the update was for another version, nothing was changed. From a signal of 4 dB up, 24 of 24 arrived. From 3 dB down, 0 of 24 did, and the signal test's limit is set between them. In every run both boards ended in slow mode and locked again, within 52 seconds.

**In an emulator,** with the real startup program: firmware that's never confirmed, crashes, is half written or has one wrong bit always ended with the old one running.

**On real boards, first in parts.** Both boards on 0.1.59 were put in normal mode by hand on 30 December, close together: 30 of 30 pings, 12 of 12 medium messages and 15 of 15 long ones were answered at the first try. A long one took 9.3 seconds, so 2,665 bytes should take about 9 minutes. A test build on the TX tested the signal, asked an RX that's too old for this, was told so, and stopped without dropping the lock.

**On real boards, all of it, once.** On 31 December an RX running from a battery bank went from 0.1.60 to 0.1.61 over LoRat, by the boards' logs. The 11,821 bytes of changes took 43 minutes from the signal test to the new firmware being confirmed. The TX's first estimate, 3 minutes in, was 46 and a half minutes more. 201 pieces took 204 tries, and the lock never dropped until the RX restarted. It locked again by itself inside a minute, said it was on build 61, and had kept its power, gain and mode. It was sent from a PC with `tools/update_rx.py`: the app's own page for it hasn't been used on real boards. The boards were close together with a strong signal, so a weak one, and going back to the old firmware, are still only simulated.

**Found on the way.**

- **The start-up notes could lock a board out.** A board that fails to start leaves out the part that failed. With two firmwares, the old one would have read the new one's notes and left out its own radio. Each now only believes its own ([start.c](../firmware/src/start.c)).
- **The web flasher and the PC one knew a LoRat board by its exact flash layout.** With the new layout, every older board would only have been offered a wipe. They know the old one too now.
- **The startup program in the repo says the flash is 2 MB.** It's put right when the release is made. Written as it is, the board doesn't start. The installers take it from the release.

**What it can't do.** Every board needs one more update by USB first, to make room. It keeps the settings, and can lose power between any two parts, but not in the middle of one: then it needs USB again. An RX that restarts part way starts the update from the beginning. And the update is only protected by the pair's shared key, so whoever has the TX can update its RXs.

### 53. A nap that didn't end

**Problem.** In the emulator, about one start in a hundred stopped half way, on the released firmware too.

**Cause.** A core with nothing to do sets its own timer and sleeps for a moment ([`sdr/rest.h`](../firmware/sdr/rest.h)). If the time had already gone by when the timer was set, it didn't go off until the count came round again, about 18 seconds later. On a busy PC the emulator can stall right there.

**Fix.** It looks at the clock again after setting the timer, and doesn't sleep if it's late.

**In the emulator,** sleeping over and over: the old one stuck after about 7,000 and 97,000 naps. The new one did 470,000 and 495,000 and was still going when the time was up.

**On a real TX,** 25 minutes with the fix: no drops, no lost samples, and core 0 no busier, at 42%.

On a real board the gap is a few instructions, against naps of 5 µs and up, so it may never have happened. We don't claim it explains any lost lock.

### 54. Missed messages come in bunches

**What happened.** Two locked boards miss some answers, and it changes with the hour. Over 30 and 31 December the TX's log had 4,680 answers read and 311 missed: 1 to 3% missed from midnight to 7 AM, and 10 to 15% in some hours of the day. The misses aren't spread out. In 24 turns of 4 minutes on 31 December, six turns had 51 of the 68 misses, and most of the others had one or none.

**Ruled out, by the boards' logs.**

- **The TX getting hot.** It's hotter after a miss because it sends again. Its temperature before a miss makes no difference.
- **The gap between the boards' frequencies, how busy the computer is, and the number of Wi-Fi networks near the TX.** No pattern in any of them.
- **The firmware that brought updates over LoRat.** Misses went up on the evening it was installed, but the RX had also been moved. The TX was swapped between old and new in 12 shuffled pairs of turns, with the RX left alone. The old one missed 42 of 743 tries (5.7%), and the new one 26 of 736 (3.5%). Each was worse in five pairs, and two were even.

**What's left.** Noise in the band near the RX that comes and goes, such as Wi-Fi or a microwave oven. It fits, but it isn't shown: no board was recording the noise.

**What was done.** Each board now works out how loud the band usually is around it, and how often the whole band jumps by 3 dB or more. It's in the board's numbers, in the reports an RX sends, and in the black box. The receiver itself isn't changed.

The first try was wrong on a real board. It took the other board's own signal for noise, and read up to 12 dB too high, with bursts of up to 54%. The simulated signal had been too weak to show that. Any 5 seconds with a message in it is now left out, so a board that's talking all the time has no reading.

**How far it's checked.**

- Simulated: twice the noise reads 6.0 dB higher, a tone isn't taken for a burst, and bursts 10% of the time read as 13%
- Board: on the TX through a quiet hour at night, 119 readings of the background were within 1 dB of each other. Bursts read 2 to 3% at rest. Two of the 119 read 6%, just over the 5% set as the pass mark, so only a clear rise means anything
- Not done: comparing it with the misses near the RX, which is where it's needed. The RX has had it since the morning of 31 December

### 12. App and build faults

| Problem | Fix | Commit |
|---|---|---|
| An update of the RX stopped when the board didn't answer in time. The app then only offered a full install, which wiped the board's settings | It offers to try the update again first, which keeps them. Why the board didn't answer isn't known. The app's checks pass on a PC, not tried on a phone | [`0ec9319`](https://github.com/ngentil/LoRat/commit/0ec9319) |
| Core 0's stack got down to 432 bytes spare on both real boards. Each message read made a 4 KB copy of its reply there | The reply is written straight to where it's sent from. Checked by the compiler's own figures, not on a board | [`767871b`](https://github.com/ngentil/LoRat/commit/767871b) |
| A first lock couldn't be timed again without setting a board up from new, and a peer could only be restarted by hand | Restart and [start from scratch](PROTOCOL.md#restarting-a-peer), here or over LoRat. Both boards did it over LoRat on 26 December. The lock after it took nearly 11 minutes: see [30](#30-a-first-lock-took-nearly-11-minutes) | [`767871b`](https://github.com/ngentil/LoRat/commit/767871b) |
| "Lock took" said 254 seconds for a lock that took under 90. It added on the earlier lock | A lock held for 20 seconds in slow mode, or 5 in normal, starts the count again | [`767871b`](https://github.com/ngentil/LoRat/commit/767871b) |
| The right power and gain depend on the distance, and a fixed setting can swamp a close board or lose a far one | A board can [pick its own](PROTOCOL.md#automatic-power-and-gain), or just watch and log what it would do. Off as it comes. On a simulated link it locked in two cases where fixed settings never did. The first version worked out new gains but never gave them to the radio, and chased every fade. Turned on at a real RX on 26 December, it went badly and was turned off. A new version that kept full power and only turned the gain down was tried in simulation, and dropped. With strong signals fixed ([43](#43-a-strong-signal-was-read-worse-than-a-faint-one)), gain 60 works near and far. Side by side and then walking away, fixed settings stayed locked 94% of the time and the new version 88 to 91% | [`6227564`](https://github.com/ngentil/LoRat/commit/6227564) |
| A very clear signal's SNR score was 128, which showed as a negative number | It has room for it now | [`6227564`](https://github.com/ngentil/LoRat/commit/6227564) |
| "Run it" in the README failed on a plain Ubuntu: `pip` is refused there, and there's no `python` command | The README uses a private environment. There are also zips for the simulation and a flasher, which set themselves up. Tried on Linux only | [`6227564`](https://github.com/ngentil/LoRat/commit/6227564) |
| The light was Ratcomms': a locked board gave one short green blink every 2 seconds, and the app's page described patterns LoRat boards don't show | LoRat has its own, with steady green for locked, and the app shows the same ones. Tested on a simulated board, not seen on a real one yet | [`6227564`](https://github.com/ngentil/LoRat/commit/6227564) |
| A board's power and gain could only be changed over USB, so one that was swamped or too quiet needed someone to go to it | A peer can read and set them over LoRat. If no ping is answered in 300 seconds, the old setting comes back. Tested on a simulated board's console, not over the air | [`484103e`](https://github.com/ngentil/LoRat/commit/484103e) |
| A board stuck in the chip's installer after getting power looked the same as one out of range ([23](#23-boards-wait-in-the-chips-installer-at-power-up)) | If a peer has been silent for 5 minutes, the app suggests pressing its RST button. Tested on a PC | [`d040ca6`](https://github.com/ngentil/LoRat/commit/d040ca6) |
| Board stats said "No peers" on a locked board, and showed rows LoRat boards don't send | It reads LoRat's own numbers: peers, messages, radio and chip | [`e558c95`](https://github.com/ngentil/LoRat/commit/e558c95) |
| The board's page said "Locked, heard 7 min ago", which looked like a fault. Locked boards only send when there's something to say | It says "last message 7 min ago", with how long the lock took and the RSSI both ways | [`e558c95`](https://github.com/ngentil/LoRat/commit/e558c95) |
| Installing went from 94% straight to finished. The counter kept room for the restart, but a board on built-in USB drops off then, so the end never came. It also trailed behind the log | The install itself now fills the whole 100%, and only the newest reading waits to be shown | [`0f00630`](https://github.com/ngentil/LoRat/commit/0f00630) |
| The board's page asked for an update for the pairing lock, which LoRat doesn't have, and said the board had no light. Both were left over from Ratcomms | Neither shows for a LoRat board | [`0c2e8e1`](https://github.com/ngentil/LoRat/commit/0c2e8e1) |
| The board's page always said "Not heard yet" about its peer. It looked for the list where Ratcomms puts it, and LoRat boards put it somewhere else | It reads LoRat's list, and says locked, last heard or scanning | [`99b2a69`](https://github.com/ngentil/LoRat/commit/99b2a69) |
| The app said a board wasn't answering when it was. It waited for an `@` that LoRat boards don't send | Bare JSON is accepted over USB, even with start-up text run into it | [`dea05d2`](https://github.com/ngentil/LoRat/commit/dea05d2) |
| The app closed itself as an install began, if the log was empty | An empty log gives empty text | [`255075d`](https://github.com/ngentil/LoRat/commit/255075d) |
| The replay test could pick a try that was never answered, so it wasn't always testing a replay | It checks the real message was acted on, then replays that one | [`a04d4e1`](https://github.com/ngentil/LoRat/commit/a04d4e1) |
| The firmware workflow broke on a colon in a step name, then on an older esptool | Name quoted, esptool fixed at 5.7.0 | [`d8967dd`](https://github.com/ngentil/LoRat/commit/d8967dd), [`1b84eff`](https://github.com/ngentil/LoRat/commit/1b84eff) |
| The app could be released before the firmware it carries | It waits for the firmware's release | [`7103f8e`](https://github.com/ngentil/LoRat/commit/7103f8e) |

## What we've taken from it

- **Test both ends of the scale.** We tested how faint a signal could be read, and never how strong. For days a strong signal looked like a weak one ([43](#43-a-strong-signal-was-read-worse-than-a-faint-one)).
- **A setting isn't proof.** The first try at [51](#51-faint-signals-were-rounded-away) changed a number the chip never read. Look for a reading that must move if the change is really there.
- **Simulated boards must be as awkward as real ones.** Ours didn't take breaks, and did hard sums in no time, so they hid two of the worst faults here.
- **Borrowed code brings its own assumptions.** The gain, the cache and the output tuning were all fine where they came from.
- **Make the board say what went wrong** before guessing at a fix. The failed-run counts found [25](#25-the-radio-kept-stopping-after-a-lock).
- **Where memory is written matters as much as how much.** The same bytes, in another order, take an eighth of the trips.
- **Two cores at 90% isn't one core at 90%.**
- **Make the work smaller before moving it.** Halving the filter did more than moving work to the other core would have.
