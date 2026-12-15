# Open Boot UART Power V1

Physically validated on Green, 2026-12-15.

## Build provenance

- Foundation base: a227cbd4b97383253b97a2e40ca183604dd0a5c0
- U-Boot: 5508406582f6f7120dce0c4b3059819a41788db2
- TF-A: 145dd880fed06ed3178dc6e58af4981d9995a7ba
- SOURCE_DATE_EPOCH=1797379200
- AArch64 GCC 16.2.0, Binutils 2.47
- Reuses open-boot-power-candidate-v1/uboot.patch
- Reuses candidate artifacts/bl31.elf
- Only configuration change: CONFIG_BOOTDELAY=3
- Normal Extlinux boot path retained

## UART hardware

Three-pin header beside the display ribbon.
3.3 V TTL, 115200 baud, 8N1, no flow control.

| Board pin | Signal | FTDI wire |
|---|---|---|
| Square pad | GND | Black |
| Middle | TX | Yellow |
| Outer | RX | Orange |

Adapter: FTDI TTL-232R-3V3.
Modified housing: black, yellow, orange, brown, green, red.
Only the first three contacts connect to the board.
Never connect the red 5 V wire.
Disconnect the adapter when the target is powered off.

Arch:
sudo picocom -b 115200 /dev/ttyUSB0

Windows: COM3, verified bidirectional communication.

## Physical validation

- Cold boot and automatic Linux boot: PASS
- Interactive U-Boot interruption: PASS
- RK817 read-only telemetry: PASS
- Charger removal detection: PASS
- Current polarity detection: PASS
- On-screen live diagnostics: PASS
- Return from diagnostic screen: PASS
- Manual Linux boot using run bootcmd: PASS
- Linux display handoff and Wi-Fi: PASS

| Measurement | Connected | Disconnected |
|---|---:|---:|
| Voltage (uV) | 4198250 | 3983140 |
| Raw current ADC | 5060 | -1087 |
| Estimated current (mA) | 870 | -187 |
| Charge state | CC/CV | Off |

Current estimates assume an unverified 10 mOhm shunt.

## Firmware identity

Region: sectors 64-32767, 16744448 bytes.

Uncompressed SHA-256:
97d8c3ba86f14e2f13f4be057d03d120ff6d16efa0d37b275bd713f98ef44d1d

Verified recovery fast-v1 region SHA-256:
f46b9300d873935dfd919da896de4cc548c8d72a0466c32b8db03a842dced063

Deployment read-back passed.
Recovery backup preserved privately outside Git.
Historical candidate region is not a verified fast-v1 recovery image.

## Limitations

Electrical calibration and cell limits remain unverified.
RK817 thermal foldback and battery OVP reported disabled.
Automatic power policy remains INHIBIT.
No diagnostic PMIC writes or automatic power-control actions.
Vendor kernel TF-A compatibility warning remains unresolved.
USB-triggered boot and pressed-button detection remain untested.
Only Green was used. Blue and Purple remain untouched.
