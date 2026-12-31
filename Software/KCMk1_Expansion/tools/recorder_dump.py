#!/usr/bin/env python3
"""recorder_dump.py: copy the flight recorder's files off the expansion (0.8.0).

The card stays in the panel: the expansion's USB console prints a file between
"--- BEGIN ..." and "--- END" lines (`flights`, `flight N summary|events|track`), and
this writes each block it sees to a folder laid out as on the card:

    OUT/INDEX.CSV
    OUT/0003/SUMMARY.TXT  OUT/0003/EVENTS.CSV  OUT/0003/TRACK.CSV

From the port (needs pyserial), every flight on the card, or those named:

    python3 tools/recorder_dump.py --port /dev/ttyACM0 --out flights
    python3 tools/recorder_dump.py --port COM7 --out flights 3 4

From a saved console log (a terminal's capture), or standard input:

    python3 tools/recorder_dump.py --log console.txt --out flights
"""
import argparse
import os
import re
import sys
import time

BEGIN = re.compile(r"^--- BEGIN (?:FLIGHT (\d+) )?(\S+)\s*$")


def split_blocks(lines):
    """Yield (flight number or None, file name, [lines], complete) for each block."""
    cur = None
    for raw in lines:
        line = raw.rstrip("\r\n")
        m = BEGIN.match(line)
        if m:
            if cur:
                yield cur[0], cur[1], cur[2], False
            cur = (int(m.group(1)) if m.group(1) else None, m.group(2), [])
            continue
        if cur is None:
            continue
        if line.startswith("--- END"):
            yield cur[0], cur[1], cur[2], line == "--- END"
            cur = None
        else:
            cur[2].append(line)
    if cur:
        yield cur[0], cur[1], cur[2], False


def write_block(out, number, name, body):
    folder = out if number is None else os.path.join(out, "%04d" % number)
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, name)
    with open(path, "w", newline="\n") as f:
        for line in body:
            f.write(line + "\n")
    return path


def save(blocks, out):
    saved = []
    for number, name, body, complete in blocks:
        if not complete:
            print("skipped %s%s: no --- END (cut short, or no such file)" %
                  ("" if number is None else "%04d/" % number, name), file=sys.stderr)
            continue
        saved.append(write_block(out, number, name, body))
    return saved


def flights_in_index(lines):
    """The flight numbers in INDEX.CSV's lines (the header skipped)."""
    nums = []
    for line in lines[1:]:
        head = line.split(",", 1)[0]
        if head.isdigit():
            nums.append(int(head))
    return nums


def from_port(port, baud, out, wanted):
    try:
        import serial  # pyserial
    except ImportError:
        sys.exit("--port needs pyserial (pip install pyserial); or save the console to a file and use --log")
    s = serial.Serial(port, baud, timeout=0.5)
    time.sleep(0.2)
    s.reset_input_buffer()

    def ask(cmd, quiet_s=2.0, limit_s=600.0):
        """Send a command; read until --- END and then a quiet gap (or the limit)."""
        s.write((cmd + "\n").encode())
        got, buf, last, start, ended = [], b"", time.time(), time.time(), False
        while time.time() - start < limit_s:
            chunk = s.read(4096)
            if chunk:
                buf += chunk
                last = time.time()
                while b"\n" in buf:
                    line, buf = buf.split(b"\n", 1)
                    text = line.decode("ascii", "replace").rstrip("\r")
                    got.append(text)
                    if text.startswith("--- END"):
                        ended = True
            elif (ended or got) and time.time() - last > quiet_s:
                break
            elif not got and time.time() - start > 5:
                break
        return got

    saved = save(split_blocks(ask("flights")), out)
    index = os.path.join(out, "INDEX.CSV")
    if not os.path.exists(index):
        sys.exit("no index came back: is the card in, and the console on this port?")
    with open(index) as f:
        numbers = flights_in_index(f.read().splitlines())
    if wanted:
        numbers = [n for n in numbers if n in wanted]
    for n in numbers:
        for what in ("summary", "events", "track"):
            print("flight %d %s" % (n, what), file=sys.stderr)
            saved += save(split_blocks(ask("flight %d %s" % (n, what))), out)
    return saved


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    src = ap.add_mutually_exclusive_group()
    src.add_argument("--port", help="the expansion's USB serial port")
    src.add_argument("--log", help="a saved console log ('-' or none: standard input)")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--out", default="flights", help="the folder to write (default: flights)")
    ap.add_argument("flights", nargs="*", type=int, help="with --port: only these flights")
    a = ap.parse_args()
    if a.port:
        saved = from_port(a.port, a.baud, a.out, set(a.flights))
    else:
        f = sys.stdin if not a.log or a.log == "-" else open(a.log, encoding="ascii", errors="replace")
        saved = save(split_blocks(f), a.out)
    for p in saved:
        print(p)
    if not saved:
        sys.exit("nothing saved: no --- BEGIN / --- END blocks")


if __name__ == "__main__":
    main()
