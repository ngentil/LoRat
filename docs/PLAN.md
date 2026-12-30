# Plan

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

One step at a time. Each has a pass mark. If a step fails, stop and rethink before the next.

## Next up

As of 31 December 2026. These come out of [the challenges thus far](CHALLENGES.md), and fit around the steps below.

Each two-board test is done with the app's **Link test**: one tap, then it asks for the other board. Its report has the settings, both ways of locking, the pings and the raw log, and compares with the last 10.

- [ ] **Slow mode keeps up on a board.** Pass: `stats` shows core 0 under 100% and no samples lost over 10 minutes of listening. So far: 15 minutes on firmware 0.1.35 with none lost, core 0 at 38% while scanning. But after a lock the radio stopped about 417 times every 10 seconds ([25](CHALLENGES.md#25-the-radio-kept-stopping-after-a-lock)). With the fix, on 0.1.38, `run_fails` was 2 after 40 minutes with several locks, with core 0 at 38%. Next: the same with the fix for [a clock that jumps](CHALLENGES.md#27-the-chips-clock-jumped), with `clock_jumps` written down.
- [ ] **The receive filter on both boards.** It was wide open, and with it narrowed the TX hears the RX far more clearly ([33](CHALLENGES.md#33-the-receive-filter-was-wide-open)). Next: the same firmware on the RX. Pass: both boards hear each other at least as clearly as the TX does now, then a walk shows whether it adds range.
- [ ] **Find the strongest tone setting,** then run step 2a with it as well as the maker's own setting. So far: by the chip's own reading the usual setting is already about 19.6 dBm, and boost adds only about 1 dB ([1](CHALLENGES.md#1-is-the-tone-strong-enough)). Next: measure it from outside the chip.
- [ ] **Pair as fast as ESP-NOW.** The high water mark for pairing, and a long way off. The pass mark is still under 2 minutes. So far: 15 seconds on average over 10 first locks indoors, with 0.1.55 on both boards. Next: a much shorter call for boards that are close together. The chip's tone generator can change tones within about 0.1 µs by its own loopback, so the chip isn't the limit. An idea: do the slow search once at setup, with the boards side by side, and lock in seconds after that.
- [ ] **Two boards lock on to each other.** The receiver now searches the whole 48 kHz the crystals can be out by. On simulated boards it usually takes a minute or two, or about 4 minutes in slow mode. Pass: both boards show the other's CFO, and a ping gets an answer. So far, in slow mode: both have the other's, about 17 kHz, and 126 of 129 pings were answered, 51 of them in a row on one lock. The app's link test got 2 of 20, and the lock took 14 minutes to come back ([28](CHALLENGES.md#28-a-dropped-lock-took-14-minutes-to-come-back)). Next: the link test all the way through with that fix on both boards.
- [ ] **Strong signals on both boards.** A strong signal was read worse than a faint one, and it's fixed on both boards since 0.1.55 ([43](CHALLENGES.md#43-a-strong-signal-was-read-worse-than-a-faint-one)). So far, with the RX turned down to gain 20 to get round the fault: four hours overnight with no drops, and 567 check-ins read of 579. With the fix on both, at gain 60: ten first locks in 13 to 15 seconds, and over an hour of check-ins with no drops. Next: a walk, to see how much range the extra gain adds.
- [ ] **The settings that work, as standard.** Two boards two rooms apart lost the link at RX gain 50 and answered everything at 35 to 40 ([29](CHALLENGES.md#29-too-loud-not-too-quiet)). That was a fault in the receiver, now fixed, and the usual gain is 60. Next: a dBm reading that follows the power, measured from LoRat's own spots ([47](CHALLENGES.md#47-the-rssi-doesnt-follow-the-power)). So far: one lock held for about 15 hours with no drops. Pass: a pair that has forgotten each other's frequency locks in under 2 minutes, five times out of five, and a lock holds for a day.
- [ ] **Hold a lock while moving.** With the RX in a car, the lock dropped nearly every time it drove off ([32](CHALLENGES.md#32-the-lock-drops-when-the-car-drives-off)). First find out why. Boards now hold on to their session through a dropout ([40](CHALLENGES.md#40-a-lost-lock-started-again-from-nothing)). So far, on foot with that on both boards: it reached about 180 metres, came back by itself each time it dropped, and held while walking home from about 130 metres. Cold air moved the frequency faster than the boards followed it ([49](CHALLENGES.md#49-cold-air-moved-the-frequency)). That's fixed in simulation. Next: that on both boards, then the same walk with the TX out from behind its walls. Pass: a slow drive round the block within 50 metres, with the lock held or back within 30 seconds.
- [ ] **Find what makes messages go missing.** They go missing in bunches, and more by day ([54](CHALLENGES.md#54-missed-messages-come-in-bunches)). Pass: with the noise record on the RX for a day, the misses either line up with noise there or clearly don't.
- [ ] **More range from finer samples.** Faint signals were being rounded away ([51](CHALLENGES.md#51-faint-signals-were-rounded-away)). Pass: with the fix on both boards, the same walk as 29 December gets past 180 metres with pings answered. So far: on the TX only, 138 answers read and 8 missed, up close. Next: the RX, then the walk. After that, take out the radio's own steady offset (DC).
- [ ] **A walk with the black box.** Each board now saves what it sees every 5 seconds, through restarts. Pass: one walk to 250 metres with the newest firmware on both boards, and the RX's own record shows why each drop happened. It's also the first try of the fixes for cold air ([49](CHALLENGES.md#49-cold-air-moved-the-frequency)) and missed answers ([50](CHALLENGES.md#50-clear-calls-but-the-answers-werent-read)) outside. So far: the TX has written and read back its own.
- [ ] **Chat.** New in 0.1.45. A few messages have got through both ways on real boards ([31](CHALLENGES.md#31-long-messages-kept-failing)). Pass: in slow mode, ten short messages and three of 140 characters each way all arrive once, word for word.
- [ ] **The security fix on both boards.** Playing back an old call could make an old command work again ([44](CHALLENGES.md#44-old-recordings-could-still-work)). Update both boards together, as they can't lock otherwise. So far, with 0.1.55 on both: ten first locks out of ten, and over an hour with no drops. Next: the fix for old recordings that break a lock, which is only simulated ([48](CHALLENGES.md#48-old-recordings-could-break-a-lock)). Then, separately, each board gets only its own pair keys.
- [ ] **The pilot carrier.** The same, but with a plain tone sent first, which 0.1.44 does by itself when two boards have never met. On real boards a first lock took 645 seconds without it, and 694 with it, chasing a false tone. With that fixed on the TX only, 10 first locks took 89 to 172 seconds, 7 of them under 120. Six more with the next fix took 95 to 165, as interference got in the way. The fix for that didn't help on real boards: 8 of 12 under 2 minutes with it, 9 of 12 without ([30](CHALLENGES.md#30-a-first-lock-took-nearly-11-minutes)). Narrowing the receive filter didn't help this either: 9 of the latest 12 took under 2 minutes, and the longest took 138 seconds. The message behind the tone was missed because a board was deaf for most of a minute after a start. That's fixed on the TX ([34](CHALLENGES.md#34-deaf-for-most-of-a-minute-after-every-start)). With it on both boards, both indoors, 10 first locks took 48 to 83 seconds. With two more fixes on the TX ([35](CHALLENGES.md#35-the-first-answer-went-out-too-late), [36](CHALLENGES.md#36-false-tones-at-the-edges-of-the-search)), 18 took 28 to 73. Next: those two on both boards. On simulated boards it usually takes about 13 seconds, or 36 in slow mode. Pass: it locks faster than the scan did, and a ping gets an answer.
- [ ] **Update an RX over LoRat.** It works between simulated boards ([52](CHALLENGES.md#52-an-rx-had-to-be-fetched-to-be-updated)). Pass: with both boards updated by USB once more, three updates in a row arrive and are kept, one that's stopped half way changes nothing, and the settings are still there each time. So far: a TX has refused an RX that's too old.
- [ ] **Steps 3 and 4 in slow mode.** Pass: as written below.
- [ ] **Normal mode keeps up.** The timing model in `firmware/pc/test_feed.c` now loses nothing. Pass: a board loses nothing either, over 10 minutes, and reads messages in normal mode. So far: nothing lost in 4 minutes on firmware 0.1.34, core 0 at 51%, with no messages to read. Then on 30 December, with 0.1.59 on both boards close together: a lock in 92 seconds, all 57 messages answered at the first try in 5 minutes, and nothing lost. Next: 10 minutes, and further apart.

Then steps 5 and 6.

## Plain ESP32-S3, 2.4 GHz

LoRat has its own firmware and its own app: see [`firmware`](../firmware/README.md).

- [ ] **1. Walk test ESP-NOW long range, outside.** Pass: a real distance to beat.
- [x] **2. Simulate it.** Pass: false triggers rare enough to trust. First pass done. Still to add: echoes, and two TX boards at once.
- [ ] **2a. How strong is the tone?** [Test 1](experiments/01-tone-power.md), before building anything else. Pass: no more than 20 dB weaker than the same board's Wi-Fi.
- [ ] **3. One tone from an S3.** Pass: it stays inside 2400 to 2483.5 MHz, and its power is known. Needs a receiver that reaches 2.4 GHz.
- [ ] **4. Fixed pattern, S3 to S3.** Pass: the second board finds the tones by itself, with no PC. [By our estimate](S3-SPEED.md) an S3 can keep up.
- [ ] **5. The real HMAC pattern.** Pass: the RX acts on the right key; wrong keys, old recordings and flooding never work.
- [ ] **6. Range test.** Pass: 3 times as far as ESP-NOW outside and twice as far indoors, same spot and day, with 99 in 100 commands landing within five tries for both. Set 23 December 2026, before any test.

## LR2021, 915 to 928 MHz

- [ ] **A. One board.** Pass: chip version 1.24, and raw listening works.
- [ ] **B. One tone.** Pass: stays inside the band, power known.
- [ ] **C. Hop it.** Pass: 128 spots, 1 ms each. Raw sending has only been shown to follow about 20 kHz, and the pattern is 128 kHz wide. If it can't, find a narrower pattern.
- [ ] **D. Two boards.** Pass: the other one finds the tones by itself.
- [ ] **E. Range test beside the plain S3.** The better one becomes the LoRat board.

## Not worked out yet

The [draft protocol](PROTOCOL.md) proposes answers to most of these. They stay here until they're agreed.

- **Time slot length.** Longer than the worst clock difference between boards. The RX checks one slot either side.
- **Each slot used once per command.** Without this, a recording works until its slot runs out.
- **The answer.** The RX's "done" is a pattern of its own, and needs its own key or command name.
- **Lost clocks.** A safe way to get back in step after a power cut.
- **Finding the CFO quickly.** Signal acquisition now covers all of it, on simulated boards. After that, listening within 3.5 kHz [fits on a plain S3, on paper](S3-SPEED.md). Heat may move the crystals further than that.

## Rules

- Each device has its own key. The key is never sent, and real keys never go in this repo.
- Commands set a state ("on"), never swap it.
- Stay in the licence-free bands. Check the local rules before using an antenna.
