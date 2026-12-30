#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Reads a board's black box over USB: what it saw every 5 seconds, kept through restarts and flat batteries.

    python3 tools/blackbox.py /dev/ttyACM0 walk.csv            the last 3 hours it was on
    python3 tools/blackbox.py /dev/ttyACM0 walk.csv --hours 95 everything

Needs pyserial. The board carries on as normal while it's read. Close the app first, as only one thing can use the port."""
import argparse, csv, datetime, json, struct, sys, time, zlib

HEAD, ROW, ROWS = struct.Struct("<5I2H2BHI"), struct.Struct("<IbBhb7B"), 14
COLUMNS = ["boot", "seconds since power-up", "local time", "chip C", "SNR dB", "frequency gap Hz", "tuned to spot", "locked", "state",
           "sent", "answers read", "answers missed", "heard", "drops since power-up", "RX gain", "slow mode", "peer", "firmware 0.1.",
           "background dB", "highest background dB", "bursts %", "worst bursts %"]   # these four are for the whole 70 seconds. Empty from older firmware


def page(raw):
    """(seq, rows) of one 256 byte page, or None if it isn't a whole one."""
    if len(raw) != 256:
        return None
    magic, seq, crc, local, up_ms, boot, fw, n, fmt, _, noise = HEAD.unpack_from(raw)
    if magic != 0x31584F42 or fmt != 1 or n > ROWS or zlib.crc32(raw[:8] + bytes(4) + raw[12:]) != crc:
        return None
    around = [(noise & 255) / 2, (noise >> 8 & 255) / 2, noise >> 16 & 255, noise >> 24] if noise else [""] * 4
    rows = []
    for i in range(n):
        up, temp, snr2, gap, tuned, flags, sent, read, missed, heard, drops, gain = ROW.unpack_from(raw, HEAD.size + i * ROW.size)
        when = datetime.datetime(2020, 1, 1) + datetime.timedelta(seconds=local - (up_ms // 1000 - up)) if local else ""
        state = "locked" if flags & 2 else "waiting to be heard" if flags & 1 else "looking"
        rows.append([boot, up, when, temp, snr2 / 2, gap * 2 if flags & 4 else "", tuned, int(bool(flags & 2)), state,
                     sent, read, missed, heard, drops, gain, int(bool(flags & 32)), flags >> 6, fw, *around])
    return seq, rows


def block(following, back, total):
    """The 4 pages to ask for: the ones holding the newest page, then going back."""
    return ((following - 1) % total // 4 * 4 - back) % total


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("port"); a.add_argument("out"); a.add_argument("--hours", type=float, default=3)
    a = a.parse_args()
    import serial
    s = serial.Serial(a.port, 115200, timeout=0.3)       # DTR and RTS are left alone: setting them one after the other restarts the board
    try:                                                 # nor when it's closed again
        import termios
        m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m)
    except ImportError:
        pass

    def ask(**k):
        for _ in range(8):
            s.reset_input_buffer(); s.write(json.dumps({"cmd": "box", **k}).encode() + b"\n")
            end = time.time() + 3
            while time.time() < end:
                line = s.readline()
                try:
                    r = json.loads(line)
                except ValueError:
                    continue
                if "error" in r:
                    sys.exit("The board says: " + r["error"])
                if "next" in r and "seq" in r and ("data" in r) == ("page" in k):
                    return r
        sys.exit("The board didn't answer. Is its firmware new enough, and is anything else using the port?")

    now = ask()
    total, want, pages = now["pages"], min(now["pages"], int(a.hours * 3600 / 70) + 20), {}
    for back in range(0, want, 4):
        r = ask(page=block(now["next"], back, total))
        for i in range(0, len(r["data"]), 4):
            p = page(bytes.fromhex("".join(r["data"][i:i + 4])))
            if p:
                pages[p[0]] = p[1]
        print(f"\r{min(back + 4, want)} of {want} pages", end="", file=sys.stderr)
    rows = [r for k in sorted(pages) for r in pages[k]]
    with open(a.out, "w", newline="") as f:
        w = csv.writer(f); w.writerow(COLUMNS); w.writerows(rows)
    print(f"\n{len(rows)} rows, {len({r[0] for r in rows})} power-ups, saved to {a.out}", file=sys.stderr)


if __name__ == "__main__":
    main()
