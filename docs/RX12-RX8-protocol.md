# Talking to an RX12 and an RX8

How a PC talks to Zaxcom's RX12 and RX8 wireless receivers. NovaRemote's RX8 / RX12 and Nova Receivers pages (`wxui/src/receivers.cpp` for the protocol, `wxui/src/wireless.cpp` for the pages) are built from these notes.

Sources: `E:\Repos\mic\RX12` (the RX12 head), `E:\Repos\mic\MrX` (the receiver module inside an RX8), `E:\Repos\mic\rx8_desktop` (a working desktop app, with captures from a real RX8), and `E:\Repos\NovaTouch\devaqt\rx12` (the old `zaxrx12` screen).

## The boxes

- **RX8:** two MRX modules. Each MRX is four channels: two receiver numbers, each with a side A and a side B. A PC sees receivers 0–3, eight channels.
- **RX12:** a head with six receiver slots of two channels each. A PC sees receivers 0–5, twelve channels. A second head adds slots 6–11.
- **RX16:** not built yet. NovaRemote assumes it works like an RX8 with eight receiver numbers (0–7) and the same keepalive. Check this when its firmware exists.

Receiver `m` carries channel `2m+1` on side A and channel `2m+2` on side B. In single mode both sides tune side A's frequency and work as one channel.

## The frame

ZaxLAN, same layout as the Nova:

```
AA  checksum  length  source  dest  command  payload...
```

- The checksum is the low 8 bits of the sum of every byte after the checksum byte.
- Commands below `0x6f` use a one-byte length.
- Source and dest are receiver numbers. `0xFF` (`HEAD_ADDR`) is the head or the PC. A PC writes to a receiver with source `0xFF` and dest set to the receiver number.

## Commands

All codes are in `Reference/NovaSide_v5.23/ZaxLan.h`.

| Command | Code | Direction | Payload |
| --- | --- | --- | --- |
| `cQUICKLEVELS` | `0x00` | receiver to PC | 18 bytes per receiver (below) |
| `cSUBCH` | `0x03` | receiver to PC | 104 bytes: a 52-byte half per side (below) |
| `cCHANNEL` | `0x04` | PC to receiver | Two little-endian 32-bit frequencies, A then B, in 100 kHz units |
| `cIDCODE` | `0x05` | both | Encryption id. Not used by NovaRemote yet |
| `cMODEBYTES` | `0x06` | PC to receiver | `[1, quick, subch, qrx]`: a version byte, then report periods in 4 ms ticks, 0 for off |
| `cSINGLEMODE` | `0x08` | PC to receiver | Single or dual mode. Not used by NovaRemote yet |
| `cSOFTVER` | `0x0E` | receiver to PC | Module software as text, e.g. `2-48M(MRX)` |
| `cVersion` | `0x20` | both | Unit name and version as text |
| `cRXFORMAT` | `0x66` | both | Empty request. The reply carries the tuning range (below) |

### Quick levels, 18 bytes per receiver

| Bytes | Field |
| --- | --- |
| 0, 1 | RF level for A and B, about 30 (noise) to 80 (overload) |
| 2, 4 | Audio A left and right, signed dB where 20 is 0 dBFS |
| 3 | Flags A: modulation in the low nibble, antennas in bits 4–5, lock A bit 6, lock B bit 7 |
| 5 | Flags B: modulation in the low nibble, single mode bit 4, struct version bits 5–6, valid bit 7 |
| 6 | Battery: A in the low nibble, B in the high nibble, 0–15 |
| 7, 8 | Audio B left and right |
| 9–11 | Error counts |
| 12–13, 14–15 | Frequency A and B, little-endian, 100 kHz units (5550 is 555.0 MHz) |
| 16–17 | Little-endian: transport A bits 0–1, transport B bits 2–3 (0 none, 1 stop, 2 play, 3 record), link quality A bits 4–9, B bits 10–15 |

Modulation codes: 0 US, 1 EU, 2 STEREO, 3 MONO-R, 4 IFB, 5 IFB2, 6 XR, 7–10 ZHD. Only STEREO carries a right channel.

In single mode the lock can arrive on either lock bit. The real RX8 in `rx8_desktop`'s captures sets B's, so treat the receiver as locked if either bit is set.

### Sub-channel, 52 bytes per side

| Bytes | Field |
| --- | --- |
| 23 | Transmitter unit number (the TX ID on the old screen) |
| 24–39 | Transmitter name, NUL-terminated, padded with `_`. Show underscores as spaces and trim them |

A half is only meaningful while that side is locked. The RX12 drops `cSUBCH` when neither side of a receiver is locked.

### RX format reply

| Bytes | Field |
| --- | --- |
| 4–5, 6–7 | Lowest and highest tunable frequency in whole MHz (512 and 614 on the captured RX8) |
| 16–17 | Center frequency in 100 kHz units |

Bytes 8–11 seem to be side B's range but read oddly on the captured unit, so NovaRemote ignores them.

### Changing frequency

`cCHANNEL` holds two 32-bit values in 100 kHz units, one per side. Send `-1` (`FF FF FF FF`) for the side you are not changing. Rewriting a side's frequency retunes it and drops its audio for a moment, even when the value is unchanged.

- An MRX skips values of 0 or below. In single mode it tunes both sides to A's value.
- An RX12 head accepts 4700–12000 (470.0–1200.0 MHz) and only sets B when the slot holds a two-channel module (`RX12\Source\zRemoteRS422.cpp`).

The old `zaxrx12` screen sent both sides the same value in single mode and limited edits to 512.0–700.0 MHz.

## RX12

`RX12\Source\Hardware_UART.cpp` sets two UARTs.

| Port | Baud | Who |
| --- | --- | --- |
| UART 0 | 115200 8N1 | The receiver modules inside the box |
| UART 1 | Depends on the serial port mode | The outside world |

The outside port (`UART_SetExternalMode`):

| Mode | Line |
| --- | --- |
| NOMAD (0) | 38400 8O1, for a Nomad |
| QRX (1) | 115200 8N1 |
| IFB200 (2) | 2400 8N1 |
| REMOTE (3) | 38400 8O1. **This is the PC mode** |

Only REMOTE echoes the modules' packets out of the port (`ZaxLAN_RX12.cpp`). It rewrites the source byte to `slot + 6 × head`, so slots read as receivers 0–5, or 0–11 with two heads. The PC sends nothing to start the flow.

The head also sends `cVersion` on its own, about every 2 seconds: `RX-12 <version> <name>` or `RX-12RM ...` for the rack mount, and `RX12 <version> sn<serial>` from another path. NovaRemote recognizes all of them.

The old screen was a 3 by 4 grid of receivers, and a cell went offline after 6 seconds with no packet. The Center Freq, Scan and Refreq buttons were commented out, so there is no proven packet for them.

## RX8

Two paths reach an RX8. Both carry the same ZaxLAN frames.

### RS422

The 115200 UART in `MrX\source\Hardware.cpp` is the link between the two MRX modules. The PC port is a software UART whose speed comes from the RX8's **RS422 MODE** setting (`MrX\source\Screens.cpp`):

| RS422 MODE | Line |
| --- | --- |
| `PC_OR_NOVA_(38K_baud)` | 38400 8O1. **This is the PC mode** |
| `CAMERA_LINK_(4800_baud)` | 4800 |
| `QRX-235 (115K_baud)` | 115200 |
| IFB (the default) | 2400 |

The large packets a PC needs (`cQUICKLEVELS`, `cSUBCH`, `cSOFTVER`, `cRXFORMAT`, `cMODEBYTES`, and anything over 70 bytes) are not sent below 38400 baud. They are also not sent when the host's version string starts with `CL` or `IF` (`MrX\source\zRemoteRS422.cpp`). `rx8_desktop` uses 38400 8O1 only (`RX8_BAUD`, checked on an FTDI adapter).

What the RX8 sends:

- `cVersion` from source `0xFF` every 800 ms: `RX8 v2-48 id=E660BCF3237E3433`. The id is 8 bytes of ROM id in hex, and it is stripped at 2400 baud.
- `cQUICKLEVELS` from source 0 as **one 72-byte packet for the whole box**: four 18-byte blocks for receivers 0–3. A block with struct version above 0 and the valid bit clear is an empty slot.
- `cSUBCH` and `cSOFTVER` per receiver, from that receiver's number.

**The RX8 reports nothing until the PC asks.** The MRX that talks to the PC starts with every report period at 0, which is off. `ZaxLAN.cpp` forces default periods only on the other boards. `rx8_desktop` sends this keepalive about once a second, and NovaRemote copies it:

- An empty `cRXFORMAT` to receiver 0 (source `0xFF`).
- `cMODEBYTES` `[1, 25, 250, 4]` to each receiver 0–3: quick levels every 100 ms and sub-channel every 1 s.

The MRX clips periods to 50–5000 ms and treats a sub-channel or QRX period under 100 ms as off. The builder never sends a period under 4 ticks, so the unused QRX field goes out as 4, which the MRX turns off.

Golden frames from `rx8_desktop`'s `golden_frames.txt`, which NovaRemote's builders reproduce byte for byte:

```
rx-format request       aa 65 00 ff 00 66
mode bytes, receiver 0  aa 21 04 ff 00 06 01 19 fa 04
RX 5 (2 A) to 548.8     aa 8e 08 ff 02 04 70 15 00 00 ff ff ff ff
RX 8 (3 B) to 557.0     aa e1 08 ff 03 04 ff ff ff ff c2 15 00 00
```

### UDP

The desktop app's primary path (`PLAN.md`, checked against a live RX8):

- Listen on UDP **4242**.
- Announce `cVersion` `"ZNETCOM v3.75 sn000000"` to multicast **239.254.233.233:4243** about once a second, one interface at a time.
- A peer is real after one datagram with a valid frame, and is dropped after about 5 seconds of silence.
- Keepalive about once a second: request rx-format, id-code, and mode-bytes for receivers 0–3 (meters about every 100 ms, sub-channel about every 1 s). This is the same keepalive as on serial.
- One datagram per peer, body up to about 391 bytes, and not faster than about every 300 ms.
- A new unit gets the `cCommand` text `MuteSOFT=1`. That only stops its `cSOFTVER` packets (`gMuteSoftVerCommands` in `MrX\source\ZaxLAN.cpp`). It does not touch audio.
- UDP checksums were not trusted by the old daemon. The desktop app counts mismatches and still accepts the frame. Serial is strict.
- Several frames can sit in one datagram, after a small UDP header. Datagrams are capped near 400 bytes.

Announcing on a network makes real units start talking to this PC. Don't do it on a live show network without meaning to.

### Dante

The MRX does not speak Dante control by itself. `MrX\source\Dante.cpp` talks to a Brooklyn Dante board over SPI. UDP is bridged as a Brooklyn "UDP packet bridge" (BHIP packet type 3): a 16-byte header, then the payload, COBS-encoded, with the SPI sentinel `0x444E5445`. The bridged UDP port is **4242**, and the payload is ZaxLAN prefixed with the magic word `ZLAN`. There is no TCP control port in this code. A PC on the Dante network still ends up exchanging ZaxLAN over UDP 4242, which is the same conversation as the direct UDP path above.

## Nova's own receivers (Nova 5.26 and later)

A Nova has up to two MRX modules (ports RXA and RXB), so up to four receivers, numbered 0–3. Receiver N feeds the Nova's RX inputs 2N+1 and 2N+2. From firmware 5.26 the Nova can pass its modules' packets on to the PC over the remote serial link.

- **Asking.** The PC sends `cMODEBYTES` (`0x06`) with source 0 and destination 0. The payload is the same four bytes a receiver takes, in 4 ms ticks: byte 1 is the quick-levels interval and byte 2 the `cSUBCH` interval. The Nova raises them to at least 200 ms and 1 s. A 0 turns that report off. The request covers all four receivers.
- **Keeping it going.** The Nova stops 3 s after the last request, and at once when the PC link drops. NovaRemote asks once a second, and only while the Nova Receivers page is open.
- **What arrives.** Ordinary receiver frames with the destination byte 0 and the source byte set to the receiver number 0–3: `cQUICKLEVELS` and `cSUBCH` at the rates above (no `cSUBCH` while neither side has signal), `cSOFTVER` and `cRXFORMAT` whenever a module sends them, and both again every 5 s, rebuilt by the Nova from what the modules reported at boot. The Nova drops a whole packet rather than send part of one when its transmit buffer is nearly full.
- **Tuning.** `cCHANNEL` (`0x04`) with source 0 and destination set to the receiver number, same payload as for a receiver: two little-endian int32 values in 100 kHz units, `-1` to leave a side alone. The Nova tunes the same way its front panel does, and accepts only 470.0–849.9 MHz. It ignores the request in Japan mode. Firmware 5.26 to 5.28 can crash on this command (the PC-link task overflowed its stack building the frame for the MRX), so only send it to 5.29 or later.
- **Older firmware.** Before 5.26 the Nova sends no receiver packets to the PC (its old echo code sat behind a check that was always false). NovaRemote only asks a Nova reporting 5.26 or later.

Because a Nova can send receiver frames, a receiver frame alone no longer proves the device is a receiver. See step 1 below.

## What NovaRemote does

Serial only, at the 38400 8O1 NovaRemote already uses for a Nova.

1. **Decide the device.** Any packet that is not a receiver command means a Nova, which gets the usual handshake. A receiver's `cVersion` (`RX8`, `RX-12`, `RX12`, `RX16`, `MRX`) means a receiver. Otherwise, after 1.5 s of nothing but receiver commands (`0x00`–`0x0E`, `0x66`), it is a receiver. A receiver gets no Nova handshake, and NovaRemote opens the RX8 / RX12 page. With a Nova, receiver frames go to the Nova Receivers page.
2. **Keep an RX8 reporting.** For an RX8, an RX16, or a bare MRX, send the rx-format request and mode bytes every second. An RX12 needs nothing.
3. **Show a cell per receiver.** The cells come from quick levels, plus names from `cSUBCH` while locked. A receiver goes to "No module" after 6 seconds without quick levels. The grid is 2 by 2 for four receivers, 3 by 2 for six, and 4 wide beyond that.
4. **Change frequency** when a channel is clicked. Send `cCHANNEL` to that receiver with `-1` for the other side. The allowed range comes from the rx-format reply when the unit sends one, otherwise 470.0–1200.0 MHz (the RX12 head's check). Side B of a single-mode receiver cannot be set on its own.

Still to do: scan, center frequency, single/dual mode, encryption (`cIDCODE`), and the UDP transport. `rx8_desktop` has builders for all of them.
