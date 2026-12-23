# The LoRat protocol, version 1

**Status: draft for review, 23 December 2026. Not built, not on air.** The numbers come from [a simulation](../results/protocol.json). Nobody outside the project has checked the security yet.

## The idea

TCP makes sure messages arrive, in order, once, and that the sender knows. It does that with a header on every packet. LoRat does the same jobs with **no header**: who it's from, who it's for, which message it is and
what it means all go into the pattern of tones. If any part is wrong, the pattern doesn't fit.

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

| Block | What goes into the pattern, as well as the key and the time slot |
|---|---|
| Call | `v1/remote>gate/call` |
| Command | `v1/remote>gate/do/number/try/open` |
| Text starts | `v1/remote>gate/do/number/try/text` |
| Letter | `v1/remote>gate/text/number/try/position/everything before it/this byte/more or last` |
| Answer | `v1/gate>remote/answer/number/try/done` |

- **Number** counts messages within a time slot, from 0. **Try** goes from 0 to 4.
- Text is UTF-8, 1 to 64 bytes, written in hex inside the pattern. An emoji is 4 bytes, so 4 blocks.
- The direction is baked in, so one side's blocks can't be bounced back at it.
- Names and commands can't contain `/` or `|`.

## Sending a command

```
Remote:  [call][open]            listen
Gate:                    [done]
```

1. The remote sends a **call**, then the command straight after it.
2. The gate only ever listens for calls. When it hears one, it knows the exact timing and how far apart the two crystals are, so it only has to look in one place for the command.
3. The gate acts, then sends its answer: **done**, **refused**, **busy** or **unknown**. Those are the only four.
4. No answer: the remote waits 50 to 300 ms, picked at random, and tries again with the next try number. Five tries, then it stops.
5. The gate remembers the last number it accepted. The same number again gets the same answer again, but **it doesn't act twice**. Lower numbers and older slots are ignored.

**No answer doesn't mean it didn't happen.** The answer can be the part that got lost. The remote says "No answer. It may have worked", never "Failed". A "what state are you in?" command settles it.

## Sending text

```
Remote:  [call][text][h][e][l][l][o, last]    listen
Gate:                                          [done]
```

- Each letter is one block. The gate tries all 256 bytes, each as "more" or "last", and takes the one that fits.
- Each letter's pattern depends on every letter before it. Nobody can swap, drop or add one, and the last block proves the whole message.
- If a letter isn't clear enough, the gate throws the message away and stays quiet. The remote sends it all again.
- Someone without the key can't read it. They can still see that something was sent, when, and how long it was.

## Why there's a call block

On its own, every extra thing baked in means more patterns to check, at every start time and frequency. The call fixes that: the gate listens for **3 patterns** (this time slot and one either side) instead of hundreds.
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
| Recording a command the gate never heard, and playing it later | **Works until the slot runs out**, unless a newer command got through first. Short slots limit it. Not solved |
| Playing back a call | Wakes the gate for a moment. Opens nothing |
| Faking "done" | One in a billion |
| Jamming | Always possible with any radio. The remote says it got no answer |

## Lost clocks

A gate that has lost the time can't check slots, so it must not open. It asks instead:

1. The gate sends a "lost" call, which has no time slot in it, then **4 bytes picked at random**.
2. The remote answers with the time slot, as 4 bytes. The gate's 4 random bytes are baked into those patterns, so an old answer doesn't fit.
3. The gate takes the time only if everything fits. It ignores commands until two more slots have passed, so nothing recorded before the power cut works.

About 1.3 seconds in all. **This is the part most in need of someone else's eyes.**

## To decide or measure

1. **Slot length.** 10 seconds proposed. Shorter limits recordings, longer forgives clocks. Two ordinary crystals can drift 10 seconds apart in about three days, so boards have to keep correcting each other.
2. **Can an S3 keep up?** Listening for calls is about 100,000 checks a second, plus the frequency sums. Not measured.
3. **First meeting.** Finding a new board's crystal error means a much wider search. Do it once, when pairing, and remember it.
4. **How fast the radio turns round** from sending to listening.
5. **Two remotes at once.** Not simulated.
6. **Outside review** of the security, before it opens anything real.

## Order to build it

1. [Tone power](experiments/01-tone-power.md). If the tone's too weak, stop.
2. Ones and zeros: can a board pick out tones by itself?
3. Call, command and answer.
4. Text.
5. Lost clocks, then attacks on real radios.

Steps 2 to 5 run from the Ratcomms app, over the USB cable, and don't switch anything.
