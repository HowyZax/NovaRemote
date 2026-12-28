# Changelog

Each version has a part for users and a part for developers. The Nova firmware keeps its own history in the comment at the top of `Source/Version.cpp` in the Nova repo.

## Nova firmware compatibility

| Feature | Nova firmware |
| --- | --- |
| Connect, settings, mixes, analog and return inputs | any version with the Nova Touch option |
| Change AES and RX inputs on Input Config | 5.18 or later |
| Empty `cRequest` resends all settings | 5.24 or later |
| Nova Receivers page | 5.26 or later |
| Change a Nova receiver's frequency from the PC | 5.29 or later |

On firmware older than 5.18, AES and RX inputs show their settings but changes are not sent.

On 5.26 to 5.28, changing a frequency on the Nova Receivers page can crash the Nova ("RUNTIME ERROR ... task=DiskMan", cycle power to restart). The Nova's PC-link task ran out of stack while sending the new frequency to the MRX module. 5.29 fixes it, and NovaRemote 0.94.1 no longer sends frequency changes to 5.26 to 5.28.

## 0.95.0 - Dec 28 2026

### For users

- New look on every page: flat dark panels, cleaner fonts and softer colors. Every button is where it was.
- The page tabs look like tabs, and the page being shown is blue. Buttons light up under the mouse.
- On the mix pages, assigned sources are filled with color and the rest are dark.
- Meters show faint green, yellow and red zones. A disarmed track has one line through it instead of three.
- Setup buttons show their full names, such as Pre Record and ISO Attenuation.
- Pages draw much faster.
- Nothing changed in how NovaRemote works with the Nova.

### For developers

- `wxui/src/theme.h` holds the page colors. `NamedColor` in `geom.h` still holds the text and meter colors.
- `Painter::setFont` keeps its fonts instead of making them again for every frame. Drawing Home at 1280x800 went from about 400 to 500 ms down to about 12 ms in a test renderer.
- `Canvas` tracks the button under the mouse (`Button::hover`). Boxes that cannot be clicked do not light up.
- `protocol`, `serial`, `settings` and `receivers` did not change, except the version in a comment in `protocol.h`.
- Checked with sample data on Windows. The new look was not run against a Nova, and the Mac app was built but not run.

## 0.94.2 - Dec 28 2026

### For users

- NovaRemote can be downloaded ready to run, for Windows and Mac, from the [latest release](https://github.com/HowyZax/NovaRemote/releases/latest). The README has the install steps.
- `NovaRemote.exe` shows Zaxcom, the program name and the version in Explorer under Properties, Details. Windows Defender wrongly flagged the 0.94.1 download as `Trojan:Win32/Bearfoos.A!ml` until its definitions were updated. If that happens, update Windows Security and download again.
- Nothing changed in how NovaRemote works with the Nova.

### For developers

- `wxui/res/NovaRemote.rc` has a `VERSIONINFO` block. Its two version defines must match `kAppVersion` in `app.cpp`.
- The GitHub Mac build runs on `macos-15`, because GitHub no longer supports `macos-14`. No Mac app had been built since Oct 29.
- `docs/ubcmd` describes the ZaxNet commands in the timecode user bits of a Nova and an ERX, with a demo reader.
- The Windows program was built and started, but not run against a Nova. The Mac app was not run.

## 0.94.1 - Dec 10 2026

### For users

- On Nova firmware 5.26 to 5.28, clicking a channel on the Nova Receivers page no longer offers to change its frequency, because that could crash the Nova. It says to update the Nova to 5.29 instead. The page still shows the receivers, and the info line says frequency changes need 5.29.

### For developers

- `kNovaRxTuneFirmware` (529) in `app.cpp`: `editFrequency` shows a message instead of the frequency dialog for a Nova below it, so `cCHANNEL` is never sent to 5.26-5.28. `novaRxInfo` mentions the update on those versions.
- The Nova 5.29 fix is in the Nova repo: `SetRxFreqFromPC` no longer calls `UIRefresh()` from the SCI port task, and the MRX send no longer puts an 8K `ZAXLAN_CMD_STRUCT` on that task's stack.
- Not run against a Nova; checked by building only.

## 0.94.0 - Dec 3 2026

### For users

- New Nova Receivers page for the Nova's own MRX receivers (RX 1-8): frequency, RF level, audio meters, transmitter name and number, battery, and transport. Click a channel to change its frequency. Needs Nova firmware 5.26 or later. On older firmware the page says to update.
- Frequency changes from the PC are ignored in Japan mode.
- The receiver tab for an RX12 or RX8 on the serial port is now called RX8 / RX12. The top bar has both tabs, and so does the Pages menu.
- NovaRemote only asks the Nova for receiver data while the Nova Receivers page is open, so other pages are not slowed down.
- NovaRemote has its own icon: an N made of level meters with a wireless sign, on the program file, the title bar and the taskbar.

### For developers

- Nova 5.26 forwards MRX frames (`cQUICKLEVELS`, `cSUBCH`, `cSOFTVER`, `cRXFORMAT`) to the PC while the PC keeps sending `cMODEBYTES`, and takes `cCHANNEL` with the destination byte as the receiver number. The details are in the "Nova's own receivers" part of `docs/RX12-RX8-protocol.md`.
- `MainFrame` has a second `rx::Receivers` (`novaReceivers_`) and page (`novaRx_`). `Receivers::meterPrefix` keeps their meters apart (`rx.audio.` and `nova.rx.audio.`). `BuildWirelessPage` takes the page title and meter prefix.
- Device detection changed, because a Nova can now send receiver frames. Any non-receiver packet means a Nova. A receiver's `cVersion`, or 1.5 s of receiver frames only, means a receiver. Receiver frames heard before deciding are dropped if it turns out to be a Nova.
- `askNovaForReceivers()` sends `cMODEBYTES` (200 ms meters, 1 s names) once a second while the Nova Receivers page is shown and the Nova reports 5.26 or later.
- Search Serial Ports reports "Nova packets" when a port sends any Nova command, even if it also sends receiver frames.
- The icon is in `wxui/res`: `NovaRemote.png` (1024 px master), `NovaRemote.ico` (16-256 px) through `NovaRemote.rc`, and `NovaRemote.icns` for the macOS bundle (CMake `MACOSX_BUNDLE_ICON_FILE`).

## 0.93.1 - Nov 19 2026

### For users

- New Wireless Receivers page for a Zaxcom RX12 or RX8 connected to the PC instead of a Nova. Each channel shows its frequency, RF level, audio meters, transmitter name and number, battery, and transport (stop, play or record). Click a channel to change its frequency.
- To connect, set an RX12's serial port mode to REMOTE, or an RX8's RS422 MODE to PC_OR_NOVA_(38K_baud). Then pick the port in the Serial menu or use Search Serial Ports. NovaRemote opens the page by itself when a receiver answers.
- The page is a tab on the top bar (Wireless Receivers) and in the Pages menu.
- Not yet: scan, center frequency, single or dual mode, and encryption. The RX16 is not out yet, so its support is a guess.

### For developers

- `receivers.cpp` decodes `cQUICKLEVELS`, `cSUBCH`, `cSOFTVER`, `cRXFORMAT` and the receivers' `cVersion`, and builds the `cCHANNEL` and `cMODEBYTES` payloads. `wireless.cpp` is the page. The protocol is written up in `docs/RX12-RX8-protocol.md`.
- `proto::parse` passes the source byte to its callback. For a receiver it is the receiver number.
- The first packet after a port opens decides between a Nova and a receiver (`rx::IsReceiverPacket`). A receiver gets no Nova handshake, and Nova packets never reach the receiver code.
- An RX8 starts with its reports off, so NovaRemote sends it an rx-format request and mode bytes every second, as `rx8_desktop` does. It does the same for an RX16 or a bare MRX. An RX12 reports without being asked.
- `cCHANNEL` sends -1 for the side that is not changing, because rewriting a frequency retunes that side.
- The decoder and payload builders match `rx8_desktop`'s golden frames and its three captures from a real RX8. The page has not been run against a real receiver yet.
- `Canvas::relayout()` lays the page out again after a page shows or hides controls. `MainFrame::send` takes optional source and destination bytes; Nova traffic still uses 0 for both.

## 0.92.11 - Oct 29 2026

### For users

- AES 1-8 and RX 1-8 can now be changed on the Input Config page: level, 48V, phase, delay, high-pass filter, notch, compressor and trim. Before this, changes to those inputs did nothing or changed the wrong input.
- Needs Nova firmware 5.18 or later. On older firmware those inputs are read-only. Changes made in the first couple of seconds after connecting are not sent, because NovaRemote waits for the Nova to report its firmware version.
- The version in the status line and the About box now always matches the program.

### For developers

- Nova 5.18-5.23 store per-input writes (`ApplySetting` in `Remote_PC.cpp`) without `ConvertPCchanToNova`. Packed inputs 7-22 land in `gChannelConfig` slots 6-21: AES and RX 1-2 hit dummy slots, RX 3-8 hit AES 1-6. Reads and the Nova's own echoes use the packed index and were always right.
- NovaRemote reads the firmware from the version string the Nova sends every 2 s (`<model> v5.23 sn...`) and picks the index for inputs 7-22: 5.24 and later sends the packed index, 5.18-5.23 sends packed + 10 (the `gChannelConfig` slot), older or not yet known sends nothing. The local value is always stored under the packed index. See the Input Config sink in `app.cpp`.
- `SettingStore::encodeNumber` takes an optional `wireIdx`, sent in place of `idx` without changing where the value is stored.
- Nova 5.24 converts those writes itself, so do not add 10 for it. The cutoff of 5.18 is the oldest firmware in the Nova repo history; lower it in `app.cpp` only after checking `ApplySetting` in that build.
- The Nova drops every zero-length packet, so an empty `cInit`, `cRequest`, `cFaders` or `cVersion` from the PC does nothing on 5.23 and older. The full settings dump comes from the first `PC...` version string of a new connection. Nova 5.24 also dumps on an empty `cRequest` from a connected PC, unless a dump is pending or ended less than 2 s ago. NovaRemote still sends one on connect; 5.24 skips it because of the connect dump.

## Earlier versions

Versions up to 0.92.10 were not recorded here. See `git log`.
