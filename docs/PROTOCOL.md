# The LoRat protocol, version 1

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md).

**Status: draft for review, 23 December 2026. Not built, not on air.** The numbers come from [a simulation](../results/protocol.json). Nobody outside the project has checked the security yet.

## The idea

**The protocol doesn't sit on top of the signal. It's baked into it.**

Most radios work in layers. The signal carries bits and doesn't know what they mean. The addresses, message numbers, "got it" and security are more bits, packed around the message. The receiver takes in the packet, then checks it.

LoRat has no layers. Who it's from, who it's for, which message it is, what it means and the proof that it's real all go into HMAC with the key, and **what comes out is the pattern of tones**. If the RX recognises the pattern, all of that is
true at once. If any of it is wrong, the pattern doesn't fit. There's nothing to unpack and nothing separate to attack.

It's still a protocol: it has rules for who talks, when, and what counts as an answer. Radio people call a signal and its rules together an **air interface**.

This kind of security is called **transmission security (TRANSEC)**: protecting the signal itself, not just the words inside it. Military radios do it by letting a secret key choose their frequencies. That isn't new, and neither is HMAC.
LoRat's part is putting the whole conversation into the pattern, so the pattern also proves who sent it and what it says.

There's a version with drawings in [the design brief](LoRat-design-brief.pdf), pages 6 to 9 and 12 to 16.

### Compared with TCP

TCP makes sure messages arrive, in order, once, and that the sender knows. It does that with a header on every packet. LoRat does the same jobs with **no header**.

| Job | TCP | LoRat |
|---|---|---|
| Who it's from and for | Addresses and ports | Baked in, and each pair of devices has its own key |
| Order, and no repeats | Sequence number | Baked in |
| Damage | Checksum | A damaged pattern doesn't pass |
| "Got it" | ACK | A pattern of its own, made from the message it answers |
| Lost messages | Send again | Send again, with the try number baked in |
| Opening a connection | Three-way handshake | A listen-up in front of every message |
| Is it there? | Ping (that's ICMP, not TCP) | A built-in command |
| Lots of messages at once | Window | Left out: one message at a time |

## Words we use

The rest are in the [glossary](GLOSSARY.md).

| Word | Means |
|---|---|
| **Tone** | One short burst on one frequency |
| **Symbol** | 64 tones in a row, 140 ms on the ESP32-S3. One symbol carries one byte |
| **Byte** | A number from 0 to 255 |
| **Message** | A listen-up, then 1 to 64 bytes |
| **Command** | A byte with a name, such as "on" |
| **Baud** | Symbols per second. LoRat is about 7 baud, which is 57 bits a second |

## Bytes underneath, names on top

**LoRat carries bytes. It doesn't care what they mean.** Commands are names for certain bytes, so new ones can be added without changing the radio, the signal or the security.

There are only three kinds of symbol. `tx` and `rx` stand for the two boards' names: TX is the one sending the message, RX the one answering it.

| Symbol | What goes into the pattern, as well as the key and the time slot |
|---|---|
| Listen up | `v1/tx>rx/listen up` |
| Byte | `v1/tx>rx/data/number/try/position/every byte before it/this byte/more or last` |
| Answer byte | `v1/rx>tx/answer/number/try/position/every byte before it/this byte/more or last` |

- **Number** counts messages within a time slot, from 0. **Try** goes from 0 to 4. Bytes are written in hex inside the pattern.
- Each byte's pattern depends on every byte before it. Nobody can swap, drop or add one, and the last symbol proves the whole message.
- The direction is baked in, so one side's symbols can't be bounced back at it.
- After a power cut the key changes: see [lost clocks](#lost-clocks).
- **Each pair's key is its own.** It's made from the link key, which both boards got at pairing: HMAC-SHA256 over `lorat-v1/` and both board names. The link key itself never makes a pattern.
- Board names can't contain `/` or `|`.

## What the first byte means

The first byte says what kind of message it is. This list is public and still a proposal. Knowing it doesn't help without the key.

| First byte | Name | What follows |
|---|---|---|
| 0 | Raw data | Up to 63 bytes of anything. LoRat doesn't look at them |
| 1 to 5 | open, close, stop, on, off | Nothing |
| 16 | input | 1 byte: the input's number times 2, plus 1 if it's on |
| 32 to 34 | temperature, humidity, vibration | 2 bytes |
| 64 | text | Up to 63 bytes of UTF-8. An emoji is 4 |
| 128 to 239 | **Yours**: 112 names set in the app | Nothing, or up to 63 bytes |
| 240 to 244 | ping, signal, status, time, dummy | See [built-in tools](#built-in-tools) |
| 245 to 247 | health, levels, restart | See below |
| 248 | chat | Part of a longer text, see [chat](#chat) |
| 249 | report | See [full reports](#full-reports) |
| 250 | clock | The time of day, from a board that was given it. See [passing on the time](#passing-on-the-time) |
| 251 | update | New firmware for an RX. See [updating an RX](#updating-an-rx) |
| The rest | Spare, for later | |

- **A board that doesn't know a byte answers "unknown"** and does nothing. So old boards cope when new names are added.
- Temperature is in tenths of a degree, as a signed 2-byte number: 21.5 is 215, sent as 0, 215. Humidity is in tenths of a percent. The units for vibration aren't decided.

## Sending a message

```
Command:      TX [listen up][on]                            RX [done]      0.43 s
Yours:        TX [listen up][pump on]                       RX [done]      0.43 s
Temperature:  TX [listen up][temperature][0][215]           RX [done]      0.71 s
Text:         TX [listen up][text][h][e][l][l][o]           RX [done]      1.13 s
Raw data:     TX [listen up][raw][any 16 bytes]             RX [done]      2.67 s
```

1. The TX sends a **listen up**, then the bytes straight after it.
2. The RX only ever listens for listen-ups. When it hears one, it knows the exact timing and how far apart the two crystals are, so it only has to look in one place for the rest.
3. The RX takes the bytes one at a time. If one isn't clear enough, it throws the message away and stays quiet.
4. When the last one is in, the RX acts, then answers. The first answer byte is **done** (0), **refused** (1), **busy** (2) or **unknown** (3). More bytes can follow, up to 64 in all.
5. No answer: the TX waits 50 to 300 ms, picked at random, and sends it all again with the next try number. Each try after that can wait up to 250 ms longer. In slow mode all these waits are four times as long, as the messages are. An RX also leaves its TX a turn between tries, so two boards that both have something to say don't keep clashing. Five tries, then it stops.
6. The RX remembers the last number it accepted. The same number again gets the same answer again, but **it doesn't act twice**. Lower numbers and older slots are ignored.

**No answer doesn't mean it didn't happen.** The answer can be the part that got lost. The TX says "No answer. It may have worked", never "Failed". Asking for its [status](#built-in-tools) settles it.

Someone without the key can't read any of it. They can still see that something was sent, when, and how long it was.

## Built-in tools

| Tool | What comes back after "done" | Time |
|---|---|---|
| **Ping** | Nothing. "Done" means "I'm here". The TX shows how many tries it took | 0.43 s |
| **Signal** | 2 bytes, how strong the RX heard you: RSSI in dBm, and SNR in dB. The question can carry the same 2 bytes, to say how you heard the RX | 0.71 s |
| **Status** | 1 byte: battery (mains, good, low, nearly flat), health (fine, warning, fault), main output on or off, and whether it has restarted since last asked | 0.57 s |
| **Health** | 5 bytes: the other board's chip temperature, minutes since power-up, locks dropped and clock jumps. Older firmware answers "unknown" | 1.13 s |
| **Power and gain** | 4 bytes: the other board's TX power in dBm, boost, RX gain, and whether the last change was kept, is on trial or went back. The same message can [set them](#setting-a-peers-power-and-gain). Older firmware answers "unknown" | About 1 s |
| **Report** | 23 bytes, in each of two halves: nearly everything the other board counts. See [full reports](#full-reports). Older firmware answers "unknown" | Not timed on a board |
| **Restart** | 1 byte: how many seconds until it goes. It can also [start from scratch](#restarting-a-peer). Older firmware answers "unknown" | About 0.6 s |
| **Time** | 2 bytes: the other board's clock, to about a thousandth of a second | 0.71 s |
| **Dummy** | Nothing, and the board does nothing. Off to start with, see [below](#dummy-messages) | 0.43 s |
| **Roll call** | Who's there and who isn't. It's a ping to each board in turn, with that board's own key | 0.43 s a board |

**Signal**
- Strength is sent in 1 dB steps, from -150 to +105 dBm. Above the noise goes in half dB steps, from 0 to 127.5.
- **Fine steps don't make it exact.** An S3's radio isn't a measuring instrument, and nobody has checked how far out it is. Use it to compare: before and after moving an aerial, or one spot against another.
- The TX measures the answer as well, so you see both directions.

**Time**
- The board that **asks** gets corrected. The other one says how long after the start of the asker's time slot it heard the listen-up. Pick one board in the group to keep the time.
- The answer has to land at the exact moment it's expected. If someone holds a message back and plays it late, the answer is late too, and it's ignored.

**Roll call**
- The app shows the name you gave each board, with its RSSI. The board's ID isn't sent as data: it's baked into the answer, so it can't be faked.
- It finds boards you've already paired, and says which ones are missing. It can't find strangers, and strangers can't use it to find you.
- Ten boards take about 4 seconds if they all answer first time. Missing ones take longer, because each gets its five tries.
- A board that's asleep doesn't answer.

### Full reports

A board can ask each of its peers for everything it can say, every so often, and keep the last day of answers. It's off to start with. `report_min` in the LoRat settings turns it on: 5 to 1440 minutes. A peer that isn't locked is passed over, and other messages go first.

The question is byte 249, the page wanted (0 to 2), then the RSSI and SNR the asker hears the peer at, as in a Signal message. The answer is "done", the page, then 22 bytes. Numbers of two bytes or more have the big end first, and one that's too big stays at the most it can say.

| Byte | First half (0) | Second half (1) |
|---|---|---|
| 2 to 4 | Chip temperature now, hottest and coldest since power-up, in °C plus 40 | 2 and 3: messages answered first try. 4 starts the next one |
| 5 to 7 | Minutes since power-up | 4 and 5: answered after more tries. 6 and 7: not answered |
| 8 | Locks dropped | 8 and 9: new messages heard |
| 9 | Bits: 0 has a clock, 1 slow mode, 2 may switch outputs, 3 too hot. 4 up: automatic off, watch or on | 10 and 11: repeats heard |
| 10, 11 | TX power in dBm, RX gain | |
| 12, 13 | RSSI in dBm plus 150, and SNR times 2, as it hears the asker | 12 and 13: how busy cores 0 and 1 are, in percent |
| 14, 15 | Lowest and highest SNR since the last report | 14: RX duty cycle in percent. 15 and 16: failed radio runs |
| 16, 17 | CFO in tens of Hz, signed | 17 and 18: late sends |
| 18, 19 | Minutes locked | 19: clock jumps |
| 20, 21 | How long that lock took, in seconds | 20: inputs that are on, a bit each. 21: outputs that are on |
| 22, 23 | The firmware's build number | 22 and 23: times it would have switched an output |

A third page (2) says how noisy it is around the board. An older board refuses it, which does no harm.

| Byte | Third page (2) |
|---|---|
| 2 to 4 | The background now, and its lowest and highest since the last report, in half dB. The scale is the board's own and moves with its gain, so compare a board only with itself |
| 5 | Bursts: how much of the time the whole band was at least 3 dB louder than usual, in percent |
| 6 | How many minutes follow, up to 17 |
| 7 to 23 | A byte for each minute, the newest first. Top half: how far the background was above its lowest, in dB. Bottom half: the worst 5 seconds of bursts, in steps of 4% |

The first two pages have been answered by a real board many times. The third has only been tried in simulation.

### Setting a peer's power and gain

The message is byte 246. Alone, it asks. With two bytes more, it sets: TX power in dBm (0 to 20, or 255 to leave it), then RX gain (20 to 76, or 0 to leave it).

A bad setting could cut the link with nobody near the board. So the board that's being changed looks after itself:

1. It answers first, then changes over.
2. It pings the board that asked, about every 10 seconds. An answer shows both directions still work, so it keeps the setting and saves it.
3. If none is answered in **300 seconds**, it goes back to the old setting. A restart before then brings the old one back too.

- With three bytes more, it sets [automatic](#automatic-power-and-gain): 255, 0, then 1 for off, 2 for watch or 3 for on. It's on trial the same way: automatic waits while the board's own power and gain are proven. Boards before 0.1.46 refuse it.
- Power still goes up only 2 dB at a time. Anything more is refused, and the answer says what the board has now.
- A second change during a trial gets "busy". A change made over USB ends the trial.
- Setting the power turns boost off. Boost can't be set over LoRat.
- Any board with the pair's key can do this, TX or RX. A TX with several RXs only checks with the one that asked, so the others could still lose it.

### Restarting a peer

The message is byte 247 and one more: 0 to restart, 1 to start from scratch, 2 for "I'm about to restart".

- The answer is "done" and the seconds until it goes: 8 in slow mode, 4 in normal. Then it restarts, with its outputs off.
- **From scratch** also forgets its peers' frequencies and goes back to the usual RX gain. The key, peers, TX power and mode stay.
- It says no in its first minute, so it can't be kept restarting, and while it's holding an output on.
- The other board doesn't count this as a dropped lock, and calls it as soon as it's gone.
- It only works while the two are locked. A board that can't hear needs its RST button.

### Chat

A chat message is up to 280 bytes of UTF-8, which is 140 letters, or fewer if they're emoji. It goes in parts: up to 60 bytes each, or 20 in slow mode. Each part is a message of its own, with its own answer:

| Byte | What it is |
|---|---|
| 0 | 248 |
| 1 and 2 | The message's number. It goes up by one each time, from a random start |
| 3 | Which part this is, from 0, times 16. Plus how many parts there are, minus 1 |
| 4 on | The text |

- **Parts go in order.** A part the board already has gets "done" and nothing else happens. One that doesn't follow on gets "refused", and the sender starts that message again.
- **Each try is in the slot it's sent in,** unlike every other message, because a long part can outlast its slot. This is only safe because of the number in bytes 1 and 2.
- **They take turns.** A board waits 4 seconds after hearing its peer before it sends a part, or 2.2 in normal mode. After sending one it waits 2.5 seconds more, or 0.9, so the other board can go first. After a clash, the RX does the extra waiting.
- A message waits until the two are locked, and is given up after 10 minutes with nothing getting through.
- "Delivered" means the other board has all of it, not that anyone has read it. A board remembers the last 16 messages, in memory only, and a restart forgets them.

### Automatic power and gain

> **Leave this off for now.** It takes an unclear signal to mean a weak one. Until the fix in [43](CHALLENGES.md#43-a-strong-signal-was-read-worse-than-a-faint-one) it often meant a strong one. On a real board it went badly, and hasn't been tried since. In simulation fixed settings now do as well or better: full power and gain 60.

Each board can look after its own TX power and RX gain. It's a setting on each board: **off** (as it comes), **watch** (log what it would do, change nothing) or **on**. The code is [`firmware/src/auto.c`](../firmware/src/auto.c). It works with one peer so far.

**What it goes by.** With this on, check-ins are Signal messages, so both boards learn how well they hear and are heard. The SNR a board reports is a rough score of how far the tones stood out, not a measured SNR. On real boards it has moved a lot at the same strength. So the board doesn't trust it to say what's wrong: it tries a change and sees if the score gets better.

It averages four readings, then makes one change at most:

| What it sees | What it does |
|---|---|
| A message so strong that the receiver is nearly swamped | RX gain down 6, at once |
| The peer hears it weakly, or messages need more tries | TX power up 2 dB. Then no power down for a while |
| It hears the peer weakly | Tries RX gain 6 up, or down if up was no good. Not clearly better: it goes back |
| The peer hears it with plenty to spare, four times running | TX power down 2 dB |
| The lock drops, or nothing is answered for 300 seconds | Back to your TX power, and the last RX gain that worked |
| Still no lock | Every other turn it tries a different RX gain |

- **It never goes above the TX power you've set.** Your settings are where it starts, and what it picks isn't saved.
- While it's on, a peer can read its power and gain but not set them. A peer can turn it off, or on.
- **All the numbers are in one list,** `auto_set`, and can be changed over USB without new firmware. The first ones are guesses. `{"cmd":"lorat","do":"auto"}` shows them, and the last 24 changes with the reason for each.
- It doesn't tune its own numbers. That's done by hand, from logs.

### Passing on the time

A board given the time of day by a phone or a PC passes it on to its peers: byte 250, then 4 bytes, the seconds since 1 January 2020 in local time, big end first. It sends it once a peer has been locked for 30 seconds, again after a new lock (at most every 10 minutes), and otherwise twice a day.

A board takes a peer's time only if no phone or PC has given it one itself, and doesn't pass that on again. The time slots don't follow it: they have their own, [above](#built-in-tools). Older firmware answers "unknown".

### Updating an RX

In simulation only so far, apart from the signal test. A TX sends an RX the changes between its firmware and a new one. Byte 251, then a step or a piece. A TX refuses all of it: it's only updated by USB.

| Second byte | Name | What follows |
|---|---|---|
| 0 | ask | The size (3 bytes), the first 8 bytes of the changes' SHA-256, then the first 4 of the old firmware's and of the new one's. The answer has how much the RX has already, and how clearly it hears the TX. Or why not: another version, no room, too big, or busy |
| 1 | fast | Go to normal mode |
| 2 | finish | It's all sent: check it and put it together |
| 3 | start | Restart on the new one |
| 4 | stop | Forget it |
| 128 and up | piece | The top bit, then where it goes (23 bits), 1 byte of the changes' SHA-256, and up to 59 bytes in normal mode. The answer is how much the RX has without gaps |

1. **Signal test.** The TX asks up to 4 times. If either board's SNR score for the other is under 40, that's the end of it.
2. **Normal mode.** They agree on it, then both change. The first 5 pieces must get through in 10 tries, or they go back to slow.
3. **Pieces, in order.** From their times the TX works out how long is left.
4. **Together.** The RX checks the SHA-256 of the changes, builds the new firmware beside the old one, and checks what's in its flash.
5. **On trial.** It restarts on the new one, and keeps it once it's been locked for 10 seconds. After 10 minutes without that, it goes back.

If they lose each other, the RX goes back to slow mode after 90 seconds and the TX after 75, find each other there, and carry on where they were. The TX gives up after 30 minutes without getting anywhere. Chat, reports and other traffic wait. An RX that's holding an output on refuses to restart.

It's sent like every other message, with the pair's key and used once. There's no separate signature on the firmware, so whoever has the TX can update its RXs.

### Dummy messages

Nobody without the key can read LoRat, but anyone with a receiver can see that *something* was sent. Over a few weeks that shows when people come and go. Dummy messages hide the real ones among fakes.

- **Off by default.** It's a setting on each board, TX and RX, and either one can send them.
- **How often:** from about every 5 seconds to about every 24 hours. That's an average, and it starts at about 5 minutes when you switch it on. The gaps are random, because a steady beat would make a real press stand out.
- **The board knows it's a dummy.** It's byte 244, made with the same key as everything else. The other board recognises it, answers "done" and does nothing else.
- **It looks the same on air as a real command.** It doesn't need a second key, because nobody without the key can tell the two apart.

**What it costs and what it can't do**
- At every 5 seconds the air is busy about 9% of the time, and a real press may wait up to half a second for a dummy to finish. More often also means more battery.
- Rare dummies hide little. One a day won't cover someone coming home.
- Longer messages, such as text and readings, take longer on air than a dummy, so those still stand out.
- A TX that's asleep can't answer an RX's dummy, and a dummy with no answer looks different. Battery TXs should start them, or leave them off.
- It doesn't hide where the board is.

**Left out on purpose:** network addresses, ports and passing messages along, as IPv4 has. Boards talk straight to boards they're paired with. Passing messages on would be a separate design.

## How the RX keeps up

It goes a step at a time, so it never checks everything at once.

| While it hears | Patterns to check | Why |
|---|---|---|
| Listen up, all day long | 3 | This time slot, and one either side |
| The first byte | 10,240 | 256 bytes, more or last, any of the next 4 message numbers, any of 5 tries |
| Each byte after that | 512 | 256 bytes, more or last. The number and try are settled by then |

**Drift.** Crystals drift as a board warms up. So the RX reads each byte after the first at three shifts: where the last one was, and half a spot (229 Hz) either side. An answer has no listen-up in front of it, so its first byte is read at seven, up to 1.4 kHz either way. Every shift is another chance for luck, so all but the usual one have to pass the first byte's higher mark. Together they add less than a third to the odds of a wrong byte.

**It fits on a plain S3, on paper.** We [ran the code on an emulated one](S3-SPEED.md). The busiest moment is about 66% of the chip, counting the work of catching the radio samples. The first-byte patterns are worked out ahead of time, and need about
2 MB of extra memory (PSRAM). Not measured on a real board.

## What the simulation says

| Tone strength | One byte and answer, first try | Within 5 tries | "hello" and answer, first try | Within 5 tries |
|---|---|---|---|---|
| 3 dB | 75 in 100 | More than 99 | 54 in 100 | 98 |
| 4 dB | 99 in 100 | All of them | 98 in 100 | All of them |

- **What bytes cost:** at 3 dB, 75 in 100 get through first time, against 86 with the fixed list. That's about a third of a dB. By 4 dB there's almost no difference.
- **Range:** about the same signal as the single symbol in the design brief (4.5 dB), even though the answer has to get back too.
- **Reading bytes:** 500 first bytes and 500 later ones sent at 5 dB, all read right. At 2 dB, most first bytes were "not sure" (347 of 500), and **none were read wrong**.

These treat each try as a fresh chance. In real life a bad spot stays bad, so more tries will help less than this. The 10 ms to turn round from sending to listening is a guess.

| Pass mark set for | |
|---|---|
| False listen-up | One an hour |
| False message | One in 100 years, with someone attacking non-stop |
| False answer | One in a billion messages |
| Wrong byte | One in a billion bytes |

## Attacks

| Attack | What happens |
|---|---|
| Making something up, or blasting every frequency | Pure luck, at the odds above |
| Playing a recording back | Ignored: that number has been used, or its slot has passed |
| Recording a message the RX never heard, and playing it later | **Works until the slot runs out**, unless a newer message got through first. Short slots limit it. Not solved |
| Playing back a listen-up | Wakes the RX for a moment. Does nothing |
| Faking "done" | One in a billion |
| Watching when you send | They can see something was sent, but not what. [Dummy messages](#dummy-messages) help hide when |
| Stealing a board | Its keys can be read out unless the chip is locked. Each pair has its own key, so only that board's pairs are lost: remove them |
| Jamming | Always possible with any radio. The TX says it got no answer |

## Lost clocks

A board that loses power forgets the time and which numbers have been used. Until it knows the time again it must not act on anything. It works the same way round for a TX or an RX:

1. The board that lost its time picks **4 random bytes** and sends them after a "lost" listen-up, `v1/tx>rx/lost`. That has no time slot in it (slot 0), so it works without a clock.
2. The other board answers with the time slot, as 3 bytes, and **4 random bytes of its own**. The first board's random bytes are baked into those patterns, so an old answer doesn't fit.
3. The first board takes the time only if everything fits.
4. From then on both use a **session key**: HMAC-SHA256 of the pair's key over `v2/session/`, the first board's random bytes in hex, `/`, and the other's. Every listen-up, byte and answer is made with it, until one of them loses power again. Nothing gets longer, so
   the RX has no more work to do.

- **Both boards put in random bytes.** With only the caller's, playing back an old "lost" brought the old session back on the other board, and commands recorded in it worked again. Firmware up to the version after 0.1.53 has that fault. The new answer can't be read by that firmware, so both boards must be updated together.
- **The other board keeps its old session until a message arrives in the new one.** Otherwise anyone could play back an old "lost" and knock a pair apart. It listens in the new session for 6.5 seconds in normal mode, or 14 in slow mode, and goes back to the old one if nothing comes. Each "lost" it answers starts that time again, but only for the first 13 seconds, or 28 in slow mode, so played-back ones can't keep it there.
- **If a trial comes to nothing,** the board listens in the old session. A new message there shows that the "lost" wasn't real, and more of them are ignored for 30 seconds, or 60 in slow mode. After two failed trials in a row it asks with a ping, two tries at most. With no answer the peer probably did restart, so the next "lost" is taken for good.
- **If the time slots ever go backwards,** the sessions end, as recorded messages would fit again. The count starts again about every 46 days.
- **If both have lost the time,** the TX's time wins: from the phone if it has been connected, or counting from 1.
- **A TX that was asleep** misses the "lost" message. So when a TX gets no answer after its five tries, it sends one of its own.
- **Two boards that start together** would call together, and neither can hear while it sends. So the RX calls at once and calls often. The TX first listens for 1.5 to 2.5 seconds, or about 0.4 if it has met its RX before. In slow mode that's four times as long.
- **The first message in a new session** waits 1 second in slow mode and 2 in normal, while the other board works out the new patterns.

### Check-ins, and getting a lock back

A locked pair that has nothing to say wouldn't notice that the lock was gone. So when a TX has heard nothing for 10 to 15 seconds, picked at random, it sends a ping by itself: a **check-in**. In slow mode it's 20 to 30 seconds. An RX waits twice as long, so it only asks if its TX has gone quiet. With more peers, each waits longer. A real message goes ahead of a check-in, and check-ins aren't counted as pings.

**While the peer's frequency is moving,** check-ins come three times as often. That's for a minute after a message or answer was 0.7 kHz or more from the last one. A message is heard up to 3.5 kHz off, but an answer only 1.4, so tries 3 and 4 also look for the answer 2.7 kHz to either side. They only do that if the peer has been moving, or if its signal was clear and it hasn't been heard for 10 seconds (20 in slow mode).

If a check-in gets no answer in five tries, the lock has dropped. The board keeps the session for up to 10 minutes and goes on trying with single pings: the RX with short waits, the TX with longer ones. Every fifth try is a "lost" instead, in case the peer has restarted. A message waits until the peer is back. After 10 minutes the session is thrown away. Firmware up to 0.1.52 throws it away at once, and works with this.

With no session, for the next two minutes the board calls "lost" with shorter waits. It listens where the peer last was, and one step either side. For the answer to its own "lost" it takes turns: where the peer was, then 2.7 and 5.5 kHz either side, until it hears the peer. After two minutes it scans, as below.

### Being led astray

Anyone can play a recording back on a slightly different frequency, to make a board listen in the wrong place. So:

- **A locked board only follows new messages and answers,** never a repeat. A message moves it by 0.5 kHz, plus 0.2 for every 2 seconds since the last one, and never by more than 1.8. Crystals drift slowly. An answer to its own message moves it all the way, as an old one wouldn't fit.
- **It also keeps a slower idea of where the peer is,** which moves by at most 0.5 kHz a message. If the two differ by more than 1.4 kHz and the peer has gone quiet, it listens at each in turn. So messages that were jammed and played back somewhere else can't strand it for long.
- **With no lock, a "lost" from somewhere new is followed for one trial's time.** Then the board goes back to where the peer was. A board that has just restarted can really be a few kHz off, so its next "lost" is followed again.
- **If "lost" was heard in both places meanwhile,** one of them isn't real. The board ignores the new place for three trials' time, and for longer while the peer is still heard in the old one.

### Signal acquisition

Two boards' crystals can put them up to 48 kHz apart, and a receiver only looks about 3.4 kHz either side of where it's tuned. So until a board knows where its peer is:

1. It tunes its receiver to one place after another, 6.4 kHz apart, and listens for "lost" in each.
2. In between, it sends its own "lost". It always sends on the channel itself.
3. When it hears its peer, it remembers how far off that was and stays there. **It answers on the peer's own frequency,** by moving its tones across by what it has just measured.
4. The peer doesn't know where this board is yet. But it listens on its own frequency for the answer, so it can read it. The answer to a "lost" has one byte more: how many spots it was moved, from -64 to 64. That tells the peer where this board is.

**Further apart than that,** 64 spots or 29.3 kHz, the answer is moved the full 64 and falls short by the rest. A board that knows its peer is that far off listens where that lands. From 25.6 kHz, every other call listens 5 spots (2.3 kHz) further on, in case its own figure is a little out. Firmware up to 0.1.57 didn't move the answer at all past the limit, so update both boards.

So one board hearing the other once is enough. This is for even tries of "lost" (the first, third and fifth). On odd tries the answer goes out on the board's own frequency with no extra byte, which is what firmware before 0.1.44 does and listens for. Newer firmware answers odd tries but, from the version after 0.1.51, doesn't send them. Peers more than 29 kHz apart only have the odd way, as the radio can't move its tones further. For those, a board goes on sending "lost" until the peer shows it can hear, by answering or by sending in the new session.

**The pilot carrier** is a faster way to be heard the first time. A board uses it by itself until it has heard one of its peers for the first time: for 10 minutes, then 5 minutes of the ordinary scan, and so on. It can be started by hand on both boards as well. A plain tone on spot 64 goes in front of each "lost": two symbols long, or three in slow mode. A receiver can see a steady tone anywhere in the 48 kHz at once, so it tunes there and reads the "lost" behind it. The tone has no key in it, so it's only a hint about where to listen. A fake one wastes a second or two and can't make a board believe anything. It does show anyone listening that a LoRat board is there, which is one reason it stops once they've met.

**Why the random bytes:** without them, a message recorded just before the power cut would still fit its time slot, and the RX has forgotten it was used. With a new session after every power-up, old recordings don't fit, so there's no wait.

About 1.3 seconds in all, once both are listening. **This is the part most in need of someone else's eyes.**

## To decide or measure

1. **Slot length.** 10 seconds proposed. Shorter limits recordings, longer forgives clocks. Two ordinary crystals can drift 10 seconds apart in about three days, so boards use the built-in time command at least once a day.
2. **Can an S3 keep up?** Yes by [our estimate](S3-SPEED.md), at about 66% at the busiest. Not measured on a board.
3. **Signal acquisition.** Finding a new peer's CFO means a much wider search. It's done once and remembered: see [below](#signal-acquisition). Simulated, not measured on a board.
4. **How fast the radio turns round** from sending to listening.
5. **Two TXs at once.** Not simulated.
6. **Outside review** of the security, before it controls anything real.

## Order to build it

1. [Tone power](experiments/01-tone-power.md). If the tone's too weak, stop.
2. Ones and zeros: can a board pick out tones by itself?
3. Listen up, one byte and an answer.
4. Longer messages, and the built-in tools.
5. Lost clocks, then attacks on real radios.

Steps 2 to 5 run from the LoRat app, over the USB cable.
