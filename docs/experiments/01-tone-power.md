# Test 1: how strong a tone can a plain ESP32-S3 send?

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../../README.md).

**Status: not run yet.** Our guess was written 23 December 2026.

## What we're testing

How strong an ESP32-S3's test tone is, compared with normal Wi-Fi packets from the same board. LoRat is made of these tones. If they're too weak, it can't beat ESP-NOW on this chip.

## What we expect

**The tone will be 3 to 10 dB weaker than the board's Wi-Fi packets.** If those packets go out at 20 dBm (100 mW), that's 10 to 50 mW.

Why: Espressif labels its tone test 20 dBm, and the same test on an older ESP32 was measured at 15.68 dBm (37 mW). One project's rough estimate says it's thousands of times weaker.
The evidence is in [the radio test plan](../FIRST-RADIO-TEST.md#getting-more-power).

**We're wrong if** the middle result is outside 3 to 10 dB, stronger or weaker. The project can still go on: that's a separate question, below.

## What happens next

| Tone compared with Wi-Fi | Decision |
|---|---|
| Up to 20 dB weaker, or stronger | Go on and build LoRat for the S3 |
| 20 to 30 dB weaker | Unclear. Try the other ways to get more power, then decide |
| More than 30 dB weaker | Stop on the plain S3 and look at the LR2021 |

## How to do it

**What's needed:** two ESP32-S3 boards of the same type. One sends, running Espressif's `cert_test` example. One listens, as a radio receiver that gives raw samples. Write down the boards, software versions and commits.

**Kept the same:** channel, boards, positions, antennas, power supply, and the receiver's gain, fixed by hand. Automatic gain would hide the answer.

1. Put the boards 2 m apart, away from metal, and don't move them. Pick the quietest Wi-Fi channel.
2. **Nothing sending.** Record the background level.
3. **Check the receiver.** Send the tone with 0, 5 and 10 dB taken off (`-p 0`, `20`, `40`). The reading should fall by 5 dB each time, within 1 dB. If it doesn't, the receiver is overloaded or the signal is too weak:
   change its gain or the distance, and start again.
4. **Wi-Fi.** Send packets at 1 Mb/s with nothing taken off (`-r 0x0 -p 0`). Measure the power **while a packet is being sent**, not averaged over the gaps.
5. **Tone.** Same channel, nothing taken off (`-p 0`), on for a second or two at a time.
6. Do steps 4 and 5 ten times, swapping which goes first.
7. Swap the two boards' jobs and do it all again, in case one board is odd.

**Working it out:** add up the power across the whole width of the signal, take away the background, and subtract the tone from the Wi-Fi in dB. A Wi-Fi packet is about 20 MHz wide and the tone is a thin line, so comparing the height of
the peaks would flatter the tone. If the receiver can't take in the whole packet at once, say so and correct for it. The result is the middle value of the ten pairs, with the lowest and highest.

## What it can't tell us

- **The power in milliwatts.** It compares the tone with the same board's Wi-Fi. Real milliwatts need a power meter or spectrum analyser that covers 2.4 GHz.
- **Whether the power holds while hopping,** or when the tone isn't in the middle of a channel. That's the next test.
- **Whether it's clean outside the band.** That needs a spectrum analyser too.
- **Range.** That's test 4.
- **Every S3.** Two boards is a small sample.

## Results

*Not run yet.*

| Run | Sender | First | Background | Wi-Fi | Tone | Tone minus Wi-Fi |
|---|---|---|---|---|---|---|
| | | | | | | |

Raw numbers go in [`results/01-tone-power/`](../../results/01-tone-power/template.csv).

### Other people's results

*None yet.* [Send yours in](https://github.com/ngentil/LoRat/issues/new?template=experiment-result.yml).

| Who | Boards | Receiver | Tone minus Wi-Fi | Same as ours? |
|---|---|---|---|---|
| | | | | |

## What we learned

*Not run yet.* Was the guess right? What did we decide? What went wrong or was odd?
