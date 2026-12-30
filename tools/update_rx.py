"""Update an RX over LoRat, from its TX on USB. The RX's firmware now, and the new one, are the .bin files from the releases.

    python tools/update_rx.py /dev/ttyACM0 old/lorat.bin new/lorat.bin [--node 1a2b3c4d] [--dry]

Only the changes are sent. The TX tests the signal first, and won't start if it's too weak. --dry stops before anything is sent.
Done once on real boards, close together: 11,821 bytes took 43 minutes. The RX must keep its power until it's done."""
import argparse, hashlib, json, os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import delta

class Board:
    def __init__(self, port):
        import serial
        self.s = serial.Serial(port, 115200, timeout=0.2)     # DTR and RTS are left alone: setting them one after the other restarts the board
        try:                                                 # nor when it's closed again
            import termios
            m = termios.tcgetattr(self.s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(self.s.fd, termios.TCSANOW, m)
        except ImportError: pass
    def ask(self, o, wait=6):
        for _ in range(3):
            self.s.reset_input_buffer(); self.s.write(json.dumps(o, separators=(',', ':')).encode() + b'\n')
            end, buf = time.time() + wait, b''
            while time.time() < end:
                buf += self.s.read(4096)
                for line in buf.split(b'\n')[:-1]:
                    if line.strip().startswith(b'{') and b'"ok"' in line:
                        try: return json.loads(line)
                        except ValueError: pass
                buf = buf[buf.rfind(b'\n') + 1:]
        sys.exit("The board didn't answer. Is another program using the port?")

def clock(s): return f'{s // 3600} h {s % 3600 // 60} min' if s >= 3600 else f'{s // 60} min {s % 60} s' if s >= 60 else f'{s} s'

def send(board, changes, node=None, say=print, every=5):
    """Hands the changes to the TX and follows it to the end. Returns its last answer."""
    r = board.ask({'cmd': 'update'})
    for _ in range(20):                                       # one that has just started doesn't know what it is yet
        if not r.get('ok') or r.get('sending'): break
        time.sleep(1); r = board.ask({'cmd': 'update'})
    if not r.get('ok') or not r.get('sending', True): sys.exit(r.get('error') or 'Only a TX can send an update')
    for at in range(0, len(changes), 500):
        r = board.ask({'cmd': 'update', 'do': 'put', 'at': at, 'data': changes[at:at + 500].hex()})
        if not r['ok']: sys.exit(r['error'])
    start = {'cmd': 'update', 'do': 'start', 'size': len(changes)}
    if node: start['node'] = node
    r = board.ask(start)
    if not r['ok']: sys.exit(r['error'])
    was = None
    while True:
        line = r['state']
        if r['state'] == 'sending': line += f", {r['have']} of {r['size']} bytes" + (f", about {clock(r['eta_s'])} left" if 'eta_s' in r else ', testing fast mode')
        if line != was: say(time.strftime('%H:%M:%S ') + line, flush=True) if say is print else say(line)
        was = line
        if r['state'] in ('done', 'failed', 'none'): return r
        time.sleep(every); r = board.ask({'cmd': 'update'})

if __name__ == '__main__':
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('port'); a.add_argument('old'); a.add_argument('new'); a.add_argument('--node'); a.add_argument('--dry', action='store_true')
    a = a.parse_args()
    old, new = open(a.old, 'rb').read(), open(a.new, 'rb').read()
    for f, b in ((a.old, old), (a.new, new)):
        if b[:1] != b'\xe9' or len(b) > 0x80000: sys.exit(f"{f} isn't a LoRat lorat.bin")
        if b[23] == 1 and hashlib.sha256(b[:-32]).digest() != b[-32:]: sys.exit(f"{f} is damaged: its own check doesn't match")
    p, _ = delta.make(old, new)
    if delta.apply(old, p) != new: sys.exit("The changes don't give the new firmware back. Not sent")
    print(f'{len(new)} bytes of firmware, {len(p)} bytes of changes to send')
    if a.dry: sys.exit()
    r = send(Board(a.port), p, a.node)
    print('The RX is on the new firmware' if r['state'] == 'done' else r['why'] or r['state']); sys.exit(r['state'] != 'done')
