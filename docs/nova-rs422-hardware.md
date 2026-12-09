# The Nova RS-422 remote port

What the firmware shows about the Nova's remote port and the Aria/Oasis in front of it.
This covers the logic and protocol side. The absolute electrical ratings (see the end)
are a hardware-schematic question and are not in the firmware; do not design power or
protection from this document alone.

Sources: the Nova firmware (`Source/Hardware.cpp`, `Source/hardware_GPIO.h`,
`Source/Hardware_UART.cpp`) and the Aria firmware (`arria/source/Remote.cpp`,
`Hardware.cpp`, `Hardware_UART.cpp`).

## It is RS-422, not USB

The connector is USB-shaped, but the wires are a differential RS-422 serial pair, not
USB. The Aria cable note (`arria/source/Remote.cpp`, "USB nomad rs422 pinout") maps the
USB-colored wires:

| Wire | Signal |
|---|---|
| White | TX, idle high |
| Green | TX inverted |
| Red | RX |
| Thin black | RX inverted |
| Thick black | Shield |

TX is inverted and RX is not, on both ends (`hardware_GPIO.h`: "RAW-MAIN-UART-RX is not
inverted / RAW-MAIN-UART-TX is inverted"; the Aria sets `INV_TX0 = 1` "for nova port").

## Line format

38400 baud, 8 data bits, odd parity, 1 stop bit (8O1). Set in `UART_Init` on both the
Nova (`RS422MAIN`) and the Aria (`uartNOMAD`).

## Keyboard mode shares the jack

The same connector can be switched to a USB-keyboard port at about 9600 baud, with
+5 V powered onto it (`Source/Hardware.cpp`, `Keyboard5Vmode_Handler`; the
`MAIN_UART_MODE` and `USBPWR` bits). This is mutually exclusive with RS-422 mixer/PC
mode: with an Aria, a surface, or a PC remote on the port, the Nova stays in RS-422
mode. A device on the port should be ready for the possibility that the host switches
the line to keyboard mode and 5 V.

## The Aria/Oasis in front of the Nova

The Aria passes PC traffic through to the Nova and back, at the same 38400 8O1. Its
`EchoCommand` (`arria/source/Remote.cpp`) forwards PC packets to the Nova and Nova
packets back to the PC (after a 3-second settle at power-up). It is a transparent byte
bridge, not an arbiter; the one thing it filters is RX12 quick-levels toward the Nova.
So a bridge that sits where the Aria sits must relay bytes both ways without dropping or
delaying them, and leave the Nova in RS-422 mode.

The Aria also has a real USB port, but that one only reaches its internal keyboard chip
(9600 baud on a software UART); it is not the Nova link.

## Still needed from the hardware team (not in firmware)

These are electrical, and the firmware does not define them. Get them from the schematic
before building bridge hardware:

- Absolute maximum voltage and current on each pin of the RS-422 jack, with the Nova
  powered and powered off.
- The effect of the series resistors and the bias network on the line.
- Exactly which condition switches +5 V onto the connector (keyboard mode), whether it
  can switch while a device is attached, and how much current it can supply.
- The recommended ground reference for a device powered from the same battery as the
  recorder.
