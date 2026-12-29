# Nova and Nova2 setup files

This note describes the six setup files a Nova or Nova2 writes to the mirror CF card. It is written for a person or a program, including an AI coding tool, that needs to read those files or generate them.

The units in these files are the recorder's own units. They are not the units used on the RS-422 PC link. A value copied from a PC remote dump, or from the NovaRemote protocol notes, will be wrong if it is written into an INI file without conversion.

This note describes the file format as the current Nova firmware writes and reads it. The firmware version checked for this note is v5.30. It is not a licence to the firmware, and it is not a guarantee that every key behaves the same way on every older firmware. After generating a file, store the recorder's current setup, recall the generated file on a spare card with the recorder stopped, and compare the menus with the file.

## How a store and a recall use the files

A store writes these six files to the mirror card. Mirroring must be off. A recall cannot be done while the recorder is recording.

| File | What it holds |
|---|---|
| `Deva.INI` | Machine state: sample rate, timecode, meters, names, IFB, AutoMix, and other recorder settings |
| `DevaMirror.INI` | Mirror-card record format, track enables, and sound-report text |
| `DevaAIC.INI` | Analog inputs, returns, digital inputs, and receiver modules |
| `DevaODBC.INI` | Disk-track limiters and output-bus settings |
| `DevaEQ.INI` | Five EQ memories |
| `DevaMix.INI` | Fader assigns, headphone presets, the disk mix, and the output mix |

A card recall looks for `Deva.INI`, `DevaMirror.INI`, `DevaAIC.INI`, `DevaMix.INI`, and `DevaODBC.INI`. The recall path in the firmware checked for this note does not copy `DevaEQ.INI` back from the card. The live notch and EQ settings that affect the inputs are in `DevaAIC.INI`. `DevaEQ.INI` holds stored EQ memories. A program that wants to change what an input is doing should edit `DevaAIC.INI`.

The recorder also keeps setup presets in its own memory. The card files are the form a computer can read.

## Text format

The files are plain text. A section header is a line such as:

```
[ANALOG INPUT CONTROL 1]
```

A setting is a key, an equals sign, and a value:

```
Trim=-3.5
SampleRate = 48000
Meter1="Boom"
```

`Deva.INI` usually writes spaces around the equals sign. `DevaAIC.INI` usually writes the key, the equals sign, and the value with no spaces. A reader should accept either form.

The reader uppercases unquoted keys, section names, and unquoted values before it compares them. `trim=-3.5` and `Trim=-3.5` are the same key. Quoted strings keep their case. Write the spellings in this note, because those are the spellings the recorder itself writes.

A line that starts with `;` is treated as a comment by the reader. The recorder does not write comments.

A quoted string is text between double quotes. Meter labels, output names, notes, headphone preset names, and sound-report fields use quotes.

Section numbers and key numbers are part of the name. `Meter1` and `Meter2` are different keys. The number is taken from the trailing digits.

## Rules that cause a generated file to be wrong

These are the mistakes most likely to produce a file that looks plausible and still loads the wrong setup.

1. **Many off or default keys are omitted when the recorder writes a file.** A missing `MicLevel`, `Mic48V`, `InputDelayOn`, analog `HPFonOff`, `PhaseInvert`, `EQ`, or `LinkGroup` means the writer considered that item off or unused. A missing `Trim` means the trim was 0. The reader changes a setting only when the matching key is present. A missing key does not, by itself, prove that a recall clears the previous value. When generating a file, write the off state explicitly wherever the reader accepts `Off`: `MicLevel=Off`, `Mic48V=Off`, `InputDelayOn=Off`, `HPFonOff=Off`, `EQ=Off`, `Comp=Off`.

2. **`PhaseInvert` is not a normal On/Off key.** The writer emits `PhaseInvert=On` only when the input is inverted, and emits nothing when it is not. The reader sets phase invert whenever the key is present, and it ignores the value. `PhaseInvert=Off` still turns invert on. To describe a non-inverted input, omit the key. Whether a card recall clears a previous invert before it reads the file should be confirmed on the recorder.

3. **Input delay is a sample count.** In an input section, `Delay` is samples, from 0 to 8192. It is not milliseconds, and it is not tenths of a millisecond. Milliseconds are `samples * 1000 / sampleRate`. At 48 kHz, 480 samples is 10.0 ms, and 8192 samples is about 170.7 ms. The delay is heard only when `InputDelayOn=On`. Analog sections always contain `Delay`. Digital sections omit `Delay` when the sample count is 0.

4. **Output delay is in milliseconds.** In `[OUTPUT BUS n]`, `Delay` is milliseconds. 0 means the output delay is off. The front-panel range is 0 to about 682 ms.

5. **The RS-422 PC link uses other units.** On that link, input delay travels in 0.1 ms steps, compressor attack and decay travel in milliseconds, and a ratio of 4.0 is sent as 40. An INI file stores input delay in samples, compressor attack and decay in seconds, and ratio as a real number such as `4.0`.

6. **A notch is an EQ band type.** There is no separate notch-enable key. `EQ=On` means the EQ block is in circuit. `EQ0` and `EQ1` are the two bands. Band type 4 is a notch. Band type 0 is off.

7. **Headphone sources are tracks, returns, and outputs.** A headphone preset does not list raw inputs. Track 3 in a headphone mix is the token `disk3`.

8. **Outputs 1-4 and outputs 5-8 are different mixers.** Outputs 1-4 use the same kind of mix tokens as the disk mix. Outputs 5-8 use a shorter token list, with no pre-fader, post-fader, or polarity marks.

9. **Fader-bank section numbers start at 0.** `[FADER ASSIGN PRESET 0]` is the first bank. Disk-mix, output-mix, and headphone preset numbers start at 1.

10. **Disk-mix keys are written as `Disk1`, not `disk1`.** The token `disk1` is a headphone or output source. The disk-mix line for track 1 is `Disk1=`.

## Channel numbers

Analog sections in `DevaAIC.INI`:

| Section | Input |
|---|---|
| `[ANALOG INPUT CONTROL 1]` | Analog 1 |
| `[ANALOG INPUT CONTROL 2]` | Analog 2 |
| `[ANALOG INPUT CONTROL 3]` | Analog 3 |
| `[ANALOG INPUT CONTROL 4]` | Analog 4 |
| `[ANALOG INPUT CONTROL 5]` | Return 1 |
| `[ANALOG INPUT CONTROL 6]` | Return 2 |

Digital sections:

| Section | Input |
|---|---|
| `[DIGITAL INPUT CONTROL 1]` through `[DIGITAL INPUT CONTROL 8]` | AES 1 through AES 8 |
| `[DIGITAL INPUT CONTROL 9]` through `[DIGITAL INPUT CONTROL 16]` | RX 1 through RX 8 |

A Nova1 omits digital sections for inputs that machine does not have, including digital 5 through 8. A Nova2 writes all 16 digital sections. A reader should use the sections that are present, and should not invent the missing ones.

Inside the recorder, the input list used by the audio code has dummy slots between the returns and the AES inputs. The INI files do not use those dummy slots. Analog section 5 is Return 1. Digital section 1 is AES 1. A program should not add 10 to an INI section number.

In mix lines, analog inputs and returns share the `a` tokens, and AES inputs and receiver inputs share the `d` tokens:

| Token | Source |
|---|---|
| `a1`, `a2`, `a3`, `a4` | Analog 1-4 |
| `a5`, `a6` | Return 1-2 |
| `d1` through `d8` | AES 1-8 |
| `d9` through `d16` | RX 1-8 |
| `disk1` through `disk16` | Record tracks 1-16, when used as a source |
| `o1` through `o4` | Outputs 1-4, when a disk track or outputs 5-8 take an output |
| `s` | Slate |
| `t` | Tone |
| `s1` | Talk 1 |

The reader also accepts the longer names `analog1`, `digital1`, `slate`, and `tone`. The recorder writes the short tokens.

## Input delay

Analog 1, delay on, 10.0 ms at 48 kHz:

```
[ANALOG INPUT CONTROL 1]
InputDelayOn=On
Delay=480
Hipass=80
HPFonOff=Off
EQ=Off
EQ0=0,60,9.9,0.00
EQ1=0,120,9.9,0.00
Comp=Off
```

`Delay=480` means 480 samples. At 48 kHz that is 10 ms. At 96 kHz the same 10 ms is `Delay=960`. Use the sample rate stored in `Deva.INI` as `SampleRate`.

The reader clips `Delay` to the range 0 through 8192. A value outside that range is not stored as written.

`InputDelayOn` is the enable. A stored `Delay` value can be present while the delay is off. The time is applied only when the enable is on.

On the RS-422 PC link, the same delay is sent in 0.1 ms steps, and the PC value is one byte, so that link can express at most 25.5 ms. The INI file can store the full sample range, up to 8192 samples. Do not write a PC delay byte into `Delay`.

## Notch filter and the other EQ bands

Notch 1 on analog 1, 60 Hz, Q 9.9, with the EQ block in circuit, and notch 2 off:

```
[ANALOG INPUT CONTROL 1]
EQ=On
EQ0=4,60,9.9,0.00
EQ1=0,120,9.9,0.00
```

Each `EQ0` or `EQ1` value has four fields, in this order:

```
type,frequency,Q,gain
```

| Field | Meaning | Accepted when the file is read |
|---|---|---|
| type | Filter type | 0 through 7 |
| frequency | Frequency in Hz | 30 through 20000 |
| Q | Q | 0.5 through 9.9 |
| gain | Gain in dB | -24 through 24 |

| Type | Filter |
|---|---|
| 0 | Off |
| 1 | Low shelf |
| 2 | High shelf |
| 3 | Peaking |
| 4 | Notch |
| 5 | High pass |
| 6 | Band pass |
| 7 | Low pass |

The recorder's notch control uses type 4. The default notch Q is 9.9. Gain is still written for a notch. A band whose type is 0 is off even when frequency, Q, and gain are present.

`EQ=On` and `EQ=Off` are the in-circuit switch for the whole EQ block on that input. `EQ0` and `EQ1` are the bands. The reader treats `EQ=On` as in circuit, and any other `EQ=` value as out of circuit. The writer emits `EQ=On` only when the block is in circuit, and it always emits `EQ0` and `EQ1`.

The Nova input EQ used by these files has two bands, `EQ0` and `EQ1`. The writer does not emit `EQ2`, `EQ3`, or `EQ4` for an input.

The same four-field form appears in `DevaEQ.INI`:

```
[EQ MEMORY 1]
Section0=4,60,9.9,0.00
Section1=0,120,9.9,0.00
Section2=0,1000,1.0,0.00
Section3=0,1000,1.0,0.00
Section4=0,1000,1.0,0.00
```

`DevaEQ.INI` holds five memories, `[EQ MEMORY 1]` through `[EQ MEMORY 5]`. Each memory has `Section0` through `Section4`. Those memories are not the live input notches. The live notches are `EQ0` and `EQ1` in the input sections of `DevaAIC.INI`.

On the RS-422 PC link, notch frequency is sent as one byte. The INI file stores the frequency as an integer number of Hz. Do not write the PC byte into `EQ0`.

## Analog and digital input keys

These are the `DevaAIC.INI` keys, using the spellings the writer emits.

| Key | Meaning | Values |
|---|---|---|
| `MicLevel` | Mic or line | `On` means mic. Omitted or `Off` means line. Analog sections only. |
| `Mic48V` | 48 V phantom | `On`, or omitted or `Off`. Analog sections only. |
| `Trim` | Trim | dB, written with one decimal. Range -20.0 to 30.0. Omitted when the trim is 0. |
| `Delay` | Input delay | Samples, 0 to 8192. |
| `InputDelayOn` | Delay enable | `On`, or omitted or `Off`. |
| `Hipass` | High-pass frequency | Hz. Written even when the filter is off. |
| `HPFonOff` | High-pass enable | `On` or `Off`. An analog section writes this key only when the filter is on. A digital section always writes `On` or `Off`. |
| `PhaseInvert` | Polarity | Write `PhaseInvert=On` only to invert. See the rules above. |
| `EQ` | EQ block in circuit | `On` or `Off`. |
| `EQ0`, `EQ1` | EQ bands | `type,frequency,Q,gain` |
| `Comp` | Input compressor enable | `On` or `Off`. Analog sections only. |
| `LinkGroup` | Compressor link group | 1 to 4. Omitted when the input is not linked. |
| `ID` | Transmitter id | Integer. Written for every analog and digital section. |
| `Trmode` | Trim mode | Integer. Written when it is not zero. |
| `Zfreq` | ZaxNet frequency | Written when it differs from the default for that input. |
| `Ztrim` | ZaxNet trim | dB. Written when it differs from the default for that input. |
| `FaderLog` | Stored fader position | Float. Written when it is not zero. |

High-pass frequency limits in the DSP code are 30 to 240 Hz. The PC input page uses 40 to 230 Hz. A generated file should use a frequency the recorder's own menu accepts, and the ends of the range should be confirmed on the machine.

Digital inputs have trim, delay, phase, high-pass, EQ, transmitter id, and the ZaxNet fields. They do not have `MicLevel`, `Mic48V`, or `Comp`.

`MicLevel=On` means the input is a mic input. On the RS-422 PC link, the related setting uses 0 for mic and 1 for line, and the firmware inverts that value. Do not copy the PC number into `MicLevel`.

### Input compressor

There is one set of compressor parameters for all analog inputs. Only `[ANALOG INPUT CONTROL 1]` carries the numbers. Every other analog section carries only `Comp=On` or `Comp=Off`.

```
Comp=On,0.010,0.100,4.0,-20.0,0.0
```

The fields are enable, attack, decay, ratio, threshold, and gain.

| Field | Unit in the INI file | Range in the DSP code |
|---|---|---|
| enable | `On` or `Off` | |
| attack | seconds | 0.001 to 0.100 |
| decay | seconds | 0.001 to 0.300 |
| ratio | ratio, one decimal | 1.1 to 20.0 |
| threshold | dB | -30 to -1 |
| gain | dB | 0 to 20 |

`Comp=On,0.010,0.100,4.0,-20.0,0.0` means attack 10 ms, decay 100 ms, ratio 4.0, threshold -20 dB, and gain 0 dB.

On the RS-422 PC link, attack and decay are milliseconds, and ratio 4.0 is sent as 40. Those PC units do not belong in `Comp=`.

The enable is per analog input. The five numbers are shared. Changing the numbers on analog input 1 changes the compressor settings used by every analog input whose compressor is on.

## Receiver modules

`DevaAIC.INI` also contains `[RX CONTROL n]` sections for the receiver modules. The writer emits:

| Key | Meaning |
|---|---|
| `Power` | `On` or `Off` |
| `NRXChans` | Channel count |
| `FreqA`, `FreqB` | Frequencies as stored by the recorder |
| `OutputMode` | Output mode, as an integer |
| `AESmode` | AES mode, as an integer |
| `RXformat` | Format, as an integer |

The integer meanings of `OutputMode`, `AESmode`, and `RXformat` should be checked against the receiver menu on the target firmware before a program writes them. Receiver audio that reaches the mixer is also represented by the digital input sections for RX 1-8, including trim, delay, high-pass, and EQ.

## Disk tracks and output buses

`DevaODBC.INI` contains one `[DISK BUS n]` section per record track, and `[OUTPUT BUS 1]` through `[OUTPUT BUS 8]`.

Disk limiters and output limiters each have one shared set of parameters. Those numbers are written on bus 1. Later buses carry only the enable.

```
[DISK BUS 1]
Limiter=On,0.0010,0.100,4.0,-10.0,0.0

[DISK BUS 2]
Limiter=On
```

The limiter fields use the same order as the input compressor: enable, attack in seconds, decay in seconds, ratio, threshold in dB, and gain in dB. On buses after the first, the writer emits `Limiter=On` only when that bus limiter is on, and it omits `Limiter=Off`.

Output bus keys:

| Key | Meaning |
|---|---|
| `Limiter` | Output limiter enable, and on output 1 the shared limiter parameters |
| `Gain` | Output gain |
| `TAfiveGain` | TA5 output gain |
| `Record` | Written as `Record=Off` when the output is muted while recording |
| `Stop` | Written as `Stop=Off` when the output is muted while stopped |
| `Play` | Written as `Play=Off` when the output is muted during playback |
| `Delay` | Output delay in milliseconds. 0 means off. |

The mute keys are written only for the muted state. A missing `Record`, `Stop`, or `Play` key means that mute is not set. The reader treats a missing mute key as the unmuted default only if the recall path starts from a cleared state. A generator that wants an unmuted output should follow the recorder's own stored file, and should confirm the result on the menus.

## Mix file

`DevaMix.INI` holds fader assigns, headphone presets, the disk mix, and the output mix.

### Disk mix

The writer emits one disk-mix preset:

```
[DISK MIX PRESET 1]
Disk1=a1
Disk2=a2
Disk3=^a1,a2
Disk4=~d1
```

`DiskN=` is the record track. A source with no prefix is post-fader. A `^` prefix means pre-fader. A `~` prefix inverts polarity. The two prefixes can be combined, as in `~^a1`.

A disk track can also take `o1` through `o4`, slate `s`, tone `t`, and talk `s1`.

A track line is omitted when that track has no sources. The reader turns a listed source on. It does not, in the read routine itself, clear every other source first. A generated file should be checked by recalling it and then storing it again, so the file the recorder writes back can be compared with the generated file.

### Output mix, outputs 1-4

```
[OUTPUT MIX PRESET 1]
output1=disk1
output2=a1,a2
output3=^d9
```

Outputs 1-4 use the same `a`, `d`, `^`, and `~` tokens as the disk mix, plus slate, tone, and talk. An output can also take one record track, written as `diskN`, with N starting at 1. The writer emits the key as `output1=`, in lower case.

### Output mix, outputs 5-8

Outputs 5-8 do not use pre-fader, post-fader, or polarity tokens. Their sources are:

| Token | Source |
|---|---|
| `disk1` and the other track tokens | Record track |
| `o1` through `o4` | Outputs 1-4 |
| `R1`, `R2` | Return 1 and Return 2 |
| `S` | Slate |
| `C` | Com |
| `T` | Tone |

Example:

```
output5=disk1,disk2
output6=o1,R1
```

The writer omits an `output5=` through `output8=` line when that output has no sources. Nova1 has fewer outputs than Nova2. A routing display should follow the output count of the machine that wrote the file.

### Headphone presets

```
[HEADPHONE MIX PRESET 1]
name="HP 1"
Enable=On
Left=disk1,disk2
Right=disk1,disk2
```

There are 12 headphone presets, numbered 1 through 12. A preset with no sources is omitted entirely. `name` is at most 6 characters. `Enable` is `On` or `Off`.

Headphone sources are `diskN`, `Return1`, `Return2`, and `Out1` through `Out4`. A `~` prefix inverts that source on that side. An empty side is omitted, so the writer does not emit a line that is only `Left=`.

The reader turns a listed headphone source on. A source that is absent from the line is not listed as on by that line. As with the disk mix, a generated headphone preset should be recalled and stored again before it is trusted.

Changing a headphone source changes what is monitored. It does not change the disk mix, and it does not change what is recorded. Hearing Track 3 means the headphone mix contains `disk3`. Track 3 may itself be a mix of several inputs.

### Fader assigns

```
[FADER ASSIGN PRESET 0]
Fader1=a1
Fader2=d1
FP7_1=t1
```

Bank numbers in the section header start at 0. There are 5 banks, so the headers run from `[FADER ASSIGN PRESET 0]` through `[FADER ASSIGN PRESET 4]`.

`aN` and `dN` assign an input to a fader. `tN` is a trim assign. `zN` is a ZaxNet assign, and N is the audio channel number, not the transmitter id. Empty faders are omitted.

ZaxNet fader assigns written by firmware 4.44 and earlier used a different channel numbering. Current firmware warns when it reads that older style. Files written by current firmware use the numbering in this note.

## Machine state in Deva.INI

`Deva.INI` starts with `[DEVA STATE]`. The keys below are the ones a setup editor is most likely to show. Many of them are written as `Key = value`, with spaces around the equals sign.

| Key | Meaning |
|---|---|
| `DiskMixPreset` | Current disk mix preset. The file uses 1 for the first preset. |
| `OutputMixPreset` | Current output mix preset. The file uses 1 for the first preset. |
| `HeadphoneMixPreset` | Current headphone preset, 1 through 12. |
| `RefLevel` | Reference level in dB. The reader accepts a value greater than -30 and less than or equal to 0. |
| `TestTone` | Tone frequency in Hz. The reader replaces a value below 20 or above 20000 with 1000, and it leaves the tone off. |
| `DefaultHPF` | Default high-pass frequency in Hz. The reader accepts 30 through 240. |
| `HeadphoneAlarm` | Headphone alarm, `On` or `Off`. |
| `MeterType` | Meter type, 0 through 3. |
| `MeterColors` | Meter colour scheme, 0 through 2. |
| `Meter1` and later | Track or meter label, quoted. Up to 20 characters. |
| `OutputLabel1` and later | Output name, quoted. |
| `PreRecordTime` | Pre-record time. The reader accepts 1 through 15. |
| `Reference` | Sample-rate reference: `Internal`, `External`, or `Auto`. |
| `SampleRate` | Sample rate in Hz. The reader accepts 48000 through 96000. |
| `OpMode` | `Normal`, `Chase`, or `AutoLoad`. |
| `TimecodeOut` | `Generator` or `Disk`. |
| `RunMode` | `Free`, `Record`, `Jam`, `TCJam`, `UBJam`, or `TOD`. |
| `FrameRate` | Integer frame-rate code. See the table below. |
| `TimecodeRef` | `XTAL` or `AES`. |
| `IncUserBits` | User-bit increment. Written as `On` or `Off`. The reader also accepts an integer. |
| `USA` | Date mode, `On` or `Off`. |
| `RecordTracks` | Bit mask of armed tracks. Bit 0 is track 1. The value 1 arms only track 1. The value 3 arms tracks 1 and 2. |
| `TimecodeDisplay` | `Generator`, `Disk`, or `StopGen`. |
| `JamDaily` | Daily jam, `On` or `Off`. |
| `Note1` and later | Note text, quoted. Up to 20 notes, 32 characters each. |
| `Fader1` through `Fader4` | Stored fader values. |
| `SoftwareVersion` | Firmware version that wrote the file, quoted, for example `"v5.30"`. |

Frame-rate codes:

| `FrameRate` | Rate |
|---|---|
| 0 | 23.98 |
| 1 | 24 |
| 2 | 25 |
| 3 | 29.97 NDF |
| 4 | 29.97 DF |
| 5 | 30 NDF |
| 6 | 30 DF |

Sample rates accepted by the reader are integers from 48000 through 96000. The rates offered by NovaRemote are 48000, 48048, 88200, and 96000. The file stores the integer the recorder had.

`Deva.INI` also stores a large number of other machine settings. A setup editor that does not mean to change them should preserve keys it does not understand, rather than dropping them. Those keys include:

- Front panel and display: `StartScreen`, `HomePageVariant1` and later, `Brightness`, `MixLEDs`, `ToneButton`, `HoldKeyTime`, `HeadphoneMRT`, `BigSTN`, `DeleteFalse`, `EditCurrent`, `SoundField`, `Contrast`, `SlowDisplaySpeed`, `LEDmirrorBrightness`, `LEDtransportBrightness`, `LEDtrimBrightness`, `ColorBlindMode`, `ShowDisabledTrackMeters`, `UseOldTrackMixPage`.
- Power and audio hardware: `LowBatteryThreshInt`, `LowBatteryThreshExt`, `LowBatteryWarnInt`, `LowBatteryWarnExt`, `AES42powerOn`, `AES42mode`, `AES42_12_powerOn`, `AES42_34_powerOn`, `ADC_12_powerOn`, `ADC_34_powerOn`, `Dynamic48V`, `ExtraInputGain`, `ExtraDigGain`, `ExtraReturnGain`, `FanSpeed`, `FanSpeedRecord`.
- Recording and playback: `CurFolderNum`, `RememberMirrorMode`, `MaxFileSize`, `PreventPunch`, `NeverClipShiftDB`, `ISOattenMask`, `MP3support`, `MP3mix`, `AllowLogging`, `MuteOutputPlayback`, `ReRecStrategy`, `DontIncTakeOnSceneChg`, `MixTrackSeparator`.
- Monitoring: `PFLroutingMode`, `PFLpostFader`, `SinglePFLmode`, `AlwaysListenToReturns`, `HPphaseChange`, `HPextraGain`, `HPbeepGain`, `HPbeepBatteryOn`, `HPbeepDiskOn`, `HPbeepRECSTOP`, `SlateSource`, `IntSlateGain`, `ExtSlateGain`, `SlateHPmonitor`, `SlatePageBeepDelay`, `SlatePageFlipMode`.
- AutoMix: `AmixMode`, `AmixOnThresh`, `AmixOffThresh`, `AmixAttack`, `AmixDecay`, `AmixEnableMask`, `AmixNoiseRedux`, `AmixMaxAtten`, `AmixEnableOutMask`, `AmixEnableTrackMask`, `AmixMeterMode`, `AmixOutTrackModeAdd`.
- IFB and ZaxNet: `Zaxnet`, `ZaxTport`, `IFB_mode`, `IFB_channel`, `IFB_idcode`, `IFB_hpf`, `IFB_group`, `IFB_unit`, `IFB_TCjamMode`, `IFB_voting`, `IFB_TxPower`, `IFB_MIXgain`, `IFB_DelayLineFR`, `IFB_NotchFreq`, `IFB_TCdelay`, `IFB_RxFreq1` and later, `IFB_TxFreq1` and later, `IFB_RxGain`, `IFB_TCsource`, `IFB_TxGain`, `IFB_RemotePwr`, `IFB_AudioSource`, `IFB_EncryptMode`, `IFB_ModuleVer`, `SendErxDelay`, `TxBattInMeter`, `TxGainInMeter`.
- Receiver scan settings stored in `Deva.INI`: `FreqCenter`, `FreqMarker`, `ScanChMin`, `ScanChMax`, `CurrentRX`, `TxFreqEnable`, `RXidcode`, `FreqSpacing192`, `FreqSpacing96`, `FreqSpacing48`, `FreqSpacing32`, `AutoPickBW`.
- Names and colours: `TrackPresets1` and later, `TrackPresetColor1` and later, `ColorOfMeter1` and later.
- Other options: `GPIn1Mode`, `SerialRemote`, `RS422`, `MirrorDrive`, `Location`, `ExtFaderAssign`, `PanMode1` and later, `AutoTrim`, `AutoPan`, `DebugBits`, `TransportShifted`, `PowerRollMode`, `MirFolderFollow`, `PeakHoldMS`, `VfadCycleCount`, `VfadAllowTrim`, `AllowMultiTrim`, `ExtBank`, `FrontBank`, `GUI_MetersCount`, `GUI_MP3Recmode`, `GUI_HomeMetersCount`, `FP8keyF1`, `BootJamDate`, `DSPSpeed`, `FaderMotionMode`, `UseCelcius`, `ButtonHoldTimeMS`, `AllowInvertedXpoints`, `WalkieEnable`, `WalkieVoltsOFF`, `WalkieVoltsON`, `ExtraMenus`, `Allow_ENG`, `Allow_O6`, `Allow_CARD`, `Allow_O2CARD`, `Allow_I4P4`, `Allow_O4R2`, `Allow_D12`, `Bank0Color`, `FkeyHintTime`, `BankKeysMode`, `OutputMuteMode`, `AllowExtKeyboard`, `DisableRxerPowerCycle`, `Has_VHF_IFB`, `VHFchanKHZ`, `VHFmode`, `VHFtxPowerENUM`, `PreventJapanFreqs`, `VHF_AudioSource`, `TrimsCanMute`, `SendFrontFaders`.

Several of those keys are integers whose menu meanings are not listed here. A program should display the stored integer, or look the meaning up on the recorder, rather than inventing a label. `IFB_TxFreq` entries are written only when they differ from the default. `FaderMotionMode` is written only when it is not zero. `UseCelcius` is written only when it is set.

`RecordFileType` is not a reliable way to choose the record format. The reader forces the record file type to the recorder's normal format when that key is read.

## Mirror file

A stored mirror section looks like this:

```
[MIRROR CONFIGURATION 1]
FolderName="FOLDER"
Type=POLYWAV
Resolution=24
SampleRate=48000
Start=1
Tracks=1111111100000000
Quirks=0
Skew=0
Mode=0
Fnum=1
Fname=0

Sreport_Studio="Studio"
Sreport_Production="Production"
Sreport_Director="Director"
Sreport_SoundMixer="Mixer"
Sreport_Tel="Tel"
Sreport_Email="Email"
Sreport_ProductionUnit="Unit"
```

The section number is the mirror drive index used by the firmware. The reader uses that number directly. A program should keep the section number from a file the recorder wrote.

| Key | Meaning |
|---|---|
| `FolderName` | Written for older software. The reader does not apply this key. |
| `Type` | `MONOWAV`, `POLYWAV`, `MP3_32KB`, `MP3_64KB`, or `MP3_128KB`. |
| `Resolution` | Bit depth. |
| `SampleRate` | Written by the recorder. The reader sets the mirror sample-rate conversion to -1 and does not store the written number. |
| `Start` | Start segment. |
| `Tracks` | One character per track, `1` for enabled and `0` for disabled, track 1 first. |
| `Quirks` | Mirror option, integer. |
| `Skew` | Timecode skew, integer. |
| `Mode` | Mirror mode, integer. |
| `Fnum` | Folder number. |
| `Fname` | File-name mode, integer. |

The sound-report strings are `Sreport_Studio`, `Sreport_Production`, `Sreport_Director`, `Sreport_SoundMixer`, `Sreport_Tel`, `Sreport_Email`, and `Sreport_ProductionUnit`.

`RecordTracks` in `Deva.INI` and `Tracks` in `DevaMirror.INI` are different encodings. `RecordTracks` is an integer bit mask. `Tracks` is a string of `0` and `1` characters.

## INI units and RS-422 units

Use this table when a value came from a PC remote, or when a program talks to both the card files and the serial link.

| Setting | INI file | RS-422 PC link |
|---|---|---|
| Input delay | Samples, 0 to 8192, plus `InputDelayOn` | 0.1 ms steps, one byte, so 25.5 ms maximum on that link |
| Output delay | Milliseconds | Not the same field as input delay |
| Input compressor attack and decay | Seconds | Milliseconds |
| Input compressor ratio | Real number, such as `4.0` | Tenths, so `4.0` is sent as 40 |
| Notch frequency | Integer Hz in `EQ0` or `EQ1` | One byte |
| Notch enable | EQ band type 4, with `EQ=On` | A separate enable on the PC link |
| Mic or line | `MicLevel=On` means mic | 0 means mic, 1 means line |
| Mix assignment | Text tokens such as `a1`, `^d9`, `~a2` | Matrix flags: assigned, post-fade, phase invert |
| Headphone source | `disk3`, `Return1`, `Out1` | Headphone menu values for tracks, returns, and outputs |

The public notes for the serial link are in the NovaRemote repository, including `docs/nova-pc-protocol.md` and `docs/nova-rs422-hardware.md`. Those notes describe the PC link. They do not replace this note for the card files.

## Firmware and model differences

- Nova1 and Nova2 do not have the same digital inputs or the same number of outputs. Parse the sections that are present. Do not add digital sections 5 through 8 to a file that does not contain them.
- Outputs 5-8 are the Nova2 outputs that use the simpler output mixer.
- `SoftwareVersion` in `Deva.INI` is the firmware that wrote the file. Use it when a key's meaning is in doubt.
- The INI format and the RS-422 setting list are separate. A setting that a PC remote can change is not always stored under the same name, or in the same unit, in the INI file.
- A card recall in the firmware checked for this note requires the five files named at the start of this note. `DevaEQ.INI` is written by a store. A card recall should not be assumed to reload EQ memories from `DevaEQ.INI`.
- ZaxNet fader assigns from firmware 4.44 and earlier can use the older channel numbering. Current files use the numbering in this note.
- Features added later on the RS-422 link, such as PC transport, output names, and Nova receiver tuning, do not change the basic INI keys for delay, notch, and mix tokens. Output names themselves are stored in `Deva.INI` as `OutputLabel1` and later.

## What a routing view should show carefully

- The disk mix is what is recorded. The headphone mix is what is monitored.
- A headphone source of `disk3` is track 3. Track 3 may itself be a mix of several inputs.
- Pre-fader and post-fader are different sources. `^a1` is not the same connection as `a1`.
- A `~` prefix is a polarity invert on that mix connection. Input `PhaseInvert` is a separate polarity switch on the input itself.
- Outputs 1-4 and outputs 5-8 are not the same mixer.
- Input delay, high-pass, notch, phase, and trim happen on the input, before the mix. A mix line does not show them.
- An ISO track fed by one input is not the same thing as a headphone selection of that track.
- Outputs 1-4 can take a record track with `diskN`. Outputs 5-8 can take record tracks, outputs 1-4, returns, slate, com, and tone.

## Check a generated file on the recorder

1. Store the recorder's current setup to a card, and keep that card unchanged.
2. Put the generated files on a spare card.
3. Recall them with the recorder stopped.
4. Compare input delay, notch, high-pass, routing, headphone sources, and output routing with the menus.
5. Store the recalled setup again, and compare the new files with the generated files.
6. Keys the recorder rewrites, omits, or renumbers are the places the generator still needs to match.

A file that has not been through that check should be treated as unverified, even when every key in this note has been followed.
