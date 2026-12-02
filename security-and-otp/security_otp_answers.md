# Security & OTP Memory

**Reference:** Raspberry Pi Pico C/C++ SDK  
https://datasheets.raspberrypi.com/pico/raspberry-pi-pico-c-sdk.pdf

## Assignment Answers

### Step 1: Generate a Private Key in PEM Format

The command needed to generate a private key in PEM format is:

```bash
openssl ecparam -name secp256k1 -genkey -out private.pem
```

This command creates an elliptic-curve private key using the `secp256k1` curve and saves it in a file called `private.pem`.

The private key is important because it is used to sign the program. Later, the matching public key information is written into OTP memory so the chip can check whether a program is trusted.

### Step 2: Update `CMakeLists.txt`

In the given `CMakeLists.txt`, replace this line:

```cmake
cmake_minimum_required(VERSION 3.13)

set(PROJECT trusted_program)

if (NOT DEFINED ENV{PICO_SDK_PATH})
    message("PICO_SDK_PATH not set, looking for alternative paths")
    if (EXISTS $ENV{HOME}/Pico/pico-sdk)
        set(PICO_SDK_PATH $ENV{HOME}/Pico/pico-sdk)
    elseif(EXISTS $ENV{HOME}/pico/pico-sdk)
        set(PICO_SDK_PATH $ENV{HOME}/pico/pico-sdk)
    elseif (EXISTS $ENV{HOME}/pico-sdk)
        set(PICO_SDK_PATH $ENV{HOME}/pico-sdk)
    else()
        message(FATAL_ERROR "PICO_SDK_PATH not set and SDK not found in default locations")
    endif()
    message("PICO_SDK_PATH set to ${PICO_SDK_PATH}")
else()
    set(PICO_SDK_PATH $ENV{PICO_SDK_PATH})
    message("PICO_SDK_PATH found in ENV and set to ${PICO_SDK_PATH}")
endif()

set(PICO_BOARD "pico2_w")
set(ENABLE_WIFI off)

set(PICO_SDK_FETCH_FROM_GIT off)
include(pico_sdk_import.cmake)

project(${PROJECT})

pico_sdk_init()

add_compile_options(-Wall -Wno-format -Wno-unused-function -Wno-maybe-uninitialized)

file(GLOB SOURCES "*.h" "*.c")
add_executable(${PROJECT} ${SOURCES})

target_link_libraries(${PROJECT} pico_stdlib)

 // SIGN THE PROGRAM HERE

pico_add_extra_outputs(${PROJECT})

pico_enable_stdio_usb(${PROJECT} 1)
pico_enable_stdio_uart(${PROJECT} 0)

if (${ENABLE_WIFI} AND PICO_CYW43_SUPPORTED)
    add_compile_definitions(WIFI)
    target_link_libraries(${PROJECT_NAME} pico_cyw43_arch_none)
endif ()
```

with the following commands:

```cmake
pico_set_binary_type(${PROJECT} no_flash)
pico_package_uf2_output(${PROJECT} 0x10000000)
pico_sign_binary(${PROJECT} ${CMAKE_CURRENT_LIST_DIR}/private.pem)
```

So the updated section should look like this:

```cmake
target_link_libraries(${PROJECT} pico_stdlib)

pico_set_binary_type(${PROJECT} no_flash)
pico_package_uf2_output(${PROJECT} 0x10000000)
pico_sign_binary(${PROJECT} ${CMAKE_CURRENT_LIST_DIR}/private.pem)

pico_add_extra_outputs(${PROJECT})
```

Explanation:

- `pico_set_binary_type(${PROJECT} no_flash)` tells the SDK to build a RAM-loaded program instead of a normal flash program.
- `pico_package_uf2_output(${PROJECT} 0x10000000)` packages the output as a UF2 file starting at address `0x10000000`.
- `pico_sign_binary(${PROJECT} ${CMAKE_CURRENT_LIST_DIR}/private.pem)` signs the binary using the private key in the same folder as the `CMakeLists.txt`.

Small correction: CMake comments use `#`, not `//`.

### Step 3: Generated File Extension

After building the project, the SDK generates an OTP JSON file.

Its extension is:

```text
.otp.json
```

For this project, the generated file should be:

```text
trusted_program.otp.json
```

This file contains the OTP configuration needed by the chip to enable secure boot with the signing key.

### Step 4: Load the OTP File

The command used to load the generated OTP file is:

```bash
picotool otp load trusted_program.otp.json
```

If the file is inside the build directory, use:

```bash
picotool otp load build/trusted_program.otp.json
```

Important note: writing to OTP memory is permanent. Once the OTP data is written, you must keep the same `private.pem` file safe, because future trusted programs must be signed with the matching private key.
