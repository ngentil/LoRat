# The LoRat protocol, version 1

**Status: draft for review, 23 December 2026. Not built, not on air.** The numbers come from [a simulation](../results/protocol.json). Nobody outside the project has checked the security yet.

## The idea

**The protocol doesn't sit on top of the signal. It's baked into it.**

Most radios work in layers. The signal carries bits and doesn't know what they mean. The addresses, message numbers, "got it" and security are more bits, packed around the message. The receiver takes in the packet, then checks it.

LoRat has no layers. Who it's from, who it's for, which message it is, what it means and the proof that it's real all go into HMAC with the key, and **what comes out is the pattern of tones**. If the RX recognises the pattern, all of that is
true at once. If any of it is wrong, the pattern doesn't fit. There's nothing to unpack and nothing separate to attack.

It's still a protocol: it has rules for who talks, when, and what counts as an answer. Radio people call a signal and its rules together an **air interface**.

This kind of security is called **transmission security (TRANSEC)**: protecting the signal itself, not just the words inside it. Military radios do it by letting a secret key choose their frequencies. That isn't new, and neither is HMAC.
LoRat's part is putting the whole conversation into the pattern, so the pattern also proves who sent it and what it says.

There's a version with drawings in [the design brief](LoRat-design-brief.pdf), pages 6 to 13.

### Compared with TCP

TCP makes sure messages arrive, in order, once, and that the sender knows. It does that with a header on every packet. LoRat does the same jobs with **no header**.

| Job | TCP | LoRat |
|---|---|---|
| Who it's from and for | Addresses and ports | Baked in, and each pair of devices has its own key |
| Order, and no repeats | Sequence number | Baked in |
| Damage | Checksum | A damaged pattern doesn't pass |
| "Got it" | ACK | A pattern of its own, made from the message it answers |
| Lost messages | Send again | Send again, with the try number baked in |
| Opening a connection | Three-way handshake | A listen-up block in front of every message |
| Is it there? | Ping (that's ICMP, not TCP) | A built-in command |
| Lots of messages at once | Window | Left out: one message at a time |

## Blocks

Everything is made of **blocks**: 64 tones over 128 spots, 140 ms long on the ESP32-S3. A block is one pattern from `lorat/pattern.py`, with these words in place of the command:

`tx` and `rx` stand for the two boards' names. TX is the one sending the command, RX the one acting on it.

| Block | What goes into the pattern, as well as the key and the time slot |
|---|---|
| Listen up | `v1/tx>rx/listen up` |
| Command | `v1/tx>rx/do/number/try/open` |
| Text starts | `v1/tx>rx/do/number/try/text` |
| Letter | `v1/tx>rx/text/number/try/position/everything before it/this byte/more or last` |
| Answer | `v1/rx>tx/answer/number/try/done` |

- **Number** counts messages within a time slot, from 0. **Try** goes from 0 to 4.
- Text is UTF-8, 1 to 64 bytes, written in hex inside the pattern. An emoji is 4 bytes, so 4 blocks.
- The direction is baked in, so one side's blocks can't be bounced back at it.
- After a power cut, the RX's random bytes go in as well: see [lost clocks](#lost-clocks).
- Names and commands can't contain `/` or `|`.

## Sending a command

```
TX:  [listen up][open]  listen
RX:                     [done]
```

1. The TX sends a **listen up**, then the command straight after it.
2. The RX only ever listens for listen-ups. When it hears one, it knows the exact timing and how far apart the two crystals are, so it only has to look in one place for the command.
3. The RX acts, then sends its answer: **done**, **refused**, **busy** or **unknown**. Those are the only four.
4. No answer: the TX waits 50 to 300 ms, picked at random, and tries again with the next try number. Five tries, then it stops.
5. The RX remembers the last number it accepted. The same number again gets the same answer again, but **it doesn't act twice**. Lower numbers and older slots are ignored.

**No answer doesn't mean it didn't happen.** The answer can be the part that got lost. The TX says "No answer. It may have worked", never "Failed". Asking for its [status](#built-in-commands) settles it.

## Sending text

```
TX:  [listen up][text][h][e][l][l][o, last]  listen
RX:                                           [done]
```

- Each letter is one block. The RX tries all 256 bytes, each as "more" or "last", and takes the one that fits.
- Each letter's pattern depends on every letter before it. Nobody can swap, drop or add one, and the last block proves the whole message.
- If a letter isn't clear enough, the RX throws the message away and stays quiet. The TX sends it all again.
- Someone without the key can't read it. They can still see that something was sent, when, and how long it was.

## Commands

| Kind | Which | How many | Time |
|---|---|---|---|
| Default | `open` `close` `stop` `on` `off` | 5 | 0.43 s |
| Readings, a number follows | `temperature` `humidity` `vibration` | 3 | 0.71 s with 2 bytes |
| Built-in tools | `ping` `signal` `status` `time` `dummy` | 5 | See below |
| Your own names | Such as `pump on`. Set in the app, and both boards learn them | Up to 10 | 0.43 s |
| Custom numbers | `custom`, then a number from 0 to 255. The names stay in the app | 256 | 0.57 s |

The list is public and still a proposal. Knowing it doesn't help without the key. With `text` and `custom`, the RX has 25 names to check after a listen-up: 25 x 4 message numbers x 5 tries = 500 patterns.

```
Default:  TX [listen up][open]                       RX [done]
Your own: TX [listen up][pump on]                    RX [done]
Custom:   TX [listen up][custom][42]                 RX [done]
Reading:  TX [listen up][temperature][0][215]        RX [done]
```

**Numbers** go one byte to a block, 0 to 255, chained like letters: `v1/tx>rx/data/number/try/name/position/everything before it/this byte/more or last`. The RX checks 512 patterns for each. Temperature is
in tenths of a degree, as a signed 2-byte number, so 21.5 is 215 and goes as 0, 215. Humidity is in tenths of a percent. The units for vibration aren't decided.

The RX never checks everything at once. It goes a step at a time: listen up, then the name, then each byte.

## Built-in commands

These come with every board.

| Command | What comes back | Time |
|---|---|---|
| **Ping** | "Done", meaning "I'm here". The TX shows how many tries it took | 0.43 s |
| **Signal** | How strong the RX heard you, in 2 bytes: strength in dBm, and dB above the noise | 0.57 s |
| **Status** | 1 byte: battery (mains, good, low, nearly flat), health (fine, warning, fault), main output on or off, and whether it has restarted since last asked | 0.43 s |
| **Time** | The other board's clock, to about a thousandth of a second, in 2 bytes | 0.57 s |
| **Dummy** | "Done", but the board does nothing. Off to start with, see [below](#dummy-messages) | 0.43 s |
| **Roll call** | Who's there and who isn't. It's a ping to each board in turn, with that board's own key | 0.43 s a board |

**Answers that carry numbers.** Each byte is one block, chained like the letters in text, and takes the place of "done". The byte says "more" or "last" in the same way.
`v1/rx>tx/answer/number/try/data/position/everything before it/this byte/more or last`

**Signal**
- Strength is sent in 1 dB steps, from -150 to +105 dBm. Above the noise goes in half dB steps, from 0 to 127.5.
- **Fine steps don't make it exact.** An S3's radio isn't a measuring instrument, and nobody has checked how far out it is. Use it to compare: before and after moving an aerial, or one spot against another.
- The TX measures the answer as well, so you see both directions.

**Time**
- The board that **asks** gets corrected. The other one says how long after the start of the asker's time slot it heard the listen-up. Pick one board in the group to keep the time.
- The answer has to land at the exact moment it's expected. If someone holds a message back and plays it late, the answer is late too, and it's ignored.

**Roll call**
- The app shows the name you gave each board, with its signal strength. The board's ID isn't sent as data: it's baked into the answer, so it can't be faked.
- It finds boards you've already paired, and says which ones are missing. It can't find strangers, and strangers can't use it to find you.
- Ten boards take about 4 seconds if they all answer first time. Missing ones take longer, because each gets its five tries.
- A board that's asleep doesn't answer.

### Dummy messages

Nobody without the key can read LoRat, but anyone with a receiver can see that *something* was sent. Over a few weeks that shows when people come and go. Dummy messages hide the real ones among fakes.

- **Off by default.** It's a setting on each board, TX and RX, and either one can send them.
- **How often:** from about every 5 seconds to about every 24 hours. That's an average, and it starts at about 5 minutes when you switch it on. The gaps are random, because a steady beat would make a real press stand out.
- **The board knows it's a dummy.** It's a command like any other, `v1/tx>rx/do/number/try/dummy`, made with the same key. The other board recognises it, answers "done" and does nothing else.
- **It looks the same on air as a real command:** a listen-up, a command and an answer. It doesn't need a second key, because nobody without the key can tell the two apart.

**What it costs and what it can't do**
- At every 5 seconds the air is busy about 9% of the time, and a real press may wait up to half a second for a dummy to finish. More often also means more battery.
- Rare dummies hide little. One a day won't cover someone coming home.
- Typed words, signal and time take longer on air than a dummy, so those still stand out.
- A TX that's asleep can't answer an RX's dummy, and a dummy with no answer looks different. Battery TXs should start them, or leave them off.
- It doesn't hide where the board is.

**Left out on purpose:** network addresses, ports and passing messages along, as IPv4 has. Boards talk straight to boards they're paired with. Passing messages on would be a separate design.

## Why there's a listen-up block

On its own, every extra thing baked in means more patterns to check, at every start time and frequency. The listen-up fixes that: the RX listens for **3 patterns** (this time slot and one either side) instead of hundreds.
Everything after it is checked in one known place. The listen-up opens nothing, so its pass mark can be lower.

## What the simulation says

| | One try | Up to 5 tries |
|---|---|---|
| Command and answer, at 3 dB | 86 in 100 | More than 99 in 100 |
| Command and answer, at 4 dB | More than 99 in 100 | All of them |
| "hello" and answer, at 3 dB | 62 in 100 | 99 in 100 |
| "hello" and answer, at 4 dB | 98 in 100 | All of them |

- **Time, first try:** a command and its answer take **0.43 seconds**. "hello" and its answer take **1.13 seconds**.
- **Range:** about the same signal as the single block in the design brief (4.5 dB), even though the answer has to get back too.
- **Letters:** 500 sent at 5 dB, all read right. At 2 dB, 278 were right, 222 were "not sure", and none were wrong.

These treat each try as a fresh chance. In real life a bad spot stays bad, so more tries will help less than this. The 10 ms to turn round from sending to listening is a guess.

| Pass mark set for | |
|---|---|
| False listen-up | One an hour |
| False command | One in 100 years, with someone attacking non-stop |
| False answer | One in a billion commands |
| Wrong letter | One in a billion letters |

## Attacks

| Attack | What happens |
|---|---|
| Making something up, or blasting every frequency | Pure luck, at the odds above |
| Playing a recording back | Ignored: that number has been used, or its slot has passed |
| Recording a command the RX never heard, and playing it later | **Works until the slot runs out**, unless a newer command got through first. Short slots limit it. Not solved |
| Playing back a listen-up | Wakes the RX for a moment. Opens nothing |
| Faking "done" | One in a billion |
| Watching when you send | They can see something was sent, but not what. [Dummy messages](#dummy-messages) help hide when |
| Stealing a board | Its keys can be read out unless the chip is locked. Each pair has its own key, so only that board's pairs are lost: remove them |
| Jamming | Always possible with any radio. The TX says it got no answer |

## Lost clocks

An RX that loses power forgets the time and which numbers it has already used. Until it knows the time again it must not act on anything.

1. After power-up, the RX picks **4 random bytes** and sends them after a "lost" message. That message has no time slot in it, so it works without a clock.
2. The TX answers with the time slot, as 4 bytes. The RX's random bytes are baked into those patterns, so an old answer doesn't fit.
3. The RX takes the time only if everything fits.
4. From then on, those random bytes are baked into **every** command and letter between the two, until the RX next loses power.

A TX that was asleep misses step 1. So when a TX gets no answer after its five tries, it sends a "lost" message of its own, and an RX without a clock starts again from step 1.

**Why step 4:** without it, a command recorded just before the power cut would still fit its time slot, and the RX has forgotten it was used. An earlier draft had the RX ignore commands for up to 30 seconds, until old slots had
passed. With new random bytes after every power-up, old recordings don't fit, so there's no wait.

About 1.3 seconds in all, once both are listening. **This is the part most in need of someone else's eyes.**

## To decide or measure

1. **Slot length.** 10 seconds proposed. Shorter limits recordings, longer forgives clocks. Two ordinary crystals can drift 10 seconds apart in about three days, so boards use the built-in time command at least once a day.
2. **Can an S3 keep up?** Listening for listen-ups is about 100,000 checks a second, plus the frequency sums. Not measured.
3. **First meeting.** Finding a new board's crystal error means a much wider search. Do it once, when pairing, and remember it.
4. **How fast the radio turns round** from sending to listening.
5. **Two TXs at once.** Not simulated.
6. **Outside review** of the security, before it opens anything real.

## Order to build it

1. [Tone power](experiments/01-tone-power.md). If the tone's too weak, stop.
2. Ones and zeros: can a board pick out tones by itself?
3. Listen up, command and answer.
4. Text, and the built-in commands.
5. Lost clocks, then attacks on real radios.

Steps 2 to 5 run from the Ratcomms app, over the USB cable, and don't switch anything.
