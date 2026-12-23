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

There's a version with drawings in [the design brief](LoRat-design-brief.pdf), pages 6 to 8.

### Compared with TCP

TCP makes sure messages arrive, in order, once, and that the sender knows. It does that with a header on every packet. LoRat does the same jobs with **no header**.

| Job | TCP | LoRat |
|---|---|---|
| Who it's from and for | Addresses and ports | Baked in, and each pair of devices has its own key |
| Order, and no repeats | Sequence number | Baked in |
| Damage | Checksum | A damaged pattern doesn't pass |
| "Got it" | ACK | A pattern of its own, made from the message it answers |
| Lost messages | Send again | Send again, with the try number baked in |
| Opening a connection | Three-way handshake | A call block in front of every message |
| Lots of messages at once | Window | Left out: one message at a time |

## Blocks

Everything is made of **blocks**: 64 tones over 128 spots, 140 ms long on the ESP32-S3. A block is one pattern from `lorat/pattern.py`, with these words in place of the command:

`tx` and `rx` stand for the two boards' names. TX is the one sending the command, RX the one acting on it.

| Block | What goes into the pattern, as well as the key and the time slot |
|---|---|
| Call | `v1/tx>rx/call` |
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
TX:  [call][open]  listen
RX:                [done]
```

1. The TX sends a **call**, then the command straight after it.
2. The RX only ever listens for calls. When it hears one, it knows the exact timing and how far apart the two crystals are, so it only has to look in one place for the command.
3. The RX acts, then sends its answer: **done**, **refused**, **busy** or **unknown**. Those are the only four.
4. No answer: the TX waits 50 to 300 ms, picked at random, and tries again with the next try number. Five tries, then it stops.
5. The RX remembers the last number it accepted. The same number again gets the same answer again, but **it doesn't act twice**. Lower numbers and older slots are ignored.

**No answer doesn't mean it didn't happen.** The answer can be the part that got lost. The TX says "No answer. It may have worked", never "Failed". A "what state are you in?" command settles it.

## Sending text

```
TX:  [call][text][h][e][l][l][o, last]  listen
RX:                                      [done]
```

- Each letter is one block. The RX tries all 256 bytes, each as "more" or "last", and takes the one that fits.
- Each letter's pattern depends on every letter before it. Nobody can swap, drop or add one, and the last block proves the whole message.
- If a letter isn't clear enough, the RX throws the message away and stays quiet. The TX sends it all again.
- Someone without the key can't read it. They can still see that something was sent, when, and how long it was.

## Why there's a call block

On its own, every extra thing baked in means more patterns to check, at every start time and frequency. The call fixes that: the RX listens for **3 patterns** (this time slot and one either side) instead of hundreds.
Everything after it is checked in one known place. The call opens nothing, so its pass mark can be lower.

## What the simulation says

| | One try | Up to 5 tries |
|---|---|---|
| Command and answer, at 3 dB | 88 in 100 | More than 99 in 100 |
| Command and answer, at 4 dB | More than 99 in 100 | All of them |
| "hello" and answer, at 3 dB | 64 in 100 | 99 in 100 |
| "hello" and answer, at 4 dB | 98 in 100 | All of them |

- **Time, first try:** a command and its answer take **0.43 seconds**. "hello" and its answer take **1.13 seconds**.
- **Range:** about the same signal as the single block in the design brief (4.5 dB), even though the answer has to get back too.
- **Letters:** 500 sent at 5 dB, all read right. At 2 dB, 278 were right, 222 were "not sure", and none were wrong.

These treat each try as a fresh chance. In real life a bad spot stays bad, so more tries will help less than this. The 10 ms to turn round from sending to listening is a guess.

| Pass mark set for | |
|---|---|
| False call | One an hour |
| False command | One in 100 years, with someone attacking non-stop |
| False answer | One in a billion commands |
| Wrong letter | One in a billion letters |

## Attacks

| Attack | What happens |
|---|---|
| Making something up, or blasting every frequency | Pure luck, at the odds above |
| Playing a recording back | Ignored: that number has been used, or its slot has passed |
| Recording a command the RX never heard, and playing it later | **Works until the slot runs out**, unless a newer command got through first. Short slots limit it. Not solved |
| Playing back a call | Wakes the RX for a moment. Opens nothing |
| Faking "done" | One in a billion |
| Jamming | Always possible with any radio. The TX says it got no answer |

## Lost clocks

An RX that loses power forgets the time and which numbers it has already used. Until it knows the time again it must not act on anything.

1. After power-up, the RX picks **4 random bytes** and sends them after a "lost" call. That call has no time slot in it, so it works without a clock.
2. The TX answers with the time slot, as 4 bytes. The RX's random bytes are baked into those patterns, so an old answer doesn't fit.
3. The RX takes the time only if everything fits.
4. From then on, those random bytes are baked into **every** command and letter between the two, until the RX next loses power.

A TX that was asleep misses step 1. So when a TX gets no answer after its five tries, it sends a "lost" call of its own, and an RX without a clock starts again from step 1.

**Why step 4:** without it, a command recorded just before the power cut would still fit its time slot, and the RX has forgotten it was used. An earlier draft had the RX ignore commands for up to 30 seconds, until old slots had
passed. With new random bytes after every power-up, old recordings don't fit, so there's no wait.

About 1.3 seconds in all, once both are listening. **This is the part most in need of someone else's eyes.**

## To decide or measure

1. **Slot length.** 10 seconds proposed. Shorter limits recordings, longer forgives clocks. Two ordinary crystals can drift 10 seconds apart in about three days, so boards have to keep correcting each other.
2. **Can an S3 keep up?** Listening for calls is about 100,000 checks a second, plus the frequency sums. Not measured.
3. **First meeting.** Finding a new board's crystal error means a much wider search. Do it once, when pairing, and remember it.
4. **How fast the radio turns round** from sending to listening.
5. **Two TXs at once.** Not simulated.
6. **Outside review** of the security, before it opens anything real.

## Order to build it

1. [Tone power](experiments/01-tone-power.md). If the tone's too weak, stop.
2. Ones and zeros: can a board pick out tones by itself?
3. Call, command and answer.
4. Text.
5. Lost clocks, then attacks on real radios.

Steps 2 to 5 run from the Ratcomms app, over the USB cable, and don't switch anything.
