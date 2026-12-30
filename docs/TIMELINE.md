# Timeline

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

Every issue so far: what caused it, what we tried, whether it worked, and what it broke. Then [every commit](#every-commit). Each issue links to its full story in [the challenges log](CHALLENGES.md). **LoRat isn't finished, and neither is this page.**

## The score

- ✅ **23** fixed, and seen working on a real board
- 🧪 **22** fixed or partly fixed, in simulation or on a PC only
- ⏳ **8** still open, or not measured
- ❌ **11** where at least one fix didn't work, or wasn't enough
- 🔁 **14** where a fix caused a new issue

That's 53 issues, and there's a list of [smaller app and build faults](#app-and-build-faults) too. The mark on each issue is where it stands now. "None found" means nobody has noticed one, not that there isn't one.

The date is when the first fix went in, or when it was seen if there isn't one. The numbers are from the challenges log, so they aren't in order here.

## Every issue

### 23 December 2026

<a id="issue-10"></a>

#### 🧪 #10. [Old recordings after a power cut](CHALLENGES.md#10-old-recordings-after-a-power-cut)

- **Cause:** An RX that loses power forgets which messages it has used, so one recorded just before could work again.
- **Fix:** The RX picks random bytes at each power-up, and they go into every pattern.
- **Did it work?** ❌ No, there was a way round it.
- **Why:** Only one board's bytes counted, so replaying its old call brought the old session back.
- **New issue?** ❌ None found.
- **Solution:** Both boards put in random bytes ([#44](#issue-44)).
- **Did it work?** 🧪 Yes.

<a id="issue-2"></a>

#### 🧪 #2. [Listening was too much work for the chip](CHALLENGES.md#2-listening-was-too-much-work-for-the-chip)

- **Cause:** We thought checking the patterns would be the hard part. It was the listening: 144% of what both cores can do, with the sample catching.
- **Fix:** Sums done eight at a time on the vector unit, one FFT in place of two, and the chip's SHA unit makes the patterns.
- **Did it work?** 🧪 Yes, 79% by an emulator's count.
- **New issue?** Not a new one, but it hid one: the total was for both cores together, and core 0 alone still couldn't keep up ([#3](#issue-3)).

<a id="issue-3"></a>

#### 🧪 #3. [Core 0 can't keep up in normal mode](CHALLENGES.md#3-core-0-cant-keep-up-in-normal-mode)

- **Cause:** The receiver runs on core 0 alone. With a board's own timings, the model lost about 63% of its samples in normal mode.
- **Fix:** A filter that takes half the instructions, a lighter receiver, and core 1 helps while a message is read.
- **Did it work?** 🧪 Yes, the model loses nothing. A real board lost none in 4 minutes, but hasn't read a message in normal mode.
- **New issue?** ❌ None found.

<a id="issue-1"></a>

#### ⏳ #1. [Is the tone strong enough?](CHALLENGES.md#1-is-the-tone-strong-enough)

- **Cause:** LoRat sends with the chip's own test tone, and another project had measured that at almost nothing. On paper it could lose to ESP-NOW.
- **Fix:** Tune the output stage for the right channel, and add boost steps.
- **Did it work?** ❌ No, the boost hardly helps. Step 1 should add 5.75 dB and added 0.6.
- **Why:** The amplifier already seems nearly flat out. By the chip's own reading the usual setting is about 92 mW, so the paper sum looks far too low.
- **New issue?** ❌ None found.
- **Solution:** Measure it from outside the chip.
- **Did it work?** ⏳ Not done yet.

<a id="issue-11"></a>

#### 🧪 #11. [The signal report missed the tone](CHALLENGES.md#11-the-signal-report-missed-the-tone)

- **Cause:** Only the first 0.14 seconds of the test tone was steady, and the listener reported just its last few milliseconds.
- **Fix:** Hold the tone steady, and keep the loudest level heard.
- **Did it work?** ❌ No, not well enough.
- **Why:** It covered the whole band, so Wi-Fi could pass for the tone.
- **New issue?** ❌ None found.
- **Solution:** Look for the one spot that stands out.
- **Did it work?** 🧪 Yes, once a tone also had to stay in one spot. Before that, a loud message could pass for one.

<a id="issue-5"></a>

#### ✅ #5. [The receiver was nearly deaf](CHALLENGES.md#5-the-receiver-was-nearly-deaf)

- **Cause:** The receive gain was 24, left over from the project LoRat builds on. The noise was only about 2 counts.
- **Fix:** Turn it up to 60.
- **Did it work?** ❌ No, not at first. The link was lost at 50 on real boards.
- **Why:** A fault in our receiver made strong signals look bad ([#43](#issue-43)).
- **New issue?** ✅ Yes, it set off that fault ([#29](#issue-29)).
- **Solution:** Go down to 40, fix the receiver, then go back to 60.
- **Did it work?** ✅ Yes, the lock holds at 60.

<a id="issue-4"></a>

#### ✅ #4. [Boards could never have heard each other](CHALLENGES.md#4-boards-could-never-have-heard-each-other)

- **Cause:** The board stops listening every 50 ms to do other work, and each stop wiped what it had half heard. A message's first part lasts 140 ms, so it could never be heard whole. The simulated boards took no breaks, so every test passed.
- **Fix:** Carry on from the same place after a break, and pick better moments for one.
- **Did it work?** ✅ Yes. Real boards have since read over two thousand messages, which they couldn't have done before.
- **New issue?** ❌ None found.

<a id="issue-6"></a>

#### ✅ #6. [New sessions threw themselves away](CHALLENGES.md#6-new-sessions-threw-themselves-away)

- **Cause:** A new session needs new patterns, which take time. Messages sent before then weren't heard, and after five tries the session was thrown away.
- **Fix:** Send nothing for 4 seconds after a new session.
- **Did it work?** 🧪 Yes.
- **New issue?** ✅ Yes, it made every first lock slower ([#37](#issue-37)).
- **Solution:** Work out the patterns needed first before the rest, so 1 second is enough in slow mode.
- **Did it work?** ✅ Yes.

<a id="issue-7"></a>

#### ✅ #7. [Boards wouldn't start](CHALLENGES.md#7-boards-wouldnt-start)

- **Cause:** Not certain. The first firmware passed in the emulator, then crashed or froze on a real board. Three faults were found in how it set up its memory and cache.
- **Fix:** All three, and the board now notes how far it got, so a crash can be traced.
- **Did it work?** ✅ Yes, boards start. Which fix mattered most isn't known.
- **New issue?** ❌ None found.

### 24 December 2026

<a id="issue-8"></a>

#### ✅ #8. [Every try at listening stopped early](CHALLENGES.md#8-every-try-at-listening-stopped-early)

- **Cause:** The time left was worked out as a number that can't go below zero. When it did, it wrapped round to about 4 billion, so the chip thought it had all the time in the world.
- **Fix:** Stop at zero, and start nothing once the time is up.
- **Did it work?** ✅ Yes, 6,839 runs in a row with no failure.
- **New issue?** ❌ None found.

<a id="issue-9"></a>

#### ✅ #9. [Slow mode lost a tenth of its samples](CHALLENGES.md#9-slow-mode-lost-a-tenth-of-its-samples)

- **Cause:** Three steps in four are short, but every step waited until there was room for a long one.
- **Fix:** Work out which kind is next, and give each its own time.
- **Did it work?** ✅ Yes. 10% of samples lost before, about 0.01% after.
- **New issue?** ❌ None found.

<a id="issue-13"></a>

#### 🧪 #13. [Reading a message stopped the radio](CHALLENGES.md#13-reading-a-message-stopped-the-radio)

- **Cause:** Some sums took up to 10 ms, and core 0 gets about 0.6 ms at a time. The simulated boards did them in no time, so it didn't show.
- **Fix:** Do them in small pieces, with core 1 helping.
- **Did it work?** 🧪 Yes, 64 of 66 messages first try, up from 26.
- **New issue?** ❌ None found.

<a id="issue-14"></a>

#### 🧪 #14. [Paired boards didn't agree on the time](CHALLENGES.md#14-paired-boards-didnt-agree-on-the-time)

- **Cause (first guess):** The estimate of the crystal's error.
- **Fix:** Measure it differently.
- **Did it work?** ❌ No, it got worse: 95 of 110 first tries, against 103. Taken out.
- **Why:** It was the wrong cause. The time an answer spends on the air wasn't counted.
- **New issue?** ❌ None left, as it was taken out.
- **Solution:** Count that time, and give every time check a fresh answer.
- **Did it work?** 🧪 Yes, none of 24 pairs were more than a second out, down from 15. About 1 in 72 still ends up a slot behind.

<a id="issue-16"></a>

#### 🧪 #16. [8% dead time, and warm](CHALLENGES.md#16-8-dead-time-and-warm)

- **Cause:** Samples thrown away at the end of each run, too much work in each break, and cores spinning while they waited.
- **Fix:** Use those samples, do the work in spare time, and let a waiting core sleep.
- **Did it work?** 🧪 Yes. How much cooler it runs isn't known.
- **New issue?** ✅ Yes, shorter breaks also slowed down a new session's patterns, so 6 of 40 pairs failed their first ping.
- **Solution:** A board with no patterns yet does four times as many in each break.
- **Did it work?** 🧪 Yes, none failed after that.

<a id="issue-15"></a>

#### ⏳ #15. [Core 0 was slower than core 1 at the same job](CHALLENGES.md#15-core-0-was-slower-than-core-1-at-the-same-job)

- **Cause:** We think core 0's code and data share a block of memory that does one thing at a time.
- **Fix:** Move the data it uses most into the next block.
- **Did it work?** ⏳ Not measured on a board yet.
- **New issue?** ❌ None found.

<a id="issue-17"></a>

#### ✅ #17. [The scan for a peer was far too narrow](CHALLENGES.md#17-the-scan-for-a-peer-was-far-too-narrow)

- **Cause:** Two boards' crystals can put them 48 kHz apart, and the receiver only looked 3.4 kHz either side.
- **Fix:** Look in 17 places, one after another.
- **Did it work?** ✅ Yes. The real boards were about 17 kHz apart, and found each other.
- **New issue?** ❌ None found, but it was slow ([#18](#issue-18)).

<a id="issue-18"></a>

#### ✅ #18. [Signal acquisition is slow](CHALLENGES.md#18-signal-acquisition-is-slow)

- **Cause:** The search has to wait in each of 17 places long enough to catch a whole message.
- **Fix:** Send a steady tone first, which shows up wherever it is.
- **Did it work?** 🧪 Yes, 36 seconds in slow mode, down from about 4 minutes.
- **New issue?** ✅ Yes, three. Boards started a second session over the first, the chip's fast memory nearly ran out ([#19](#issue-19)), and on real boards it chased false tones ([#30](#issue-30)).
- **Solution:** Give the peer time to use an answer, move things out of fast memory, and ignore the false tones.
- **Did it work?** ✅ Yes, after the fixes in [#30](#issue-30) and [#34](#issue-34) to [#37](#issue-37).

<a id="issue-19"></a>

#### 🧪 #19. [The chip's fast memory ran out](CHALLENGES.md#19-the-chips-fast-memory-ran-out)

- **Cause:** The steady tone search left 344 bytes free out of 100 KB.
- **Fix:** Move what's seldom used to other memory.
- **Did it work?** 🧪 Yes, 9.7 KB free.
- **New issue?** ❌ None found.

<a id="issue-20"></a>

#### 🧪 #20. [The TX was never told about its RX](CHALLENGES.md#20-the-tx-was-never-told-about-its-rx)

- **Cause:** The TX is set up before there is an RX, and nothing went back to tell it. Two boards set up in the order the app asks for could never have locked.
- **Fix:** The app adds the RX the next time the TX is plugged in.
- **Did it work?** 🧪 Yes, on a simulated board.
- **New issue?** ❌ None found.

<a id="issue-21"></a>

#### ✅ #21. [No board's setup could be saved](CHALLENGES.md#21-no-boards-setup-could-be-saved)

- **Cause:** The app compared LoRat's version number with Ratcomms', so every LoRat board looked too old to save.
- **Fix:** LoRat boards always pass that check.
- **Did it work?** ✅ Yes, on a real TX.
- **New issue?** ❌ None found, but saving an RX then failed for another reason ([#22](#issue-22)).

### 25 December 2026

<a id="issue-23"></a>

#### ⏳ #23. [Boards wait in the chip's installer at power-up](CHALLENGES.md#23-boards-wait-in-the-chips-installer-at-power-up)

- **Cause:** Probably the BOOT pin still being low as the power comes up. The chip reads it before any firmware runs.
- **Fix:** None yet, as firmware can't fix it. Pressing RST should start the board, and the app suggests that after 5 minutes of silence.
- **Did it work?** ⏳ Not tried.
- **New issue?** ❌ None found.

<a id="issue-24"></a>

#### ⏳ #24. [The first message between two real boards](CHALLENGES.md#24-the-first-message-between-two-real-boards)

- **Cause:** Not fully known. This is the day of the first message between two real boards. They locked, but now and then a ping failed five times in a row and ended the lock.
- **Fix:** Stop the radio pausing after a lock ([#25](#issue-25)).
- **Did it work?** ❌ No, only partly. 51 pings in a row were answered, then one failed.
- **Why:** There was more than one cause.
- **New issue?** ❌ None found.
- **Solution:** Steadier answers ([#28](#issue-28)) and a receiver that copes with strong signals ([#43](#issue-43)).
- **Did it work?** ⏳ Mostly. A lock has held for about 15 hours, but the odd check-in is still missed, and nobody knows why.

<a id="issue-22"></a>

#### 🧪 #22. [Saving an RX in slow mode failed](CHALLENGES.md#22-saving-an-rx-in-slow-mode-failed)

- **Cause:** A board can't read its USB cable while it's sending, which takes seconds in slow mode. The app gave up after 2.
- **Fix:** The board stays quiet just after new settings, and the app waits longer.
- **Did it work?** 🧪 Yes.
- **New issue?** ❌ None found.

<a id="issue-25"></a>

#### ✅ #25. [The radio kept stopping after a lock](CHALLENGES.md#25-the-radio-kept-stopping-after-a-lock)

- **Cause:** Working out each time slot's patterns wrote to memory in an order the chip's cache can't hold, so every go took too long.
- **Fix:** Work out 32 at a time, side by side, then copy them.
- **Did it work?** ✅ Yes, 2 failed runs in 40 minutes. It was 31,327 in 28.
- **New issue?** ❌ None found.

<a id="issue-26"></a>

#### 🧪 #26. [The link test gave up on a busy board](CHALLENGES.md#26-the-link-test-gave-up-on-a-busy-board)

- **Cause:** The app sent its first ping while the board was busy with a time check, and gave up when it was turned down.
- **Fix:** Wait and try again.
- **Did it work?** 🧪 Yes, tested on a PC.
- **New issue?** ❌ None found.

### 26 December 2026

<a id="issue-32"></a>

#### ⏳ #32. [The lock drops when the car drives off](CHALLENGES.md#32-the-lock-drops-when-the-car-drives-off)

- **Cause:** Not known. The lock goes from clear to silent as the car drives off.
- **Fix:** None for the cause yet. Boards now hold on to their session, so it should come back sooner ([#40](#issue-40)).
- **Did it work?** ⏳ Partly. On foot it dropped nine times and came back by itself each time, in 1 to 240 seconds. It hasn't been tried in a car since.
- **New issue?** ❌ None found.

<a id="issue-27"></a>

#### 🧪 #27. [The chip's clock jumped](CHALLENGES.md#27-the-chips-clock-jumped)

- **Cause:** Not known. A real RX's clock went back 14 minutes, then 35 minutes forwards.
- **Fix:** Check it against the processor's own count of its cycles, and believe that.
- **Did it work?** 🧪 Yes, all 16 pings answered through three jumps. None were without it.
- **New issue?** ❌ None found.

<a id="issue-28"></a>

#### 🧪 #28. [A dropped lock took 14 minutes to come back](CHALLENGES.md#28-a-dropped-lock-took-14-minutes-to-come-back)

- **Cause:** The boards' frequencies drift, and an answer was only looked for where the last one was.
- **Fix:** Look either side as well, wait longer between tries, and check in now and then so a drop is noticed.
- **Did it work?** ❌ No, only for small jumps. A 5 kHz one still took over 3 minutes in simulation.
- **Why:** The asking board went on listening where the other used to be. Looking further out sooner made it worse.
- **New issue?** ❌ None found.
- **Solution:** Listen for answers in five places in turn.
- **Did it work?** 🧪 Yes, 54 to 141 seconds in slow mode for a 5 kHz jump.

<a id="issue-29"></a>

#### ✅ #29. [Too loud, not too quiet](CHALLENGES.md#29-too-loud-not-too-quiet)

- **Cause (first guess):** The radio was swamped by a signal that was too loud.
- **Fix:** Turn the gain down to 40.
- **Did it work?** ✅ Yes, 750 of 750 messages were answered.
- **Why:** It only hid the real cause, which was in our own code.
- **New issue?** ✅ Yes, less gain means faint signals are harder to hear.
- **Solution:** Fix the receiver, and go back to 60 ([#43](#issue-43)).
- **Did it work?** ✅ Yes.

<a id="issue-30"></a>

#### ✅ #30. [A first lock took nearly 11 minutes](CHALLENGES.md#30-a-first-lock-took-nearly-11-minutes)

- **Cause:** One board heard the other at least 18 times and kept answering, on a frequency the other wasn't listening to.
- **Fix:** Answer on the caller's own frequency, and send a steady tone first by itself.
- **Did it work?** ❌ No, the next first lock took 694 seconds.
- **Why:** The board followed 132 false tones, made by its own rounding.
- **New issue?** ✅ Yes, those false tones.
- **Solution 1:** Ignore the middle of the search.
- **Did it work?** ❌ No, not enough: 89 to 172 seconds.
- **Solution 2:** Take the false tone out properly, and don't talk over a message that's due.
- **Did it work?** ❌ No, no quicker on real boards: 95 to 165 seconds.
- **Solution 3:** Ignore a tone that never stops.
- **Did it work?** ❌ No, no quicker: 8 of 12 under 2 minutes with it, 9 of 12 without.
- **Why:** The real reasons were elsewhere.
- **Solution 4:** The fixes in [#34](#issue-34), [#35](#issue-35), [#36](#issue-36) and [#37](#issue-37).
- **Did it work?** ✅ Yes, about 15 seconds on the latest firmware.

<a id="issue-31"></a>

#### ✅ #31. [Long messages kept failing](CHALLENGES.md#31-long-messages-kept-failing)

- **Cause:** Long parts took so long to send that by the third try nobody was listening for them, and both sides talked at once.
- **Fix:** Send each try in the current time slot, leave a gap, and take turns.
- **Did it work?** ✅ Yes, for one long message on real boards. It took about 4 minutes.
- **New issue?** ❌ None found.

### 28 December 2026

<a id="issue-42"></a>

#### ⏳ #42. [A cheap charger spoiled the signal](CHALLENGES.md#42-a-cheap-charger-spoiled-the-signal)

- **Cause (first guess):** The RX's cheap USB charger, or its wiring.
- **Fix:** Run it from a battery bank.
- **Did it work?** ❓ In doubt. The clarity score went from 48 to 92.
- **Why:** Back then strong signals got low scores ([#43](#issue-43)), so a lower score may have meant a stronger signal.
- **New issue?** ❌ None found.
- **Solution:** Measure it again with that fixed.
- **Did it work?** ⏳ Not done yet.

<a id="issue-33"></a>

#### ✅ #33. [The receive filter was wide open](CHALLENGES.md#33-the-receive-filter-was-wide-open)

- **Cause (first guess):** The radio's first gain stage was too low.
- **Fix:** Turn it up.
- **Did it work?** ❌ No, it got worse: clarity fell from 103 to 52.
- **Why:** Not enough gain wasn't the problem. The receive filter let in about 88 MHz, for a signal 0.06 MHz wide.
- **New issue?** ❌ None left, as it was taken out.
- **Solution:** Use the narrower filter setting the chip works out for itself.
- **Did it work?** ✅ Yes, clarity went from 106 to 125 on the TX. First locks were no quicker.

<a id="issue-34"></a>

#### ✅ #34. [Deaf for most of a minute after every start](CHALLENGES.md#34-deaf-for-most-of-a-minute-after-every-start)

- **Cause:** The receiver judges loudness against what's usual, and took "usual" from the first moments of its clock. On a real board the radio wasn't on yet, so everything looked loud for most of a minute.
- **Fix:** Start from the first sound really heard.
- **Did it work?** ✅ Yes, the call behind a tone was read 9 times out of 9, up from 5 of 14.
- **New issue?** ❌ None found.

<a id="issue-35"></a>

#### ✅ #35. [The first answer went out too late](CHALLENGES.md#35-the-first-answer-went-out-too-late)

- **Cause:** A board saved its peer's frequency just as its answer was due. Saving stops the board, so the answer went out 30 ms late.
- **Fix:** Save later, when nothing is waiting.
- **Did it work?** ✅ Yes, first locks went from 62 seconds to 41 on average.
- **New issue?** ❌ None found.

<a id="issue-36"></a>

#### ✅ #36. [False tones at the edges of the search](CHALLENGES.md#36-false-tones-at-the-edges-of-the-search)

- **Cause:** The radio adds a small steady offset to all it hears, and that leaked into the edges of the search.
- **Fix:** Work out the offset and take it off, then judge each place against its neighbours.
- **Did it work?** ✅ Yes, no tones were followed at the edges, down from 17. First locks still took 38 seconds.
- **New issue?** ❌ None found.

<a id="issue-37"></a>

#### ✅ #37. [Both boards called at once](CHALLENGES.md#37-both-boards-called-at-once)

- **Cause:** Two boards started together also called together, and neither can hear while it sends. Every second call was wasted as well.
- **Fix:** The RX calls often and the TX listens for longer.
- **Did it work?** ❌ No, the first version was no quicker, 39 seconds on average, on the TX only.
- **Why:** The log doesn't say.
- **New issue?** ✅ Yes, quicker calls made the TX restart itself ([#38](#issue-38)).
- **Solution:** A reworked version, on both boards.
- **Did it work?** ✅ Yes, 19 seconds on average, half what it was.

<a id="issue-38"></a>

#### ✅ #38. [A board could restart itself just after starting](CHALLENGES.md#38-a-board-could-restart-itself-just-after-starting)

- **Cause:** A safety timer restarts a board that hangs while starting. A long answer sent just then looked like a hang.
- **Fix:** Start the timer again before each send.
- **Did it work?** ✅ Yes, not seen in the next 13 first locks.
- **New issue?** ❌ None found.

<a id="issue-39"></a>

#### ✅ #39. [Switching the radio took too long](CHALLENGES.md#39-switching-the-radio-took-too-long)

- **Cause:** The radio tried all 512 settings of its tuner at every change of frequency.
- **Fix:** Remember the right one for the last four frequencies.
- **Did it work?** ✅ Yes, 36 ms down to 0.8 to start sending, on the TX.
- **New issue?** ❌ None shown. The test build it was in often failed to start its radio ([#41](#issue-41)), but that depended on the exact build, not on this.

<a id="issue-40"></a>

#### 🧪 #40. [A lost lock started again from nothing](CHALLENGES.md#40-a-lost-lock-started-again-from-nothing)

- **Cause:** After five tries with no answer, a board threw its session away and had to begin again.
- **Fix:** Keep it for 10 minutes, and go on trying with it.
- **Did it work?** 🧪 Yes, 12 seconds on average, down from 21. A few tries on the real TX took 4 to 14, too few to be sure.
- **New issue?** ✅ Yes, one board could throw the session away at once ([#45](#issue-45)).
- **Solution:** Compare the two times properly.
- **Did it work?** 🧪 Yes.

<a id="issue-41"></a>

#### ✅ #41. [The radio sometimes didn't start](CHALLENGES.md#41-the-radio-sometimes-didnt-start)

- **Cause:** The tuner sometimes didn't hold the first time it was set, and the code tried once. Why it doesn't isn't known.
- **Fix:** Try up to five times.
- **Did it work?** ✅ Yes. The first try failed in 10 of 20 starts, and the second worked every time.
- **New issue?** ❌ None found.

### 29 December 2026

<a id="issue-49"></a>

#### 🧪 #49. [Cold air moved the frequency](CHALLENGES.md#49-cold-air-moved-the-frequency)

- **Cause:** A board carried from a warm room into cold air. Its crystal's frequency moved 9 kHz in three minutes, faster than the boards follow it between check-ins.
- **Fix:** Check in more often while it's moving, look for answers either side, and follow further.
- **Did it work?** 🧪 Yes, after five versions that weren't good enough. 10 of 10 cold walks kept the lock, against none before.
- **New issue?** ✅ Yes, a small one. If someone jams several messages and plays them back elsewhere, slow mode takes 23 to 34 seconds to recover, against 2 to 4.

<a id="issue-50"></a>

#### 🧪 #50. [Clear calls, but the answers weren't read](CHALLENGES.md#50-clear-calls-but-the-answers-werent-read)

- **Cause:** Most likely the boards' figures for how far apart they were. Past 29.3 kHz an answer wasn't moved at all, so if one board thought they were past it and the other didn't, they never met. The RX's figures weren't saved, so it isn't proven.
- **Fix:** Move an answer as far as it will go, and listen where that lands.
- **Did it work?** 🧪 Yes. Back in 16 to 49 seconds, against never in 10 minutes.
- **New issue?** ✅ Yes, a small one. Past 29.3 kHz a new board and an old one can't read each other's moved answers, so update both.

<a id="issue-43"></a>

#### ✅ #43. [A strong signal was read worse than a faint one](CHALLENGES.md#43-a-strong-signal-was-read-worse-than-a-faint-one)

- **Cause:** We first guessed the radio was overloaded, but a recording showed it wasn't. Loud tones went off the top of our scale and tied with the spots beside them, and a tie counts against the right one.
- **Fix:** A scale that goes higher.
- **Did it work?** ✅ Yes, 6 of 7 answers read, up from none of 12.
- **New issue?** ❌ None found. First locks were no quicker until both boards had it.

<a id="issue-44"></a>

#### 🧪 #44. [Old recordings could still work](CHALLENGES.md#44-old-recordings-could-still-work)

- **Cause:** Only one board's random bytes went into a session. Replaying an old call brought the old session back, and then a recorded command worked again.
- **Fix:** Both boards put in random bytes, and a call to a locked board is only a trial.
- **Did it work?** 🧪 Yes, a second review couldn't make an old command work. Both real boards lock with it, but nobody has tried the attack on them.
- **New issue?** ✅ Yes, first locks are a little slower in simulation, and it can't lock with older firmware. The trial could also be beaten to split a pair ([#48](#issue-48)).
- **Solution:** Update both boards together, and tighten the trial.
- **Did it work?** 🧪 Yes. On real boards first locks got quicker, at 15 seconds.

<a id="issue-45"></a>

#### 🧪 #45. [A kept session was thrown away at once](CHALLENGES.md#45-a-kept-session-was-thrown-away-at-once)

- **Cause:** The time of a drop could be a millisecond ahead of the clock. The sum came out as 49 days, so the session looked too old to keep.
- **Fix:** Allow for either time being ahead.
- **Did it work?** 🧪 Yes, 27 seconds at worst, down from 60.
- **New issue?** ❌ None found.

<a id="issue-46"></a>

#### 🧪 #46. [Both boards tried again at the same moment](CHALLENGES.md#46-both-boards-tried-again-at-the-same-moment)

- **Cause:** The waits between tries were shorter than a message, so both boards often started again together.
- **Fix:** The RX waits long enough to leave the TX a turn.
- **Did it work?** 🧪 Yes, 144 of 144 answered, up from 119.
- **New issue?** ❌ None found.

<a id="issue-47"></a>

#### ⏳ #47. [The RSSI doesn't follow the power](CHALLENGES.md#47-the-rssi-doesnt-follow-the-power)

- **Cause (first guess):** The level was taken after the message had ended.
- **Fix:** Take it while the message comes in.
- **Did it work?** ❌ No. With the power cut from 20 dBm to 0, it hardly moved.
- **Why:** It's probably the loudest thing on the whole band, not only LoRat.
- **New issue?** ❌ None found.
- **Solution:** Measure only LoRat's own spots.
- **Did it work?** ⏳ Not built yet.

<a id="issue-48"></a>

#### 🧪 #48. [Old recordings could break a lock](CHALLENGES.md#48-old-recordings-could-break-a-lock)

- **Cause:** A locked board followed old messages to other frequencies, and enough old calls in a row could split a pair.
- **Fix:** Only follow new messages, and ping to check the old session after a false call.
- **Did it work?** 🧪 It stopped those attacks.
- **New issue?** ✅ Yes, two. Relocks with a weak signal went from 22 to 48 seconds, as a board can't hear while it pings. And a locked board followed a fast change of frequency less well ([#49](#issue-49)).
- **Solution:** Listen first, then ping.
- **Did it work?** 🧪 Partly. Relocks are back to 22 seconds, but old calls can still block about a third of commands in normal mode, and slow down a first lock.

### 30 December 2026

<a id="issue-51"></a>

#### 🧪 #51. [Faint signals were rounded away](CHALLENGES.md#51-faint-signals-were-rounded-away)

- **Cause:** The last four bits of every sample were dropped, and that's where faint signals are.
- **Fix:** Keep three of them.
- **Did it work?** 🧪 Yes. Right at the edge of the range, 141 of 186 pings were read, against 57 of 148 before. On one real board it does no harm, but its range hasn't been tried.
- **New issue?** ❌ None found.

<a id="issue-52"></a>

#### ✅ #52. [An RX had to be fetched to be updated](CHALLENGES.md#52-an-rx-had-to-be-fetched-to-be-updated)

- **Cause:** New firmware only went in by USB, so an RX had to be fetched every time.
- **Fix:** The TX sends only the changes, after a signal test. The RX builds the new firmware beside the old one, and goes back by itself if it doesn't work out.
- **Did it work?** ✅ Yes. A real RX was updated this way on 31 December, in 43 minutes, close to its TX. A weak signal has only been simulated.
- **New issue?** ✅ Yes, two, both fixed before release. A board's notes about a failed start could have made its old firmware leave the radio out, and the computer flashers no longer knew older boards.

<a id="issue-53"></a>

#### 🧪 #53. [A nap that didn't end](CHALLENGES.md#53-a-nap-that-didnt-end)

- **Cause:** A core set its timer and slept. If the time had already gone by, it slept until the count came round, about 18 seconds.
- **Fix:** Look at the clock again first, and don't sleep if it's late.
- **Did it work?** 🧪 Yes, in an emulator. About 965,000 naps without a hitch, where the old one stuck within 100,000. It has never been seen on a real board.
- **New issue?** ❌ None found.

### 31 December 2026

<a id="issue-54"></a>

#### ⏳ #54. [Missed messages come in bunches](CHALLENGES.md#54-missed-messages-come-in-bunches)

- **Cause:** Not known yet. Not the TX's heat, and not the new firmware. Noise near the RX is the main suspect.
- **Fix:** Nothing fixed yet. Boards now record how noisy it is around them, to find out.
- **Did it work?** ⏳ Not known. The record works on the TX. It has to run on an RX to answer this.
- **New issue?** ✅ Yes, one, fixed before release. The first version took the other board's signal for noise.

<a id="issue-12"></a>

## App and build faults

The smaller ones, newest first. These are all under [#12 in the log](CHALLENGES.md#12-app-and-build-faults), with more on each. No new issues were found from these fixes.

- 🧪 **An RX update stopped part way, and the app only offered an install that wiped its settings.** It offers the update again first. [`7deeb09`](https://github.com/ngentil/LoRat/commit/7deeb09)
- 🧪 **Core 0's stack got down to 432 bytes spare.** Replies are written straight to where they're sent from. [`e1b6b65`](https://github.com/ngentil/LoRat/commit/e1b6b65)
- 🧪 **"Lock took" added on the lock before.** The count starts again after a steady lock. [`e1b6b65`](https://github.com/ngentil/LoRat/commit/e1b6b65)
- ❌ **Automatic power and gain went badly on a real RX.** Turned off. A new version lost to fixed settings in simulation.
- 🧪 **A very clear signal's score showed as a negative number.** It has room for it now. [`00b0295`](https://github.com/ngentil/LoRat/commit/00b0295)
- 🧪 **The README's "Run it" failed on a plain Ubuntu.** A private environment, and zips that set themselves up. Tried on Linux only. [`00b0295`](https://github.com/ngentil/LoRat/commit/00b0295)
- 🧪 **The board's light still showed Ratcomms' patterns.** LoRat has its own. [`00b0295`](https://github.com/ngentil/LoRat/commit/00b0295)
- ✅ **Power and gain could only be changed over USB.** A peer can set them over LoRat. Used many times on the real boards since. [`466d6a6`](https://github.com/ngentil/LoRat/commit/466d6a6)
- 🧪 **A board stuck in the chip's installer looked like one out of range.** The app suggests pressing RST. [`44478c8`](https://github.com/ngentil/LoRat/commit/44478c8)
- 🧪 **Board stats said "No peers" on a locked board.** It reads LoRat's own numbers. [`02a3070`](https://github.com/ngentil/LoRat/commit/02a3070)
- 🧪 **"Heard 7 min ago" on a locked board looked like a fault.** It says "last message" now. [`02a3070`](https://github.com/ngentil/LoRat/commit/02a3070)
- 🧪 **Installing jumped from 94% to finished.** The install fills the whole 100%. [`0f00630`](https://github.com/ngentil/LoRat/commit/0f00630)
- 🧪 **The board's page showed Ratcomms features LoRat doesn't have.** They don't show. [`0c2e8e1`](https://github.com/ngentil/LoRat/commit/0c2e8e1)
- 🧪 **The board's page always said "Not heard yet".** It reads LoRat's list. [`99b2a69`](https://github.com/ngentil/LoRat/commit/99b2a69)
- 🧪 **The app said a board wasn't answering when it was.** It takes the answers LoRat boards really send. [`dea05d2`](https://github.com/ngentil/LoRat/commit/dea05d2)
- 🧪 **The app closed itself as an install began.** An empty log gives empty text. [`255075d`](https://github.com/ngentil/LoRat/commit/255075d)
- 🧪 **The replay test wasn't always testing a replay.** It checks the real message was acted on first. [`a04d4e1`](https://github.com/ngentil/LoRat/commit/a04d4e1)
- ✅ **The firmware build on GitHub broke twice.** A name in quotes, and a fixed version of the installer. [`d8967dd`](https://github.com/ngentil/LoRat/commit/d8967dd)
- ✅ **The app could be released before its firmware.** It waits. [`7103f8e`](https://github.com/ngentil/LoRat/commit/7103f8e)

## Every commit

<!-- every commit: written by tools/timeline.py -->

145 so far, oldest first.

### 23 December 2026

- [`a380dad`](https://github.com/ngentil/LoRat/commit/a380dad) LoRat: design brief, reference pattern and detector, simulation, tests and plan
- [`6fdb52c`](https://github.com/ngentil/LoRat/commit/6fdb52c) Licence: AGPL-3.0-or-later
- [`203e1d0`](https://github.com/ngentil/LoRat/commit/203e1d0) Add the full AGPL-3.0 licence text
- [`71ab4b1`](https://github.com/ngentil/LoRat/commit/71ab4b1) Plan the first radio test, run from the Ratcomms app
- [`a99f496`](https://github.com/ngentil/LoRat/commit/a99f496) Radio test: how to look for more transmit power
- [`9a40d6b`](https://github.com/ngentil/LoRat/commit/9a40d6b) Radio test: evidence on transmit power, and measure it before building the rest ([#1](#issue-1))
- [`f1a2022`](https://github.com/ngentil/LoRat/commit/f1a2022) Experiments: aim, hypothesis, method, results, conclusion. First one: tone power
- [`1a05f04`](https://github.com/ngentil/LoRat/commit/1a05f04) Experiments: how to repeat one and send in your result
- [`f737c6e`](https://github.com/ngentil/LoRat/commit/f737c6e) Draft protocol: sender, number, answers and resends baked into the pattern
- [`0f3397d`](https://github.com/ngentil/LoRat/commit/0f3397d) Protocol: TX and RX, and no waiting after a power cut ([#10](#issue-10))
- [`1471b2e`](https://github.com/ngentil/LoRat/commit/1471b2e) Design brief draft 3: the protocol, baked into the signal
- [`94bd1c2`](https://github.com/ngentil/LoRat/commit/94bd1c2) Protocol: listen up, ping, signal, status, time, roll call and dummy messages. Brief draft 4
- [`5594243`](https://github.com/ngentil/LoRat/commit/5594243) Design brief draft 5: default and custom commands, and the security in pictures
- [`9fb4595`](https://github.com/ngentil/LoRat/commit/9fb4595) Protocol: bytes underneath, names on top. Pips, symbols and baud explained. Brief draft 6
- [`457aa9a`](https://github.com/ngentil/LoRat/commit/457aa9a) A receiver in C, tested on simulated sound, and an estimate of whether an S3 keeps up. Brief draft 7 ([#2](#issue-2))
- [`cc3be2a`](https://github.com/ngentil/LoRat/commit/cc3be2a) Listening four times lighter on the S3's vector unit: it now fits, on paper. Brief draft 8 ([#2](#issue-2))
- [`12ef522`](https://github.com/ngentil/LoRat/commit/12ef522) Brief: tidy page 19
- [`29de3f5`](https://github.com/ngentil/LoRat/commit/29de3f5) The build: the whole LoRat standard as a link in Ratcomms. Sessions after a power cut spelled out
- [`21943ed`](https://github.com/ngentil/LoRat/commit/21943ed) Build job: one release, the chip's SHA unit, and the board times itself
- [`32cd180`](https://github.com/ngentil/LoRat/commit/32cd180) Build job: one firmware, LoRat picked at start-up, and four ways back out
- [`aa467a7`](https://github.com/ngentil/LoRat/commit/aa467a7) Build job: Ratcomms LoRat is a separate firmware, installed over USB
- [`f8c27b1`](https://github.com/ngentil/LoRat/commit/f8c27b1) The LoRat firmware lives here: build job updated
- [`71b452a`](https://github.com/ngentil/LoRat/commit/71b452a) LoRat is completely separate: its own firmware and its own app, both here
- [`e877853`](https://github.com/ngentil/LoRat/commit/e877853) Build job: LoRat is a clone of Ratcomms with LoRat as its only link
- [`89ad0bc`](https://github.com/ngentil/LoRat/commit/89ad0bc) Build prompt
- [`0e42c7e`](https://github.com/ngentil/LoRat/commit/0e42c7e) Build job: pins, spelled out
- [`6e78b87`](https://github.com/ngentil/LoRat/commit/6e78b87) README: trademark note
- [`8114152`](https://github.com/ngentil/LoRat/commit/8114152) README: disclaimer at the top
- [`4072455`](https://github.com/ngentil/LoRat/commit/4072455) Disclaimer in every document. Brief draft 9
- [`d20d46a`](https://github.com/ngentil/LoRat/commit/d20d46a) Receiver: answers at a known time, lost, the slots either side, SHA hook; protocol text; firmware protocol and air layer with PC tests
- [`2f48eda`](https://github.com/ngentil/LoRat/commit/2f48eda) Receiver results rerun; firmware sample feed from the capture lanes to the receiver
- [`7be5c43`](https://github.com/ngentil/LoRat/commit/7be5c43) What the S3's SHA unit saves: counted on the emulator ([#2](#issue-2))
- [`3d2a1d4`](https://github.com/ngentil/LoRat/commit/3d2a1d4) Disclaimer on the SHA page
- [`85f4642`](https://github.com/ngentil/LoRat/commit/85f4642) Firmware: console, settings, pins, rules, SHA unit, PSRAM start-up, image build and emulator test; pretend boards with crystals off both ways
- [`c202cb7`](https://github.com/ngentil/LoRat/commit/c202cb7) SHA page: the load on each core, not just both together ([#3](#issue-3))
- [`abd5a78`](https://github.com/ngentil/LoRat/commit/abd5a78) LoRat app (clone of Ratcomms with LoRat as its only link), CI for firmware and app, docs
- [`d8967dd`](https://github.com/ngentil/LoRat/commit/d8967dd) Firmware workflow: quote a step name with a colon ([#12](#issue-12))
- [`d390af8`](https://github.com/ngentil/LoRat/commit/d390af8) App workflow: note on the release build
- [`f14f3bd`](https://github.com/ngentil/LoRat/commit/f14f3bd) Call the boards TX and RX everywhere, not a gate. Brief draft 10
- [`602b8c2`](https://github.com/ngentil/LoRat/commit/602b8c2) README: plainer, and clear that it's all simulated so far
- [`1b84eff`](https://github.com/ngentil/LoRat/commit/1b84eff) Firmware workflow: use esptool 5.7, as the Makefile does ([#12](#issue-12))
- [`7dae200`](https://github.com/ngentil/LoRat/commit/7dae200) Firmware workflow: build beside the PC checks; release only after both pass
- [`980359f`](https://github.com/ngentil/LoRat/commit/980359f) Bench test pages: plainer words, same tests
- [`62e37e0`](https://github.com/ngentil/LoRat/commit/62e37e0) Tidy the repo instructions
- [`7103f8e`](https://github.com/ngentil/LoRat/commit/7103f8e) App workflow: when a push changes the firmware too, release the app only after the firmware's release ([#12](#issue-12))
- [`5215430`](https://github.com/ngentil/LoRat/commit/5215430) Merge remote-tracking branch 'origin/main' into clone
- [`020600d`](https://github.com/ngentil/LoRat/commit/020600d) README: new introduction, and what the simulation runs on
- [`ec78b4f`](https://github.com/ngentil/LoRat/commit/ec78b4f) Merge remote-tracking branch 'origin/main' into clone
- [`0604828`](https://github.com/ngentil/LoRat/commit/0604828) Loudness test: step the amplifier up past the maker's tone setting, and show the chip's own power reading ([#1](#issue-1))
- [`fce2139`](https://github.com/ngentil/LoRat/commit/fce2139) Loudness test: the listener remembers the loudest steady tone until it's read ([#11](#issue-11))
- [`f6b2a94`](https://github.com/ngentil/LoRat/commit/f6b2a94) Leave a built test program out of the repo
- [`a6c2d60`](https://github.com/ngentil/LoRat/commit/a6c2d60) Espressif's transmit setup in the firmware: channel tuning, the whole gain range, and a search for the strongest setting. Steady test tone. Job sheet out, plainer examples ([#1](#issue-1), [#11](#issue-11))
- [`ac3fcf0`](https://github.com/ngentil/LoRat/commit/ac3fcf0) Listen at gain 60, not 24, and make it a setting. Notes on other ways to get range ([#5](#issue-5))
- [`fd1ca2d`](https://github.com/ngentil/LoRat/commit/fd1ca2d) Boards can hear each other through their own breaks; slow mode; the radio's own Wi-Fi and Bluetooth power. The pretend boards now take breaks like real ones ([#1](#issue-1), [#4](#issue-4))
- [`d6bcfd9`](https://github.com/ngentil/LoRat/commit/d6bcfd9) After a new session, wait until both boards have their patterns; spread the retries out; free some fast memory ([#6](#issue-6))
- [`a04d4e1`](https://github.com/ngentil/LoRat/commit/a04d4e1) The replay test makes sure the real message was acted on first ([#12](#issue-12))
- [`967581e`](https://github.com/ngentil/LoRat/commit/967581e) After an install, wait for Restart, with Save log beside it
- [`255075d`](https://github.com/ngentil/LoRat/commit/255075d) Fix the crash at the start of an install when the log is empty ([#12](#issue-12))
- [`2a51e9c`](https://github.com/ngentil/LoRat/commit/2a51e9c) Start-up: PSRAM code out of flash, and a crash report that survives a restart (not tried on a board) ([#7](#issue-7))
- [`0de6d56`](https://github.com/ngentil/LoRat/commit/0de6d56) The board says where its start-up stopped, and starts without that part ([#7](#issue-7))

### 24 December 2026

- [`e31a2d8`](https://github.com/ngentil/LoRat/commit/e31a2d8) Set up the code cache before running anything from flash, and check it can be read ([#7](#issue-7))
- [`dea05d2`](https://github.com/ngentil/LoRat/commit/dea05d2) Set up the PSRAM's pins first, try gentler set-ups if it freezes; the app hears LoRat's answers over USB ([#7](#issue-7), [#12](#issue-12))
- [`33c1ef1`](https://github.com/ngentil/LoRat/commit/33c1ef1) Find out why listening stops: a four-way test at start-up and reasons in the stats; vehicles out of the app; one message at a time ([#8](#issue-8))
- [`78e55ae`](https://github.com/ngentil/LoRat/commit/78e55ae) Compare with ESP-NOW is gone from the app's Tools
- [`53b3a13`](https://github.com/ngentil/LoRat/commit/53b3a13) Listening no longer stops early: core 0 starts no work once its bank is full ([#8](#issue-8))
- [`6441976`](https://github.com/ngentil/LoRat/commit/6441976) Slow mode keeps up: core 0 allows time for the step that's coming, not the slowest one ([#3](#issue-3), [#9](#issue-9))
- [`03af1e4`](https://github.com/ngentil/LoRat/commit/03af1e4) Timing test: the slowest step checked is 80 us, where nothing is lost ([#9](#issue-9))
- [`7cab656`](https://github.com/ngentil/LoRat/commit/7cab656) Challenges thus far, with a summary and a roadmap in the README
- [`8dc17ee`](https://github.com/ngentil/LoRat/commit/8dc17ee) Status: run on a board, not yet board to board. Keep the challenges log and roadmap up to date after every test
- [`e1d6d1b`](https://github.com/ngentil/LoRat/commit/e1d6d1b) Brief draft 11: the design only, with test status left to the README and the challenges log
- [`16734c4`](https://github.com/ngentil/LoRat/commit/16734c4) Say simulated boards, not pretend boards
- [`667ab24`](https://github.com/ngentil/LoRat/commit/667ab24) Reading fits in the time there is, and boards agree on the time ([#13](#issue-13), [#14](#issue-14), [#16](#issue-16))
- [`f436229`](https://github.com/ngentil/LoRat/commit/f436229) Challenges log: slow mode on a board, reading a message, and clocks that didn't agree
- [`a1729d5`](https://github.com/ngentil/LoRat/commit/a1729d5) Half the work for the filter, a third less for listening, and cores that rest ([#3](#issue-3), [#15](#issue-15), [#16](#issue-16))
- [`5f16ce0`](https://github.com/ngentil/LoRat/commit/5f16ce0) Challenges log: half the work, why core 0 was slower, and shorter breaks
- [`c47003c`](https://github.com/ngentil/LoRat/commit/c47003c) Search the whole crystal error at first meeting, show it, and find the loudness test's tone by itself ([#11](#issue-11), [#17](#issue-17))
- [`6aaea2c`](https://github.com/ngentil/LoRat/commit/6aaea2c) Log the search fix and what's next
- [`8763030`](https://github.com/ngentil/LoRat/commit/8763030) Quick find: a plain tone in front of the first messages, on its own button ([#18](#issue-18))
- [`cc7c488`](https://github.com/ngentil/LoRat/commit/cc7c488) Log quick find and what's next
- [`fc85588`](https://github.com/ngentil/LoRat/commit/fc85588) Pilot carrier: its own live page with a lighthouse, and a plain explanation under everything on LoRat's pages
- [`16dec9d`](https://github.com/ngentil/LoRat/commit/16dec9d) Free 9 KB of the chip's fast memory, and count how much stack is never used ([#19](#issue-19))
- [`1fc2615`](https://github.com/ngentil/LoRat/commit/1fc2615) One word for each thing: a glossary, and the app and docs to match. Simulated against real world, and a rat
- [`7bb9f11`](https://github.com/ngentil/LoRat/commit/7bb9f11) Log rule: simulation improvements count too, marked as simulated
- [`d09fbc7`](https://github.com/ngentil/LoRat/commit/d09fbc7) App: a test report that fills itself in, with the raw log underneath
- [`0f00630`](https://github.com/ngentil/LoRat/commit/0f00630) Link test: one tap for both boards, steps that tick off, reports that compare. A TX now gets told about its RXs ([#12](#issue-12), [#20](#issue-20))
- [`9fce3bb`](https://github.com/ngentil/LoRat/commit/9fce3bb) Log the TX fault and the link test, and test the phone swap
- [`c64aa27`](https://github.com/ngentil/LoRat/commit/c64aa27) Design brief, draft 12: easier to read. One-page version up front, the idea first, the detail after
- [`718d1ad`](https://github.com/ngentil/LoRat/commit/718d1ad) Fixed: setups could never be saved, as LoRat's version was compared with Ratcomms'. The firmware gets the live input test ([#21](#issue-21))
- [`e6824e5`](https://github.com/ngentil/LoRat/commit/e6824e5) Challenges log: no board's setup could be saved

### 25 December 2026

- [`0c2e8e1`](https://github.com/ngentil/LoRat/commit/0c2e8e1) Saving an RX in slow mode no longer fails, and two false warnings are gone ([#12](#issue-12), [#22](#issue-22))
- [`a5af1d9`](https://github.com/ngentil/LoRat/commit/a5af1d9) Challenges log: saving an RX in slow mode
- [`054dce4`](https://github.com/ngentil/LoRat/commit/054dce4) Challenges log: boards waiting in the installer at power-up, and normal mode on a real board
- [`744ecc3`](https://github.com/ngentil/LoRat/commit/744ecc3) Challenges log: an RX has read a message from its TX
- [`99b2a69`](https://github.com/ngentil/LoRat/commit/99b2a69) The board's page says whether its peer has been heard ([#12](#issue-12))
- [`d714e55`](https://github.com/ngentil/LoRat/commit/d714e55) Challenges log: the board's page and its peer
- [`37ca530`](https://github.com/ngentil/LoRat/commit/37ca530) The link test carries on while other pages are open, and its report includes the earlier ones ([#24](#issue-24))
- [`ac5e8be`](https://github.com/ngentil/LoRat/commit/ac5e8be) Challenges log: a reported lock, and how one is lost
- [`8443e4a`](https://github.com/ngentil/LoRat/commit/8443e4a) Challenges log: the RX has heard its TX again, after a restart
- [`d3a7509`](https://github.com/ngentil/LoRat/commit/d3a7509) Challenges log: a second offset reading that agrees with the first
- [`1508019`](https://github.com/ngentil/LoRat/commit/1508019) Saving a setup keeps where a peer was found, and connecting waits for a board that's sending
- [`7f67b4e`](https://github.com/ngentil/LoRat/commit/7f67b4e) A new time slot's patterns no longer stop the radio: 32 at a time, one trip to PSRAM a row ([#25](#issue-25))
- [`3ab14c8`](https://github.com/ngentil/LoRat/commit/3ab14c8) The link test waits for a busy board and a lost lock, and says when a lock is one way only ([#26](#issue-26))

### 26 December 2026

- [`98be0d2`](https://github.com/ngentil/LoRat/commit/98be0d2) Challenges log: the first pings, and why the radio kept stopping after a lock. The clock test waits for the time check
- [`02a3070`](https://github.com/ngentil/LoRat/commit/02a3070) A dropped lock is noticed and comes back sooner, a clock that jumps is put right, and a health check over the air ([#12](#issue-12), [#27](#issue-27), [#28](#issue-28))
- [`001278c`](https://github.com/ngentil/LoRat/commit/001278c) Challenges log: links to the relock and clock fixes
- [`44478c8`](https://github.com/ngentil/LoRat/commit/44478c8) The app suggests RST when a peer stays silent. Challenges log: a shorter stay after a drop was worse ([#12](#issue-12))
- [`e03e5c2`](https://github.com/ngentil/LoRat/commit/e03e5c2) Challenges log: link to the RST hint
- [`8d31794`](https://github.com/ngentil/LoRat/commit/8d31794) A lock comes back sooner after a big jump: answers are listened for in five places ([#28](#issue-28))
- [`b6dff5b`](https://github.com/ngentil/LoRat/commit/b6dff5b) Challenges log: link to the big jump fix
- [`466d6a6`](https://github.com/ngentil/LoRat/commit/466d6a6) Read and set a peer's TX power and RX gain over LoRat. It goes back by itself after 300 seconds if no ping is answered ([#12](#issue-12))
- [`8e36763`](https://github.com/ngentil/LoRat/commit/8e36763) Challenges log: link to setting a peer's power and gain
- [`00b0295`](https://github.com/ngentil/LoRat/commit/00b0295) Automatic power and gain, lights of LoRat's own, downloads for the flasher and simulation, and a README that reads like a wiki ([#12](#issue-12))
- [`0f8a2eb`](https://github.com/ngentil/LoRat/commit/0f8a2eb) Challenges log: links to the automatic power and gain
- [`a9ce496`](https://github.com/ngentil/LoRat/commit/a9ce496) Real boards answer 750 of 750 at RX gain 35 to 40, results of the link test, and a new opening for the README
- [`e1b6b65`](https://github.com/ngentil/LoRat/commit/e1b6b65) Restart and start from scratch, here or over LoRat, the usual RX gain is 40, single steps, and room on core 0's stack ([#12](#issue-12), [#29](#issue-29))
- [`6c0b514`](https://github.com/ngentil/LoRat/commit/6c0b514) Challenges log: links to restart and start from scratch
- [`7deeb09`](https://github.com/ngentil/LoRat/commit/7deeb09) A first lock in under 2 minutes on simulated boards: answers go to the caller's own frequency, and a failed update can be tried again without wiping ([#12](#issue-12), [#30](#issue-30))
- [`5e5cef6`](https://github.com/ngentil/LoRat/commit/5e5cef6) Challenges log: links to the quicker first lock
- [`d361e64`](https://github.com/ngentil/LoRat/commit/d361e64) Chat between two boards, / commands, a tidier app, and setup for messaging or automation ([#31](#issue-31))
- [`b2629a7`](https://github.com/ngentil/LoRat/commit/b2629a7) Challenges log: links to chat
- [`db1dbd9`](https://github.com/ngentil/LoRat/commit/db1dbd9) A first lock no longer chases a false tone, and chat commands for the settings ([#30](#issue-30))
- [`14f7d3c`](https://github.com/ngentil/LoRat/commit/14f7d3c) Challenges log: links to the false tone fix
- [`09ce2bf`](https://github.com/ngentil/LoRat/commit/09ce2bf) Chat commands say which board: /txpower --s 6, a drop-down that goes a step at a time, and a page that lists them all
- [`20f4640`](https://github.com/ngentil/LoRat/commit/20f4640) A first lock no longer gets in its own way, and the first test from a parked car ([#30](#issue-30))
- [`1394692`](https://github.com/ngentil/LoRat/commit/1394692) Challenges log: links to the third fix for a first lock

### 27 December 2026

- [`ca62bd6`](https://github.com/ngentil/LoRat/commit/ca62bd6) Looking for a peer, a board ignores a tone that never stops ([#30](#issue-30))
- [`3459e03`](https://github.com/ngentil/LoRat/commit/3459e03) Challenges log: links to the fourth fix for a first lock

### 28 December 2026

- [`35f5f92`](https://github.com/ngentil/LoRat/commit/35f5f92) The receive filter is no longer wide open, and full reports from every peer ([#33](#issue-33))
- [`c39e913`](https://github.com/ngentil/LoRat/commit/c39e913) A board is no longer deaf for most of a minute after it starts ([#34](#issue-34))
- [`79e45d6`](https://github.com/ngentil/LoRat/commit/79e45d6) A first lock's answers go out on time, and no more false tones from the radio's offset ([#35](#issue-35), [#36](#issue-36))
- [`199edec`](https://github.com/ngentil/LoRat/commit/199edec) A plainer README without tables, and a Python example that runs as written
- [`5de7947`](https://github.com/ngentil/LoRat/commit/5de7947) A web flasher: install or update LoRat from the browser
- [`e2dc8ba`](https://github.com/ngentil/LoRat/commit/e2dc8ba) Boards no longer call each other at the same moment, and no more restart just after starting ([#37](#issue-37), [#38](#issue-38))
- [`3af6e80`](https://github.com/ngentil/LoRat/commit/3af6e80) A lost lock keeps its session, the radio switches faster, and a radio that doesn't start tries again ([#39](#issue-39), [#40](#issue-40), [#41](#issue-41))

### 29 December 2026

- [`c16cfbc`](https://github.com/ngentil/LoRat/commit/c16cfbc) Strong signals are read as well as faint ones, and the usual RX gain is 60 ([#43](#issue-43))
- [`1589e23`](https://github.com/ngentil/LoRat/commit/1589e23) Old recordings no longer work, lost locks come back faster, and boards take turns ([#44](#issue-44), [#45](#issue-45), [#46](#issue-46), [#47](#issue-47))
- [`63a25ae`](https://github.com/ngentil/LoRat/commit/63a25ae) Old recordings no longer lead a locked board away or split a pair, and the docs match the boards ([#48](#issue-48))
- [`f8a9809`](https://github.com/ngentil/LoRat/commit/f8a9809) A timeline: every issue, its cause, each fix and whether it worked, and every commit
- [`d07fc53`](https://github.com/ngentil/LoRat/commit/d07fc53) A walk test: about 180 metres on foot, 250 at the very edge, and cold air moves the frequency
- [`22bdd8e`](https://github.com/ngentil/LoRat/commit/22bdd8e) The README links to the boards' daily temperature tables
- [`470dba4`](https://github.com/ngentil/LoRat/commit/470dba4) A lock now survives a board cooling down, and a short summary of LoRat for AI agents

### 30 December 2026

- [`f28169e`](https://github.com/ngentil/LoRat/commit/f28169e) Boards nearly 30 kHz apart can find each other again, each keeps a black box, and the light is dim at night
- [`eda594d`](https://github.com/ngentil/LoRat/commit/eda594d) Fainter signals are heard: three more bits of every sample are kept

### 31 December 2026

- [`b9afc98`](https://github.com/ngentil/LoRat/commit/b9afc98) An RX can be updated over LoRat, boards have room for two firmwares, and a nap that didn't end is fixed
- [`ea670b9`](https://github.com/ngentil/LoRat/commit/ea670b9) Boards record how noisy it is around them, to find why messages go missing in bunches
