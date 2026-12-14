# ZaxNet commands in timecode user bits

A Nova and an ERX put short commands in the user bits of a SMPTE LTC stream.
Each LTC frame carries one 32-bit user-bit word. A command is a run of those
words with a `FFFF` header. The same block layout is on both boxes. `ubcmd_demo.c`
is the firmware codec, copied so it can be built here, plus a small reader.

Sources:

- Nova firmware, `Source/ZaxNet.cpp` and `Source/ZaxNet.h` (the block codec and the
  `Send*Command` packers) and `Source/TimeCode.cpp` (`UpdateLTCBits` writes a word
  into a frame, `ReadTC` pulls one back out). Command names are
  `GetUBCMDstring` in `Source/ZaxLanCmdStrings.cpp`.
- ERX firmware, `E:\Repos\mic\erx\source\ZaxNet.c` and `ZaxNet.h` (the same codec),
  `TimeCode.c` (`TimeCode_UpdateLTCBits` and the reader), and `Transciever.c`
  (`ParseRXifbBlockType1_ZNET`, `ZaxNet_IFB_TO_ZAXNET_TX`).

## Where the words sit

In each LTC frame the eight user-bit nibbles are the odd nibbles, 1, 3, 5, … 15.
Both firmwares pack them into one 32-bit word with nibble 1 as bits 0-3 and
nibble 15 as bits 28-31 (`TimeCode::UpdateLTCBits` on the Nova,
`TimeCode_UpdateLTCBits` on the ERX).

A timecode reader that shows user bits as eight hex digits, binary group 8 on
the left, is already showing that word. The ERX formats it as
`UserBits[3]:[2]:[1]:[0]`. Paste one word per line. Colons are optional.
`FFFF0703` and `FF:FF:07:03` are the same word.

This demo reads those words. It does not decode the LTC audio itself.

## Who sends them

The Nova transmits. `gZaxnetAllowTCTX` defaults to 1, so `UpdateLTCBits` calls
`TC_InsertUserBitFrame` and a queued block replaces the normal user bits for a
few frames. Scene, take, gain, channel, transport, and the other `Send*Command`
helpers in `ZaxNet.cpp` all leave through that path. The Nova's own reader
(`gZaxnetAllowTCRX`) stays off.

The ERX tree shares one codec and then splits by model (`Init_ZaxNet`):

- An ERX IFB (`MODEL_ERXIFB`) receives. `gZaxnetAllowRX` is 1 and transmit is
  left off, so its timecode output keeps the ordinary user bits. The commands
  are on its timecode input, which is the Nova's stream. `ZaxNet_RX_Handler`
  pulls a finished block with `TC_GetUBcmdBlock`, checks the checksum with
  `DecomposeUBcmdBlock`, and acts on it (transport, chase, gain, and so on).
- An ERX1 or ERXTCD transmits, for a slate. `gZaxnetAllowTX` is 1. The only
  blocks that path actually builds are scene and take, in
  `ZaxNet_IFB_TO_ZAXNET_TX`, and only while ZaxNet is enabled in the menu
  (`RamParms.Zaxnet`). Their character packing is different from the Nova's;
  see below.

While a block is passing through, the reader keeps handing the rest of the
machine the last real user bits (`safe_UB32` in `TC_ReadInUBcmdBlock_FromTCReader`),
so the displayed timecode does not flicker through the command.

## The block

```
word[0]            FF FF  tag  size
word[1]            cmd  checksum  group  unit
word[2 .. size-1]  payload
```

`size` is the count of checksummed words, including the header, and it is at
most 15 (`MAXUBCMDVALUE`). A header is a word whose top 16 bits are `FFFF` and
whose low byte is at most 15. The checksum is the low 8 bits of the sum of every
byte in those `size` words. `InsertCmdBlockCheckSum` stores the value that
makes that sum 0. `DecomposeUBcmdBlock` returns 0 when the block is intact.

The LTC writer sends one extra frame after those `size` words. `TC_SendUBcmdBlock`
sets the end index equal to `wordcount`, and `TC_InsertUserBitFrame` sends
while the index is less than or equal to that end, so the frame at index
`wordcount` goes out too. It is not in the checksum. On a clear buffer it is
`00000000`; after a longer command it can be a leftover word. The reader
consumes it and drops it (`TC_GetUBcmdBlock` copies only `size` words). A log
has to include that extra frame, or the next real user-bit word gets swallowed
as the closer and the block shows up one frame late.

`ubcmd_demo` follows that rule. Feed it the words in order, extra frame included.

## Payload

The Nova helpers in `ZaxNet.cpp` fill the payload, then `CreateRawUBcmdData`
writes the header and the checksum.

| Helper | size | Payload |
|---|---|---|
| `SendByteCommand` | 3 | top byte of word 2. Gain is this byte in quarter-dB steps (255 is full scale). Transport is this byte too. |
| `Send16bitCommand` | 3 | top 16 bits of word 2. Channel is dekaHz in that field (5555 is 555.5 MHz) or an EU channel number. |
| `SendTwo16bitWordsCommand` | 3 | word 2 = first word in the high half, second in the low half |
| `SendTwoWordsCommand` | 4 | word 2, then word 3. Chase carries a timecode offset and user bits this way. |
| `SendStringCommand` | varies | characters from word 2, first character in the top byte of each word, stopped by a 0 byte |

Nova's `InsertUBcmdString` then adds one to `wordcount`. That extra word is
inside the checksum and is zero. The ERX copy of `InsertUBcmdString` does not
add it. The ERX timecode output does not use that function for scene and take.

An ERX1 / ERXTCD scene or take is eight characters in two words
(`ZaxNet_IFB_TO_ZAXNET_TX`, `wordcount` fixed at 4). Each pair sits in a 16-bit
word with the first character in the high byte, and those 16-bit words are
stored low-half first:

```
word2 = pair1 << 16 | pair0
word3 = pair3 << 16 | pair2
```

So the bytes of word 2, top byte first, are character 2, character 3,
character 0, character 1. The demo prints that form as `slate` on scene and
take, and the straight byte order as `text`.

## Command codes

Names are the Nova table (`GetUBCMDstring`). The ERX header stops at `0x9F`
and still calls code 3 `UBCMD_REEL`; on the Nova that same code is
`UBCMD_REEL_ENCAPSULATE` (a command hidden in a reel packet so a Nomad
re-sends it). Codes past `0x9F` are Nova.

| Code | Name | Code | Name |
|---|---|---|---|
| 1 | SCENE | 0x91 | SET_IFB_MODE |
| 2 | TAKE | 0x92 | SET_IFB_FREQ |
| 3 | REEL | 0x93 | SET_TXPWR |
| 4 | SEGNUM | 0x94 | SET_TC |
| 5 | SET_ERX_DLY | 0x96 | SET_TC_RATE |
| 0x81 | GAIN | 0x97 | SET_TC_JMODE |
| 0x82 | CHANNEL | 0x98 | SET_REMOTE_PWR |
| 0x83 | RAMPARMS16 | 0x99 | SET_IDCODE |
| 0x85 | TRANSPORT | 0x9A | SET_DBGMODE |
| 0x86 | CHASE | 0x9B | GAIN_INCDEC (old) |
| 0x87 | IFBMIX | 0x9C | SET_LOWPOWER |
| 0x88 | POWERROLL | 0x9F | SET_TXNAME |
| 0x89 | GAIN_INCDEC | 0xA0-0xA5 | TRX_CFG, URX_CFG, SYS_CFG_A, SYS_CFG_B, URX_PRESET, CL_FREQ_CHANGING |
| 0x8A-0x8F | erase / program / end / new sector / fill | 0xB0-0xB4 | SETFWD_IDCODE, SET_LOC_GRP, SET_VHFCHANKHZ, SET_VHFMODE, SET_VHFTXPWR |

## Run the demo

From this folder:

```text
gcc -Wall -Wextra -std=c99 -o ubcmd_demo ubcmd_demo.c
ubcmd_demo --selftest
ubcmd_demo sample.txt
```

`--selftest` builds a Nova gain command, a Nova scene string, and an ERX take
with the firmware functions, runs them through the writer (extra frame
included), and reads them back. `sample.txt` is that same stream, one word per
line. With no file name the program reads stdin.

A line is eight hex digits. Blank lines and `#` comments are skipped.
`0x` and `:` are fine. A finished block prints the name, tag, group, unit,
word count, checksum, the raw words, and the byte / string views above.
Any other word prints as `user 0A0B0C0D`.
