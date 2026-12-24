# Factory Firmware Recovery

Official merged recovery images for the **Waveshare ESP32-C6-Touch-LCD-1.47** (ESP32-C6FH8, 8 MB flash), sourced from [`waveshareteam/ESP32-C6-Touch-LCD-1.47`](https://github.com/waveshareteam/ESP32-C6-Touch-LCD-1.47/tree/main/firmware) (Apache License 2.0).

## Included Images

| File | Description | SHA-256 |
| --- | --- | --- |
| `ESP32-C6-Touch-LCD-1.47_FactoryOnly_20261119.bin` | Updated official factory/demo firmware (2026-11-19) | `0dd9c8c64309aa69d32af8bd5d79c505e4c561f5069aea57e3ee21f40867fb9a` |
| `ESP32-C6-Touch-LCD-1.47_FactoryOnly_20250508.bin` | Original out-of-box factory firmware (2025-05-08) | `349d3902334e8669462780ec9faaadf60becd8829d38cdd09b062092a9125666` |

## Verify Integrity

```bash
cd factory_firmware
shasum -a 256 -c SHA256SUMS.txt
```

## Recover / Restore Device

Both files are merged images written directly at flash offset `0x0`. Replace `/dev/cu.usbmodem101` with your board's serial port if different (e.g. `COMx` on Windows, `/dev/ttyACM0` on Linux).

```bash
# 1. Erase flash completely
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 erase-flash

# 2. Flash the latest factory firmware (2026-11-19)
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 factory_firmware/ESP32-C6-Touch-LCD-1.47_FactoryOnly_20261119.bin
```

To restore the earlier May 2025 out-of-box firmware instead:

```bash
esptool --chip esp32c6 --port /dev/cu.usbmodem101 --baud 921600 \
  write-flash 0x0 factory_firmware/ESP32-C6-Touch-LCD-1.47_FactoryOnly_20250508.bin
```

*(Older `esptool.py` versions use underscores: `erase_flash` / `write_flash`.)*

## Troubleshooting: Board Won't Connect

Force the ESP32-C6 into ROM download mode manually:

1. Hold down the **BOOT** button (GPIO 9).
2. While holding **BOOT**, press and release the **RESET** button.
3. Release **BOOT**.
4. Re-run the `esptool` commands above.
