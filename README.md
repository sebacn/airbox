# airbox

Wireless multi-speaker audio. A phone plays to an ESP32 over Bluetooth, and the
ESP32 broadcasts the sound over nRF24L01+ to any number of speakers.

```
Phone --Bluetooth A2DP (SBC)--> ESP32 --nRF24 broadcast (ADPCM)--> speaker (left)
                                                              |--> speaker (right)
                                                              `--> speaker (mono mix)
```

## Hardware

| Unit | Parts |
|---|---|
| Transmitter (one) | Original ESP32 (e.g. WROOM-32), nRF24L01+ |
| Speaker (each) | WeAct Black Pill V3.0 (STM32F411CEU6), nRF24L01+, MAX98357A, 4-8 ohm speaker |

The ESP32-S3, C3 and C6 have no Bluetooth Classic, so they cannot receive A2DP audio.

## Planned audio link

- 32 kHz stereo IMA ADPCM, left and right in alternating packets
- nRF24 at 2 Mbps on channel 81 (2481 MHz), no acknowledgements, each packet sent twice

These are design targets. They have not been measured on hardware yet.

## Roadmap

Details and checks: [docs/implementation-plan.md](docs/implementation-plan.md). To begin: [docs/step-1-test-tone.md](docs/step-1-test-tone.md).

1. STM32 + MAX98357A: test tone over I2S
2. ESP32 to STM32 over nRF24: packet loss test at real distances
3. Broadcast a stored ADPCM clip to one speaker
4. Bluetooth input on the ESP32
5. Second speaker, stereo, sync and drift correction
6. Try MP3 and compare
7. Power supply, PCB and enclosure

## Layout

Folders are added as each step needs them.

| Folder | Contents |
|---|---|
| `docs/` | Wiring and packet format |
| `common/` | Shared ADPCM and packet code |
| `transmitter/` | ESP32 firmware |
| `speaker/` | STM32F411 firmware |

## License

[MIT](LICENSE)
