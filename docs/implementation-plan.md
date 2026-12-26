# Implementation plan

Each step ends with a check that must pass before the next one starts. The
performance figures are calculated estimates until a step measures them.

## Design

| Item | Choice | Reason |
|---|---|---|
| Codec | IMA ADPCM, 4 bits per sample | Light, and a lost packet costs under 2 ms of sound |
| Sample rate | 32 kHz | 44.1 kHz stereo leaves no airtime for repeats |
| Radio | 2 Mbps, channel 81 (2481 MHz), auto-ACK off | Above the Bluetooth channels, inside the 2400-2483.5 MHz band |
| Loss protection | Each packet sent twice, spaced apart | A broadcast has no resend requests |
| Channels | Left and right on separate addresses | A one-channel speaker ignores the other in hardware |

### Packet, 32 bytes

| Bytes | Field |
|---|---|
| 0-1 | Sequence number, shared by the left and right packets of a pair |
| 2-3 | ADPCM predictor |
| 4 | ADPCM step index |
| 5-31 | 27 bytes of ADPCM, 54 samples (1.69 ms) |

Every packet carries its decoder state, so a speaker recovers straight after a loss.

### Airtime

- Stereo needs 2 x 32000 / 54 = 1185 packets/s, or 2370 with repeats.
- One packet takes about 295 us: 165 us on air plus 130 us radio start-up.
- Total: **about 70%**. Mono takes about 35%.

### nRF24 pins

| nRF24 | Speaker (Black Pill) | Transmitter (ESP32) |
|---|---|---|
| VCC | 3V3 | 3V3 |
| GND | G | GND |
| SCK | A5 | GPIO18 |
| MISO | A6 | GPIO19 |
| MOSI | A7 | GPIO23 |
| CSN | A4 | GPIO25 |
| CE | B0 | GPIO26 |
| IRQ | B1 | GPIO27 |

Power the nRF24 from 3.3 V only, with a 10-100 uF capacitor across VCC and GND
at the module.

### Circuit diagrams

![Transmitter circuit](circuit-transmitter.svg)

![Speaker circuit](circuit-speaker.svg)

## Steps

### 1. Test tone

- [x] I2S output with DMA at 32 kHz
- [x] Tone generator with unit tests
- [ ] Check on hardware

**Done when:** all four modes in [step-1-test-tone.md](step-1-test-tone.md) work
and the tone plays for 10 minutes without clicks.

### 2. Radio loss test

- [ ] nRF24 driver for both boards
- [ ] ESP32 sends numbered packets at the full stereo rate, with repeats
- [ ] Speaker counts lost packets, before and after repeats, and the longest gap
- [ ] Repeat the test with Bluetooth music streaming to the ESP32
- [ ] Record results per room and distance

**Done when:** loss after repeats is below 0.1% over 10 minutes in every room
where a speaker will be used, with Bluetooth active.

**This step decides whether stereo is realistic.** If it fails, try in this order:
move the antennas and improve the power supply, space the repeats further apart,
use mono with more repeats, then use a different radio.

### 3. Stored clip to one speaker

- [ ] Shared ADPCM and packet code in `common/`, with unit tests
- [ ] ESP32 broadcasts a clip stored in flash
- [ ] Speaker buffers about 100 ms, drops repeats and hides lost packets

**Done when:** the clip plays for 30 minutes without audible dropouts.

### 4. Bluetooth input

- [ ] A2DP sink on core 0; its callback only copies audio to a buffer
- [ ] Resample to 32 kHz, encode and send on core 1
- [ ] Adjust the resampling ratio to follow the phone's clock
- [ ] Measure CPU load and repeat the loss test

**Done when:** an hour of phone music plays without dropouts and the buffer level stays steady.

### 5. Several speakers and stereo

- [ ] Left, right or mono mix chosen with KEY and saved
- [ ] Common play delay based on the sequence number
- [ ] Clock drift correction in each speaker

**Done when:** two speakers stay within 1 ms of each other for an hour.

### 6. MP3 comparison (optional)

- [ ] Encode MP3 on the ESP32 and decode it on the STM32
- [ ] Compare sound, airtime, CPU load and behaviour with lost packets

**Done when:** ADPCM or MP3 is chosen from measurements.

### 7. Final hardware

- [ ] Power supply for the amplifier and radio
- [ ] PCB for each unit, with the antenna area kept clear
- [ ] Enclosure

**Done when:** a finished speaker passes the step 2 and step 5 checks again.

## Main risks

| Risk | Found in | Response |
|---|---|---|
| Interference from Bluetooth and Wi-Fi | Steps 2, 4 | Channel 81, ESP32 Wi-Fi off, repeats, antenna distance |
| Range too short at 2 Mbps | Step 2 | Mono at 1 Mbps |
| Clocks drift apart | Step 5 | Small playback corrections |
| Sound delayed by an estimated 0.2-0.4 s | Step 4 | Accepted: made for music, not video |

## Library licences

| Library | Licence | Plan |
|---|---|---|
| STM32 HAL | BSD-3-Clause | In use |
| ESP-IDF | Apache-2.0 | Transmitter |
| nRF24/RF24 | GPL-2.0 | Avoid; write a small driver to keep the project MIT-only |
| Shine (MP3 encoder) | LGPL-2.0 | Only if step 6 needs it |
| Helix (MP3 decoder) | RealNetworks RPSL | Check the terms before using it in step 6 |
