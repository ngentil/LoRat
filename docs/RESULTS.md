# Simulated against real boards

> **Disclaimer.** LoRa is a trademark of Semtech Corporation. LoRat isn't LoRa, and isn't made, approved or supported by Semtech or the LoRa Alliance. It's short for Low Rate Authenticated Tones. [Full note](../README.md#the-name).

What the simulation said, next to what two real boards did. The real results come only from a board's own log, so anything not listed there hasn't been tried yet. What went wrong along the way is in [the challenges log](CHALLENGES.md).


## Slow mode

- **Messages answered, two rooms apart**
  - Real boards: 750 of 750, 94% first try, at gain 35 to 40. The link was lost at 50
- **Messages answered, desk to a parked car, about 20 metres**
  - Real boards: 900 of 900, 97% first try, at gain 35 to 70
- **Furthest it has worked, from inside a parked car**
  - Real boards: About 60 metres
- **Furthest it has worked, carried on foot, with the TX indoors behind two walls and a garage door**
  - Real boards: About 180 metres, 16 pings answered and 3 tries missed. At about 250 it only locked now and then
- **Pings read right at the edge of the range, with the finer samples**
  - Simulated: 141 of 186, up from 57 of 148
  - Real boards: Not tried at a distance. Up close it does no harm, on the TX only
- **Walking home from about 130 metres**
  - Real boards: 31 pings, all answered first try
- **Lock kept while a board cools and its frequency moves 9 kHz**
  - Simulated: Kept in 10 of 10 with the fix. Before it, lost in 10 of 10
  - Real boards: Lost twice in three minutes, before the fix. Not tried with it yet
- **Getting back in touch when the boards disagree about being past the 29.3 kHz limit**
  - Simulated: 16 to 49 seconds with the fix. Before it, not back in 10 minutes
  - Real boards: Not tried. It may be why the lock took 240 seconds to come back on the walk of 29 December
- **Lock after a restart, frequency roughly known**
  - Real boards: Under 2 minutes, 8 times out of 9. The other took 153 seconds
- **Longest a lock has been watched**
  - Real boards: About 15 hours, no drops
- **Clarity with the receive filter narrowed, out of about 128**
  - Real boards: 125, up from 106, at the TX only
- **TX power at the usual setting, by the chip's own reading**
  - Real boards: 19.6 dBm. Not measured at the antenna
- **Full reports answered**
  - Simulated: 4 of 4
  - Real boards: Not yet
- **A 140-character chat message**
  - Simulated: About 145 seconds. Up to 7 minutes if both sides send one at once
  - Real boards: About 4 minutes, once
- **Lowest TX power that works, two rooms apart**
  - Real boards: 0 dBm, the least there is, either way
- **Work for the busiest core**
  - Simulated: About 48%, down from 92%
  - Real boards: 38%
- **Samples lost**
  - Simulated: None
  - Real boards: None in 40 minutes, with several locks
- **Radio stops after a lock, in 10 seconds**
  - Simulated: The cause is gone, in a model of the chip's cache
  - Real boards: Twice in 40 minutes. About 417 before the fix
- **Lock back after a 2.8 kHz jump**
  - Simulated: 11 to 94 seconds
  - Real boards: About 14 minutes after a drop, before the fix
- **Lock back after a 5 kHz jump**
  - Simulated: 54 to 141 seconds
  - Real boards: Not yet
- **Weak messages through first try**
  - Simulated: 62 of 66, up from 30 or fewer
  - Real boards: Not yet

## Normal mode

- **Samples lost**
  - Simulated: None, down from 52%
  - Real boards: None in 4 minutes. No messages read yet
- **Finding a peer by scanning**
  - Simulated: Up to 48 kHz off, usually in 76 seconds
  - Real boards: Slow mode only: about 17 kHz off, in 7 minutes

## First locks in slow mode

Neither board knows the other's frequency yet. Oldest first.

- **First lock in slow mode, 17.4 kHz apart, before the fix**
  - Simulated: 105 to 396 seconds
  - Real boards: 645 seconds, once
- **First lock with the fix in 0.1.44**
  - Simulated: 26 to 76 seconds
  - Real boards: 694 seconds, once
- **First lock, ignoring the false tone**
  - Simulated: 34 to 44 seconds
  - Real boards: 89 to 172 seconds, 7 of 10 under 2 minutes, with the fix on the TX only
- **First lock, no longer getting in its own way**
  - Simulated: 26 to 54 seconds
  - Real boards: 95 to 165 seconds, 2 of 6 under 2 minutes, with the fix on the TX only
- **First lock with a steady tone near the TX**
  - Simulated: 32 to 52 seconds with a fix, 32 to 350 without, and an older RX
  - Real boards: No quicker with the fix: 8 of 12 under 2 minutes with it, 9 of 12 without
- **"Lost" read, once the peer's tone is heard**
  - Real boards: 9 of 9 with the start-up fix, 5 of 14 without, at the TX only
- **First lock with the start-up fix on the TX only**
  - Real boards: 69 to 144 seconds, 102 on average. Without it, 81 to 124, 110 on average
- **First lock with the receive filter narrowed**
  - Real boards: No quicker: 4 of 6 under 2 minutes, and 5 of 6 without
- **First lock with the start-up fix on both, indoors**
  - Simulated: 28 to 40 seconds
  - Real boards: 48 to 83 seconds, 62 on average
- **First lock with the first answer on time, indoors**
  - Real boards: 29 to 73 seconds, 41 on average, with the fix on the TX only
- **First lock with that, and no false tones from the radio's own offset, indoors**
  - Simulated: False tones: none, down from 48
  - Real boards: 28 to 56 seconds, 38 on average, with both fixes on the TX only. 22 to 67 seconds, 38 on average, with them on both
- **First lock with the boards no longer calling at once, indoors**
  - Simulated: about 10 seconds with a clear signal, about 28 with a weak one
  - Real boards: With it on the TX only, 18 to 73 seconds, 39 on average over 8 locks. A later version, 16 to 37 seconds, 24 on average over 5. With it on both, 11 to 42 seconds, 19 on average over 10

- **First lock with strong signals fixed, indoors**
  - Simulated: 10.5 seconds on average with a strong signal, down from 15.5
  - Real boards: 13 to 46 seconds, 22 on average over 10, with the fix on the TX only. No quicker than before
- **First lock with the security fix**
  - Simulated: 12.2 seconds on average, up from 10.6
  - Real boards: 13 to 15 seconds, 15 on average over 10, with 0.1.55 on both, at gain 60

## Reading a strong signal in slow mode

- **Answers read at the usual gain, 40**
  - Simulated: all of them at 50 dB, up from none
  - Real boards: 6 of 7, up from 0 of 12, with the fix on the TX only
- **Check-ins over four hours, boards not moved**
  - Real boards: 567 read, 12 missed, no drops, with the fix on the TX only and the RX's gain at 20
- **How far a faint tone stands out from the noise**
  - Real boards: 39 dB at gain 60, against 22 at gain 40, on the TX

## Getting a lost lock back in slow mode

- **Relock, holding on to the session**
  - Simulated: 12 seconds on average with a clear signal, down from 21. 21 with a weak one, down from about 76
  - Real boards: 4 to 14 seconds over 4 tries, against 8 to 15 over 5 without it. On the TX only, with only the TX losing the signal

- **Relock after one board restarts, strong signal**
  - Simulated: 9 seconds on average, down from 40
  - Real boards: Not yet
- **Relock after a lost signal, with the kept session no longer thrown away**
  - Simulated: 9.9 seconds on average and 27 at worst, down from 13.6 and 60
  - Real boards: Not yet

## Either mode

- **Time spent switching the radio, for each message**
  - Real boards: 4.5 ms, down from 58, on the TX

- **Pings answered after the chip's clock jumps**
  - Simulated: All 16, up from none
  - Real boards: An RX's clock jumped twice, before the fix
- **Automatic power and gain**
  - Simulated: No better than fixed settings, and worse when boards start side by side and part
  - Real boards: Went badly on one RX, and was turned off
- **An old "lost" and an old command played back**
  - Simulated: Ignored. It worked before the fix
  - Real boards: Not yet
- **Old recordings played back to break a lock**
  - Simulated: A message off frequency, or four "lost"s in a row, no longer do it. "Lost" every 7 seconds in normal mode still blocks about a third of commands, down from about half
  - Real boards: Not yet
- **RSSI when the peer's power is turned down from 20 to 0 dBm**
  - Real boards: It hardly moved: -80, then -80 to -86. Every message was still answered
- **Both boards sending at once, in slow mode**
  - Simulated: 144 of 144 answered, up from 119
  - Real boards: Not yet
- **Updating an RX over LoRat**
  - Simulated: Every one arrived with a good signal (10 of 10), and with a blackout, a lost answer or a power cut on the way (30 of 30). Below an SNR score of 40 the TX doesn't start
  - Real boards: Done once, close together, with the RX on a battery bank. 11,821 bytes of changes took 43 minutes, 201 pieces in 204 tries, and the RX came back on the new firmware by itself. Not tried with a weak signal
- **Recording the noise around a board**
  - Simulated: Twice the noise reads 6.0 dB higher, and bursts 10% of the time read as 13%
  - Real boards: On the TX only. Over a quiet hour the background stayed within 1 dB. Bursts read 2 to 3%, but two of 119 readings were 6%, over the 5% we'd set. It hasn't been on an RX yet
