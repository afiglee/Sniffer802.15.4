#!/usr/bin/env python3
"""
sniff2pcap.py - read the PIC18/MRF24J40 sniffer UART stream and write pcap.

Live capture into Wireshark:
    python3 sniff2pcap.py /dev/tty.usbserial-XXXX | wireshark -k -i -

Save to a file, set channel 20, show frames on the terminal:
    python3 sniff2pcap.py /dev/ttyUSB0 -c 20 -w capture.pcap -v

Replay a raw recording made with --raw:
    python3 sniff2pcap.py --input dump.bin -w capture.pcap

Device -> PC packet:  A5 5A | type | plen | payload | chk
  chk = (type + plen + sum(payload)) & 0xFF
  type 0x01 FRAME : channel, rssi, lqi, ts_us[4] LE, psdu (incl. FCS)
  type 0x02 STATUS: channel, flags (bit0 paused), dropped[2] LE

Requires pyserial for live capture:  pip install pyserial
"""
import argparse
import struct
import sys
import time

SYNC = b"\xA5\x5A"
PKT_FRAME = 0x01
PKT_STATUS = 0x02

LINKTYPE_IEEE802_15_4_WITHFCS = 195
LINKTYPE_IEEE802_15_4_TAP = 283

FRAME_TYPES = {0: "BCN", 1: "DATA", 2: "ACK", 3: "CMD"}


def rssi_to_dbm(rssi):
    """Same rough approximation as the firmware (mrf_rssi_dbm)."""
    return max(-90.0 + rssi / 5.0, -100.0)


class Parser:
    """Incremental parser for the sniffer byte stream (resyncs on errors)."""

    def __init__(self):
        self.buf = bytearray()
        self.bad = 0

    def feed(self, data):
        self.buf += data
        out = []
        while True:
            i = self.buf.find(SYNC)
            if i < 0:
                # keep a trailing 0xA5 in case the sync is split
                del self.buf[: max(0, len(self.buf) - 1)]
                return out
            if i:
                del self.buf[:i]
            if len(self.buf) < 4:
                return out
            ptype, plen = self.buf[2], self.buf[3]
            total = 4 + plen + 1
            if len(self.buf) < total:
                return out
            payload = bytes(self.buf[4 : 4 + plen])
            chk = (ptype + plen + sum(payload)) & 0xFF
            if chk != self.buf[4 + plen]:
                self.bad += 1
                del self.buf[:1]  # resync
                continue
            del self.buf[:total]
            out.append((ptype, payload))


class PcapWriter:
    def __init__(self, fh, tap):
        self.fh = fh
        self.tap = tap
        self.base_host = None
        self.base_dev = None
        self.last_ts = None
        self.wraps = 0
        link = LINKTYPE_IEEE802_15_4_TAP if tap else LINKTYPE_IEEE802_15_4_WITHFCS
        fh.write(struct.pack("<IHHiIII", 0xA1B2C3D4, 2, 4, 0, 0, 65535, link))
        fh.flush()

    def _timestamp(self, ts_us):
        # Device clock is a 32-bit microsecond counter: unwrap it and anchor
        # it to host time at the first frame.
        if self.last_ts is not None and ts_us < self.last_ts:
            self.wraps += 1
        self.last_ts = ts_us
        dev = ts_us + (self.wraps << 32)
        if self.base_host is None:
            self.base_host = time.time()
            self.base_dev = dev
        t = self.base_host + (dev - self.base_dev) / 1e6
        sec = int(t)
        return sec, int(round((t - sec) * 1e6)) % 1000000

    @staticmethod
    def _tlv(t, value):
        pad = (-len(value)) % 4
        return struct.pack("<HH", t, len(value)) + value + b"\0" * pad

    def write(self, ch, rssi, lqi, ts_us, psdu):
        if self.tap:
            tlvs = (
                self._tlv(0, bytes([1]))                              # FCS type: 16-bit CRC
                + self._tlv(1, struct.pack("<f", rssi_to_dbm(rssi)))  # RSS (dBm)
                + self._tlv(3, struct.pack("<HB", ch, 0))            # channel, page 0
                + self._tlv(10, bytes([lqi]))                         # LQI
            )
            data = struct.pack("<BBH", 0, 0, 4 + len(tlvs)) + tlvs + psdu
        else:
            data = psdu
        sec, usec = self._timestamp(ts_us)
        self.fh.write(struct.pack("<IIII", sec, usec, len(data), len(data)) + data)
        self.fh.flush()


def fcs_ok(psdu):
    """IEEE 802.15.4 FCS: CRC-16/KERMIT, transmitted little-endian."""
    if len(psdu) < 2:
        return False
    crc = 0
    for b in psdu[:-2]:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0x8408 if crc & 1 else crc >> 1
    return crc == (psdu[-2] | psdu[-1] << 8)


def describe(ch, rssi, lqi, psdu):
    if len(psdu) >= 3:
        fcf = psdu[0] | psdu[1] << 8
        ftype = FRAME_TYPES.get(fcf & 7, "T%d" % (fcf & 7))
        seq = psdu[2]
    else:
        ftype, seq = "?", 0
    return "ch%-2d %4.0fdBm lqi%3d %-4s seq%3d len%3d %s %s" % (
        ch, rssi_to_dbm(rssi), lqi, ftype, seq, len(psdu),
        "FCS-ok " if fcs_ok(psdu) else "FCS-BAD", psdu.hex(),
    )


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("port", nargs="?", help="serial port, e.g. /dev/tty.usbserial-XXXX or COM5")
    ap.add_argument("-b", "--baud", type=int, default=1000000)
    ap.add_argument("-c", "--channel", type=int, help="set channel 11..26 on start")
    ap.add_argument("-w", "--write", default="-", help="pcap output file ('-' = stdout, default)")
    ap.add_argument("--tap", action="store_true",
                    help="use 802.15.4 TAP link type (adds RSSI, LQI, channel in Wireshark)")
    ap.add_argument("--raw", help="also save the raw serial stream to this file")
    ap.add_argument("--input", help="read a raw stream file instead of a serial port")
    ap.add_argument("-v", "--verbose", action="store_true", help="print frames to stderr")
    args = ap.parse_args()

    if not args.port and not args.input:
        ap.error("give a serial port or --input FILE")

    out = sys.stdout.buffer if args.write == "-" else open(args.write, "wb")
    pcap = PcapWriter(out, args.tap)
    parser = Parser()
    raw = open(args.raw, "wb") if args.raw else None
    log = sys.stderr
    frames = 0

    if args.input:
        src = open(args.input, "rb")
        read = lambda: src.read(4096)
        ser = None
    else:
        try:
            import serial
        except ImportError:
            sys.exit("pyserial is required:  pip install pyserial")
        ser = serial.Serial(args.port, args.baud, timeout=0.05)
        ser.reset_input_buffer()
        if args.channel is not None:
            if not 11 <= args.channel <= 26:
                sys.exit("channel must be 11..26")
            ser.write(b"C" + bytes([args.channel]))
        ser.write(b"S")
        read = lambda: ser.read(ser.in_waiting or 1)

    try:
        while True:
            data = read()
            if not data:
                if args.input:
                    break
                continue
            if raw:
                raw.write(data)
            for ptype, p in parser.feed(data):
                if ptype == PKT_FRAME and len(p) >= 7:
                    ch, rssi, lqi = p[0], p[1], p[2]
                    ts = struct.unpack_from("<I", p, 3)[0]
                    psdu = p[7:]
                    pcap.write(ch, rssi, lqi, ts, psdu)
                    frames += 1
                    if args.verbose:
                        print(describe(ch, rssi, lqi, psdu), file=log)
                elif ptype == PKT_STATUS and len(p) >= 4:
                    dropped = p[2] | p[3] << 8
                    print("[status] channel %d%s, dropped %d" % (
                        p[0], " (paused)" if p[1] & 1 else "", dropped), file=log)
    except (KeyboardInterrupt, BrokenPipeError):
        pass
    finally:
        if ser:
            ser.close()
        if raw:
            raw.close()
        print("[done] %d frames, %d bad packets" % (frames, parser.bad), file=log)
        try:
            out.flush()
        except BrokenPipeError:
            pass


if __name__ == "__main__":
    main()
