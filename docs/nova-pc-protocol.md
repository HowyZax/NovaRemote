# Talking to a Nova from a PC

How a PC remote controls a Zaxcom Nova or Nova2 over the RS-422 port. This is the
layer NovaRemote itself uses (`wxui/src/remote.cpp`, `wxui/src/protocol.h`). It is a
starting reference for a compatible remote or a bridge box; it is not a release of the
firmware source.

Sources: `Reference/NovaSide_v5.23/` in this repo (cited as NS:file:line), the Nova
firmware (`Source/RemoteOasis.cpp`, `Source/Remote_PC.cpp`, `Source/Remote.cpp`), and
`docs/RX12-RX8-protocol.md` for the shared ZaxLAN frame.

## Firmware

The features in this document up to 5.29 are in the Nova v5.29 beta
(`Nova_v5.29-BETA.zip`) in the
[Zaxcom Nova firmware folder](https://drive.google.com/drive/folders/1dwWq18Ii4md4HwiwqIk881tjSH8hrbj9).
Older betas are in its `OldVersions` folder. The zip has `NovaProgFile_v5.29.bin`, the release notes, and
`Docs/NotesForDevelopers.txt`, a plain-text summary of this document. To install, copy
the `.bin` to a CF card, put it in the mirror slot, and hold STAR while powering on.

Firmware 5.29 fixes a crash on 5.26 to 5.28 when a PC tunes one of the Nova's own
receivers with `cCHANNEL`. The Nova shows "RUNTIME ERROR ... task=DiskMan" and needs a
power cycle. Nothing changed in the protocol; don't send `cCHANNEL` to a Nova older
than 5.29.

## The frame

ZaxLAN, the same layout the receivers use:

```
AA  checksum  length  source  dest  command  payload...
```

- The checksum is the low 8 bits of the sum of every byte after the checksum byte.
- Commands below `0x6f` use a one-byte length; `0x6f` and up use a two-byte length.
- For a PC talking to a Nova, source and dest are both `0`.
- Command codes are in `Reference/NovaSide_v5.23/ZaxLan.h`.

The port runs at 38400 baud, 8 data bits, odd parity, 1 stop bit. See
`nova-rs422-hardware.md` for the wiring.

## Connecting, and the licence guardrail

The PC announces itself with a `cVersion` (`0x20`) string of the form
`PCnovaT-0.94.0#01.01`:

- `PCnova` is the tag the recorder looks for (NS:Remote.cpp, `PCGUIconnected()` checks
  `gPCGUI_Ver[2..3] == "no"`).
- The character at index 6 is the mode: `T` for a Touch-style client, `O` for an
  Oasis-style client.
- The `01.01` after `#` is the **protocol version** the recorder accepts.

The recorder only accepts settings and transport from a PC when `PCGUIconnected()` is
true (NS:Remote.cpp). That is the licence gate, and it is deliberate:

1. an Aria or Oasis control surface is connected in line, **or**
2. the Nova has the Nova Touch option installed, **or**
3. the Nova is within about 10 minutes of boot (demo mode).

Without one of those, the Nova refuses the connection and shows "Nova Refused
Connection". A remote or bridge must not try to defeat this gate (for example by
posing as an Aria/Oasis). Respect it, and build against it.

## Capability and versioning

There is no separate "capability" command. A client negotiates on two things:

- the protocol version after `#` in its own identity string, and
- the recorder's firmware version, sent in the Nova's `cVersion` reply.

Gate features on the firmware version, the way NovaRemote does:

| Feature | Needs Nova firmware |
|---|---|
| Nova Receivers (MRX status) | 5.26 |
| Nova Receivers tuning (`cCHANNEL`) | 5.29 (5.26-5.28 can crash) |
| Transport over the PC link (`transport.*`) | 5.27 |
| Output meters 7-8 on Nova2 (`cOutPeaks`) | 5.27 |
| Output names (`SETTING_OUTPUTMIX_NAMES`, id 21) | 5.27 |
| Output level 1-6 (`SETTING_OUTPUT_LEVEL`, id 165) | 5.28 |
| Push track names to transmitters (`txnames.send`) | 5.28 |
| Capability query (`caps?`) | 5.28 |

### Capability query (5.28)

Send a `cEvent` with the string `caps?`. The Nova answers with a `cEvent` string such
as `caps:transport,outnames,outlevel,txnames,mrx,outmeters8` (`outmeters8` only on a
Nova2). It is read-only, so it answers even without the Touch option. Older firmware
does not answer; fall back to the version table above. An Aria in line passes the reply
through.

## Reading state

- Ask for a full dump with `cRequest` (`0x54`). The Nova replies with the current
  value of every setting it exposes. An empty `cRequest` from a connected GUI re-sends
  everything (5.24+).
- Meters arrive unprompted: `cInPeaksMix8` (`0x10`) input meters, `cBusPeaks` (`0x11`)
  track/bus meters, `cOutPeaks` (`0x12`) output meters. On a Nova2 running 5.27+,
  `cOutPeaks` carries all 8 outputs; older firmware and Nova1 carry 6.
- Timecode and transport status come through the timecode/transport reports the Nova
  sends while connected.

## Writing a setting

Settings are written with `cSetting` (`0x55`). The payload is a packed array: a 2-byte
setting id, then one or more values, with the index/omit rules documented in
`Reference/NovaSide_v5.23/README.md` ("the setting packet"). The handler is in
NS:RemoteOasis.cpp (`case cSetting`), which refuses everything unless
`PCGUIconnected()`.

- Setting ids, names and array shapes are in `Reference/NovaSide_v5.23/protocol.h`.
- The **bounds** written in `protocol.h` are from the 2016 generator and are stale.
  Trust the dump instead: `Remote_PC.cpp` `SendAllToTablet` and the `SendSetting_Array*`
  calls show the real index space and units (NS:README.md).
- The matching `OnSetting*` handler in `NomadUIsettings.cpp` shows what the recorder
  does with a value, including any PC-to-Nova channel remap (`ConvertPCchanToNova`).

## Transport (new in firmware 5.27)

Send a `cEvent` (`0x57`) string:

| String | Action |
|---|---|
| `transport.rec` | Start recording |
| `transport.play` | Play |
| `transport.stop` | Stop |

These obey the same `PCGUIconnected()` gate as settings. Before 5.27 there was no PC
transport command; the only path was a surface key code (`cKey` REC `0x80` / STOP
`0x81`), which still works for a client with the Touch option but is not the
recommended interface for a PC.

Other `cEvent` strings the Nova already accepts: `jam.tc`, `jam.ub`, `jam.date`,
`jam.time`, `mp3.rec`, `mp3.stop` (NS:RemoteOasis.cpp, `case cEvent`).

## Outputs

- **Output names** use `SETTING_OUTPUTMIX_NAMES` (id 21), new in 5.27. It is a 1D
  string array, index 0-7 (outputs 1-8), up to 20 characters each. The Nova sends all
  8 in the full dump and stores PC writes in NV, so they survive a power cycle.
  Factory defaults are `Out 1` to `Out 8`. Ignore the `Text{1}` shape in `protocol.h`;
  that bound is stale. Firmware before 5.27 ignores the write.
- **Output level** is `SETTING_OUTPUT_LEVEL` (id 165), new in 5.28. It is a 1D menu
  array, index 0-5 for outputs 1-6, values `0` = -35 dBu, `1` = -10 dBu, `2` = 0 dBu. It
  uses the same handlers as the front-panel level menus and is sent in the full dump.
  The 1A/2A copy outputs and Nova2 outputs 7-8 have no level setting. Id 165 is not in
  `Reference/NovaSide_v5.23/protocol.h` or NovaTouch's `makesettings.lua`; it was added
  to the firmware by hand.
- **Output meters 7-8** are fixed in 5.27 on Nova2 (see above).

## Transmitters

Do **not** send a `cQRXTX` (`0x50`) carrying the ZaxNet sub-command `0x9F`
(`UBCMD_SET_TXNAME`) from a PC session. That command is meant to come from the IFB
board, and sending it from the PC blanked bodypack names on a real Nova.

To rename packs from a PC (5.28+): set the track names with `SETTING_TRACK_NAME`, then
send a `cEvent` with `txnames.send`. For the next 5 seconds the Nova sends each track's
name (first 8 characters, upper case) to the transmitter assigned to that track over
ZaxNet. That needs the IFB module on and a TX ID on the track. It obeys the same Touch
guardrail as transport. Firmware 5.28 also fixed a bug where a blank track name was
sent and blanked the pack's name; it now skips empty names.

## Text fields

Keep text writes within the field limits and to plain printable ASCII. The current
limits (confirm against the target firmware before relying on them) are roughly:
headphone preset 6, track name 16, note 30, transmitter name 8. Over-long or
non-printable text should be avoided; it has been a source of disconnects.
