# STM32F411 PMW3360 USB HID Mouse

Custom wired mouse firmware built on an STM32F411CEU6 (BlackPill) using a PixArt PMW3360 optical sensor over SPI at 800CPI, a 24-detent TTC rotary encoder, and native 1000 Hz USB Full-Speed HID.

## Demo Video
https://github.com/user-attachments/assets/c36f6d6b-da85-4288-85a6-7a80a26e8948

## Demo Image
![Prototype Wiring](media/prototype.jpg)

## Hardware Wiring

| Component | Signal | BlackPill Pin |
|---|---|---|
| PMW3360 | `VDD` / `VDDIO` | `3V3` |
| PMW3360 | `GND` (x2) | `G` |
| PMW3360 | `SCLK` / `MISO` / `MOSI` | `PA5` / `PA6` / `PA7` |
| PMW3360 | `NCS` / `NRESET` | `PB6` / `PB7` |
| Buttons | Left / Right / Middle | `PB12` / `PB13` / `PB14` (active-low, internal pull-up) |
| TTC Encoder | Common / A / B | `GND` / `PB0` / `PB1` (internal pull-up) |
| Status LED | Onboard LED | `PC13` (active-low) |

## Project Structure
- `Core/Inc/pmw3360.h`, `Core/Src/pmw3360.c` — PMW3360 SPI driver, DWT microsecond delays, SROM loader, and burst motion reader
- `Core/Inc/pmw3360_srom.h` — PixArt SROM firmware binary (4,094 bytes)
- `Core/Src/main.c` — 1 kHz polling loop, button debouncing, quadrature scroll decoding, and USB HID reporting
- `*.ioc` — STM32CubeMX pinout, clock tree, and USB middleware configuration

## Build & Flash
1. Open the project in STM32CubeIDE.
2. Build and flash via SWD (tested using a Nucleo-F446RE as an external ST-LINK over CN4).
3. Plug the BlackPill's USB-C port into a PC; it enumerates as a standard HID-compliant mouse.

## Implementation Notes
- **Prototyping:** Initial SPI bring-up, SROM verification, and input debugging were prototyped on a Nucleo-F446RE over ST-LINK UART (`USART2`) before porting to the BlackPill's native USB-C port.
- **Polling Rate:** `HID_FS_BINTERVAL` is set to `0x01` in STM32CubeMX (`usbd_conf.h`) so code regeneration does not revert the endpoint back to 10 ms (125 Hz).
- **No Dropped Counts:** X/Y deltas accumulate into `int32_t` buffers while the USB HID endpoint is busy, then clamp to `[-127, 127]` and subtract only the transmitted amount per 1 ms frame.

## Credits
- PMW3360 SROM `0x04` firmware array (`pmw3360_srom.h`) sourced from the open-source [SunjunKim/PMW3360](https://github.com/SunjunKim/PMW3360) repository.
