# Multicore Assignment Answers

Q1. What cores do the RP2040 and RP2350 have?

Pico W / RP2040: two identical Arm Cortex-M0+ cores.

Pico 2 / RP2350: two processor sockets can be configured as two Arm Cortex-M33 cores or two Hazard3 RISC-V cores. The unused processor type is held in reset, so an RP2350 program uses two selected cores, not four running cores.

Q2. What statements regarding the cores in the RP2040 are correct? (MC)

Answer: B, D, E

- `B`: the two RP2040 CPU cores are identical Cortex-M0+ cores.
- `D`: they can execute independently.
- `E`: after startup, core 1 is kept waiting/sleeping by the boot process until software launches it.

Q3. What do the cores on the RP2040 share? (MC)

Answer: A, D, E

- `A`: SRAM.
- `D`: the clock system.
- `E`: the bus fabric.

Q4. Describe how the two RP2040 cores communicate.

They can communicate by shared memory or by the inter-core FIFOs in the SIO block.

With shared memory, both cores read and write the same variable or buffer in SRAM. The code must protect shared updates when timing matters.

With the FIFO method, one core writes 32-bit words to its outgoing FIFO and the other core reads those words from its incoming FIFO. The receiving core can poll the FIFO status or use the FIFO interrupt.

Q5. How does shared memory operate, and what risks are involved?

Both cores can address the same SRAM locations, so a global variable or buffer can be visible to both cores. Physically, RP2040 SRAM is split into banks for bandwidth, but software can normally treat it as one memory region.

The risk is that a multi-step update is not automatically protected. For example, `counter = counter + 1` requires a read, a calculation, and a write. If both cores do that at the wrong time, one update can be lost or one core can see partly updated data. This is a race condition. Use a spinlock, an atomic operation, a carefully designed message queue, or FIFO communication where needed.

Q6. What is the main difference between multicore on RP2350 and RP2040?

RP2040 always provides two Arm Cortex-M0+ cores. RP2350 has selectable processor architecture: the two active cores can be Arm Cortex-M33 cores or Hazard3 RISC-V cores. RP2350 also adds newer multicore-related hardware features, such as doorbells and secure/non-secure SIO handling.

Q7. What happens when two cores want to access the same SRAM?

Answer: B

The access is arbitrated. If two bus masters target the same SRAM bank at the same time, one access must wait, so contention can add delay.

Q8. How do hardware spinlocks work?

A hardware spinlock is a tiny hardware lock used for short critical sections.

1. A core reads a spinlock address to try to claim it.
2. If the lock was free, the read succeeds and returns a non-zero value.
3. If the lock was already claimed, the read returns zero and the core must retry or do other work.
4. The lock owner releases it by writing to the spinlock address.

Only the code that owns the lock should enter the protected shared-resource section.

Q9. How is access to shared SRAM physically organized in RP2040?

RP2040 has 264 kB of SRAM physically split into six banks: four 64 kB banks and two 4 kB banks. The first 256 kB region is word-striped across the four larger banks, which helps consecutive accesses spread across banks. Each bank has its own arbiter, so different bus masters can access different banks in parallel.

Q10. What is the role of the bus fabric in multicore, and why is it important?

The bus fabric routes address and data transfers from bus masters such as core 0, core 1, and DMA to memories and peripherals. It matters because both cores need access to shared flash, SRAM, and peripherals. It allows parallel transfers to different targets and arbitrates conflicts when several masters request the same target.

Q11. What hardware mechanism ensures that two cores do not corrupt shared resources simultaneously?

Answer: B. Hardware spinlocks.

Bus arbitration prevents two transfers from using the same target at the same instant, but it does not protect a whole software critical section such as read-modify-write of a shared variable.

Q12. What is the role of the SIO block in multicore operation?

SIO means Single-cycle I/O. In RP2040 multicore work, it provides fast shared/core-local functions used by the processors, especially:

- inter-core FIFOs for messages,
- hardware spinlocks for synchronization,
- fast GPIO access,
- the core ID register.

The FIFO and spinlocks are the SIO parts most directly used for communication and synchronization between cores.

Q13. What causes a race condition?

Answer: B.

A race condition occurs when program behavior depends on the timing or order of access to shared data or a shared resource.

Q14. How do the two RP2040 cores communicate? Describe the process.

For FIFO communication:

1. The sending core waits until its outgoing FIFO can accept a word.
2. The sender writes a 32-bit value.
3. The SIO FIFO stores the value for the other core.
4. The receiving core polls for valid data or receives a FIFO IRQ.
5. The receiver reads the word from its incoming FIFO and processes it.

Shared SRAM can also be used for communication, but then the program must define ownership and synchronization of the shared data.

Q15. Give a task that benefits from multicore processing.

One example is:
- core 0 receives user commands over USB or UART,
- core 1 runs a time-sensitive sensor-processing or control loop.

This can keep slower I/O and printing from delaying a control task.

Q16. Are both cores active from the start in RP2040?

At reset both processors begin the boot sequence, but core 1 is put into a waiting/sleep state by the boot process. In a normal Pico SDK program, `main()` starts on core 0 and core 1 does not run the application entry function until software launches it, for example with `multicore_launch_core1(...)`.

Q17. What happens when writing to a full FIFO buffer on RP2350?

At hardware level, the full FIFO does not accept the new value. The FIFO contents and fill level stay unchanged, and the write-on-full sticky error flag is raised. That means software has failed to deliver that new word by that write attempt.

The Pico SDK blocking FIFO push function avoids that by waiting until space is available before it writes.

Q18. What happens when both cores try to acquire a spinlock at the same time in RP2350?

If both active cores try to claim the same hardware spinlock on the same clock cycle, core 0 succeeds. The other core sees the lock as already claimed and must try again later.

## Part 2 - Example Code Changed To Use Strings

#Original example behavior

The original program read one character from USB serial on core 0:

```c
raw_value = stdio_getchar_timeout_us(timeout);
multicore_fifo_push_blocking(raw_value);
```

Core 1 received one FIFO value and printed it with `%c`, so the visible message was one character at a time.

#New behavior

The changed program now treats one line of serial input as one string:

1. Core 0 collects typed characters into a C buffer.
2. Pressing Enter terminates the buffer with `'\0'`.
3. Core 0 sends every byte of that null-terminated string through the multicore FIFO.
4. Core 1 receives the bytes in its FIFO interrupt handler.
5. Core 1 rebuilds the bytes into its own C string buffer.
6. When core 1 receives `'\0'`, it prints the complete string with `%s`.

Example terminal flow:

```text
Type:  hello pico
Core 0 prints: Send: hello pico
Core 1 prints: Received: hello pico
```

### Why the string is sent byte-by-byte

A C string is an array of characters ending in `'\0'`. The inter-core FIFO does not copy an entire array in one operation; it carries 32-bit FIFO words. This version sends one string byte per FIFO word and uses the `'\0'` terminator to mark the end of the string.

This is simple and avoids passing a pointer to a shared text buffer that core 0 might overwrite before core 1 has finished reading it. It still uses the FIFO correctly, and it demonstrates how a stream of FIFO values can represent a higher-level message.

### Other code fixes made

- GPIO pins are initialized before core 1 is launched. That avoids core 1 blinking `LED2` before its GPIO setup is complete.
- Core 0 no longer sleeps for two seconds around each input check. Instead, it polls serial input frequently and toggles `LED1` on a timer. That makes line input usable.
- Both sender and receiver buffers are limited by `MESSAGE_MAX_LENGTH`. Long input is sent in chunks when the sender buffer fills.
- The receive print format changed from `%c` to `%s` because core 1 now prints a whole reconstructed string.

### How to test on a working Pico W

1. Build and flash the program.
2. Open the USB serial monitor.
3. Type a line and press Enter.
4. Check that the sender prints `Send: ...` and core 1 prints `Received: ...`.
5. Check that the two external LEDs on GPIO 15 and GPIO 14 still blink at different speeds.

### Verification without the broken Pico W

The code was configured and compiled locally for `pico_w` with the Pico SDK on 22 May 2026:

```powershell
cmake -S . -B build-ninja -G Ninja ...
cmake --build build-ninja
```

The build completed and generated the firmware target from `main.c`. That verifies compilation and SDK API usage. A real board is still needed to verify USB serial behavior, the FIFO IRQ at runtime, and the two external LEDs.

## Official References Checked

- Raspberry Pi RP2040 Datasheet: bus fabric, SIO, FIFOs, spinlocks, interrupts, and SRAM banking sections.
- Raspberry Pi RP2350 Datasheet: selectable cores, inter-processor FIFOs, doorbells, and spinlock behavior sections.
- Raspberry Pi Pico SDK multicore and hardware API documentation.
