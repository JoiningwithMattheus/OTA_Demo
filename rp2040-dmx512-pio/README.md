# DMX512 PIO Transmitter

This project implements a small DMX512 transmitter for the Raspberry Pi Pico PIO.

## Mental model

DMX512 is a timed digital waveform. The receiver does not care that the Pico is running C code; it only sees one output wire changing between low and high at very specific times.

The PIO program therefore behaves like a tiny waveform machine:

1. Hold the line low for the BREAK.
2. Hold the line high for the Mark After Break.
3. Send each byte like a UART byte: start bit, 8 data bits, 2 stop bits.

## Timing

The state machine clock divider is set to `125.0f`. With a 125 MHz system clock, that gives:

```text
125 MHz / 125 = 1 MHz
1 PIO cycle   = 1 us
```

DMX512 runs at 250 kbaud:

```text
1 / 250000 = 4 us per bit
```

That means every DMX bit must last 4 PIO cycles.

## Frame format

```text
BREAK      MAB       byte 0       byte 1       byte 2 ...
low        high      serial       serial       serial
>88 us     >8 us     11 bits      11 bits      11 bits
```

Each byte is:

```text
start bit   8 data bits, LSB first     2 stop bits
low         bit 0 ... bit 7            high, high
4 us        8 * 4 us                   2 * 4 us
```

So one byte slot is 44 us.

## CPU protocol

Before every frame, push the number of bytes, then push the bytes:

```c
uint8_t frame[] = {
    0x00, // DMX start code
    255,  // channel 1
    128,  // channel 2
    32,   // channel 3
};

dmx_send_frame(pio, sm, frame, sizeof(frame));
```

The first byte is normally the DMX start code. Ordinary lighting data uses start code `0x00`, so channel 1 is the second byte in the array.

## Build

Configure and build with the Pico SDK available through `PICO_SDK_PATH`:

```powershell
cmake -S . -B build
cmake --build build
```

The output file will be generated in `build`.

If CMake reports that `Python3` is missing, install Python and make sure the `python` executable is on your PATH. The Pico SDK uses Python during configuration.

```powershell
cd "E:\Year 2\Q3\Advanced Microcontroller\DMX512"

$PicoRoot = "$env:USERPROFILE\.pico-sdk"
$env:PICO_SDK_PATH = "$PicoRoot\sdk\2.2.0"
$env:Path = "$PicoRoot\toolchain\14_2_Rel1\bin;$PicoRoot\ninja\v1.12.1;$PicoRoot\tools\2.2.0\pioasm;$env:Path"

Test-Path $env:PICO_SDK_PATH
python --version
arm-none-eabi-gcc --version
ninja --version
pioasm --version

```

```powershell
cd "E:\Year 2\Q3\Advanced Microcontroller\DMX512"

$PicoRoot = "$env:USERPROFILE\.pico-sdk"
$Python = "$env:LOCALAPPDATA\Programs\Python\Python313\python.exe"

$env:PICO_SDK_PATH = "$PicoRoot\sdk\2.2.0"
$env:Path = "$env:LOCALAPPDATA\Programs\Python\Python313;$env:LOCALAPPDATA\Programs\Python\Python313\Scripts;$PicoRoot\toolchain\14_2_Rel1\bin;$PicoRoot\ninja\v1.12.1;$PicoRoot\tools\2.2.0\pioasm;$env:Path"

```

# Build
```powershell 
cmake -S . -B build-pico -G Ninja -DPython3_EXECUTABLE="$Python"
cmake --build build-pico

```