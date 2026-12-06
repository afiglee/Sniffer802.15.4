# Portable IEEE 802.15.4 sniffer

PIC18F26K22 + MRF24J40MA + LCD 1602. It works standalone (summary on the LCD) and streams every captured frame over UART to a PC for full analysis in Wireshark.

```
firmware/   XC8 firmware for the PIC18F26K22
tools/      sniff2pcap.py – serial stream -> pcap / live Wireshark
```

## Hardware

### Power
```
5 V (USB power bank / LiPo+boost / USB-UART adapter)
 ├── LCD 1602 VDD, backlight
 └── 3.3 V LDO (MCP1700, AP2112, …) ── PIC18F26K22, MRF24J40MA
```
The MRF24J40MA is **3.3 V only** (3.6 V max). Put 100 nF on every VDD pin, plus 10 µF on the 3.3 V rail near the radio.

### Wiring

| PIC pin | Connects to | Notes |
|---|---|---|
| RA0–RA3 | LCD D4–D7 | 3.3 V logic is fine for an HD44780 at 5 V |
| RA4 | LCD RS | |
| RA5 | LCD E | |
| — | LCD R/W → **GND** | write-only, so the LCD never drives 5 V into the PIC |
| — | LCD V0 | 10 k pot between 5 V and GND |
| RA7 | activity LED + 330 Ω → GND | |
| RB0/INT0 | MRF INT | |
| RB1 | button CH- → GND | internal pull-ups |
| RB2 | button CH+ → GND | |
| RB3 | button MODE → GND | |
| RB4 | button PAUSE → GND | |
| RB5 | backlight switch | 1 k → NPN base (or logic-level N-MOSFET gate) in the backlight's low side |
| RB6/RB7 | ICSP PGC/PGD | |
| RC0 | MRF WAKE | held low |
| RC1 | MRF RESET | |
| RC2 | MRF CS | |
| RC3 | MRF SCK | SPI 8 MHz |
| RC4 (SDI1) | MRF SDO | |
| RC5 (SDO1) | MRF SDI | |
| RC6 (TX1) | USB-UART RX | 3.3 V adapter (CP2102, CH340, FT232) |
| RC7 (RX1) | USB-UART TX | |
| MCLR | 10 k to 3.3 V, ICSP | |

No crystal is needed: the PIC runs at 64 MHz from its internal oscillator with the PLL.

## Firmware

Build with XC8 (tested with v3.00):

```bash
cd firmware && make XC8=/Applications/microchip/xc8/v3.00/bin/xc8-cc
```

Flash `firmware/build/sniffer.hex` with MPLAB IPE and a PICkit.

Resource use: about 8 KB of flash (12%) and 2.4 KB of RAM (61%, mostly the 16-frame ring buffer).

How it works:
- The MRF24J40 runs in promiscuous mode with `NOACKRSP` set, so the sniffer never transmits.
- The radio's RX FIFO holds only one frame. The INT0 interrupt copies each frame into a 16-slot RAM ring buffer, together with RSSI, LQI, a 1 µs timestamp and the channel.
- The main loop streams frames over UART at 1 Mbaud, decodes the MAC header for the LCD, and handles the buttons.
- The selected channel is saved in EEPROM.

### Buttons
| Button | Action |
|---|---|
| CH- / CH+ | change channel (wraps 11 ↔ 26; resets the counters) |
| MODE | next screen |
| PAUSE | stop or resume capture |

The backlight turns off after 30 s without a button press. The next press only wakes it.

### Screens
```
Summary          Ch15 -62dB   123      channel, RSSI of last frame, frame count
                 DATA 1A2B>FFFF        type, source>destination
Detail           #123 L 16 P1234       sequence number, length, PAN ID
                 DATA S0A1V1 Q255      security, ACK request, version, LQI
Statistics       D   45 A   40         data / ACK counts
                 B    3 C    2         beacon / command counts
Spectrum         ▁▃▂▁▅█▇▃▁▁▂▁▁▄▂▁      energy on channels 11..26 (16 levels)
```
- Addresses: short addresses appear in upper case (`1A2B`). For long addresses the display shows the low 16 bits in lower case (`a1b2`). `----` means no address.
- Status character after the channel: `P` means paused, `!` means frames were dropped because the ring buffer was full.
- Capture is suspended while the spectrum screen is shown.

The dBm value is a rough linear approximation of the MRF24J40 RSSI curve. The raw RSSI byte is sent to the PC.

## PC tool

```bash
pip install pyserial
```

Live view in Wireshark:
```bash
python3 tools/sniff2pcap.py /dev/tty.usbserial-XXXX | wireshark -k -i -
```

Set channel 20, use the TAP link type (Wireshark then shows RSSI, LQI and channel), save to a file and print frames to the terminal:
```bash
python3 tools/sniff2pcap.py /dev/tty.usbserial-XXXX -c 20 --tap -w capture.pcap -v
```

Option `--raw dump.bin` saves the raw serial stream, and `--input dump.bin` replays it later.

To decode Zigbee or 6LoWPAN, enable those protocols in Wireshark. Encrypted Zigbee also needs the network key under *Preferences → Protocols → ZigBee*.

### Serial protocol (1 Mbaud, 8N1)

Device → PC: `A5 5A | type | plen | payload | chk`, where `chk = (type + plen + Σpayload) & 0xFF`.

| type | payload |
|---|---|
| 0x01 FRAME | channel, rssi, lqi, ts_us (u32 LE), PSDU including FCS |
| 0x02 STATUS | channel, flags (bit0 = paused), dropped (u16 LE) |

PC → device: `'C' <11..26>` sets the channel, `'P'` toggles pause, `'S'` requests a status packet.

## Limitations

- The firmware has not yet been tested on real hardware. It compiles cleanly, and the decoder and PC tool were tested on the host with simulated data.
- While the PIC reads a long frame from the radio (about 0.3–0.5 ms), reception is blocked, so an ACK that follows immediately can occasionally be missed.
- Only the 2.4 GHz O-QPSK PHY (channels 11–26) is supported. Frames with a bad CRC are dropped by the radio. Pass `accept_bad_crc = true` to `mrf_init()` to keep them; Wireshark then flags them.
