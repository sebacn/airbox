# Step 1: test tone

Checks the speaker board, the I2S connection and the amplifier. No radio is involved.

## Wiring

Disconnect USB before changing any wires.

| MAX98357A | Black Pill | Notes |
|---|---|---|
| Vin | 5V | From USB |
| GND | G | |
| LRC | B12 | I2S word select |
| BCLK | B13 | I2S bit clock |
| DIN | B15 | I2S data |
| GAIN | not connected | 9 dB gain |
| SD | not connected | The board plays (L+R)/2 |

The same connections are on the right side of the
[speaker circuit diagram](circuit-speaker.svg). Leave out the nRF24 for this step.

Connect a 4-8 ohm speaker to the `+` and `-` outputs. **Do not connect either
output to ground**: both are driven, so grounding one shorts the amplifier.

Keep the I2S wires short, about 10 cm or less.

## Build and upload

Needs [PlatformIO](https://platformio.org/). From the `speaker/` folder:

1. Connect the Black Pill with a USB-C data cable.
2. Hold **BOOT0**, tap **NRST**, then release **BOOT0**.
3. Run `pio run -t upload`.
4. Tap **NRST** to start the firmware.

On Windows, the upload needs the WinUSB driver for "STM32 BOOTLOADER"
(install it with Zadig). With an ST-Link, change `upload_protocol` in
`platformio.ini` instead.

## Expected result

The blue LED changes state every half second, and a quiet 440 Hz tone plays.
Each press of **KEY** moves to the next mode:

| Mode | Left | Right | You hear |
|---|---|---|---|
| 1 (start) | 440 Hz | 440 Hz | 440 Hz |
| 2 | 440 Hz | silent | 440 Hz, about half the level |
| 3 | silent | 660 Hz | 660 Hz, about half the level |
| 4 | silent | silent | Nothing |

Hearing both modes 2 and 3 shows that both I2S channels arrive correctly.
The changes should be free of clicks.

## If it does not work

| Symptom | Check |
|---|---|
| LED off | Tap NRST; repeat the upload |
| LED flashes quickly | Clock, I2S or DMA setup failed; open an issue |
| LED normal, no sound | Mode 4 selected; Vin, GND and speaker wires; LRC and BCLK swapped |
| Harsh noise | DIN wire, common ground, wire length |

## Tests without hardware

`pio test -e native` checks the tone generator on your computer. It needs a C compiler.
