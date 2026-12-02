# DMA Questions

## Question 1

What is the purpose of each of the following variables?

```cpp
const char src[] = "This text was copied by DMA!";
char dst[sizeof(src)] = {0};

int dma_chan;
volatile bool dma_done = false;
```

#### const char src[] = "This text was copied by DMA!";

This is the source data. It is the text that DMA will read from.

#### char dst[sizeof(src)] = {0};

This is the destination buffer. DMA will write the copied text here. sizeof(src) includes the hidden null terminator '\0' at the end of the string. That is why dst is exactly large enough to hold the whole string

#### int dma_chan;

This stores which DMA channel number the program gets from the SDK.

#### volatile bool dma_done = false;

This flag tells the main program when DMA has finished. volatile is important because the value is changed inside an interrupt handler. It tells the compiler: Do not optimize this variable as if it only changes in normal code.

## Question 2

What does DMA stand for?
Direct Memory Access

- “Direct” means the hardware accesses memory directly, without the CPU manually moving every byte.

---

## Question 3

What is the main advantage of DMA compared to CPU-based data transfers?

Normally, if the CPU copies data, it does this:

```cpp
for (int i = 0; i < size; i++) {
    dst[i] = src[i];
}
```

That means the CPU must repeatedly:
Read one byte from src -> Write one byte to dst -> Increment addresses -> Check loop condition -> Repeat until done.
This works, but the CPU is busy the whole time.

DMA means the CPU only says:
Copy this block of data from this address to that address.

Then the DMA hardware performs the copy independently. It's a memory-to-memory DMA transfer.

=> So DMA is like giving a transfer job to a separate hardware unit.

---

## Question 4

How many DMA channels are available on the RP2040?
12 DMA channels, a DMA channel is one independent transfer engine.

---

## Question 5

What are the four main DMA channel registers on the RP2040?

READ_ADDR
WRITE_ADDR
TRANS_COUNT
CTRL_TRIG

---

## Question 6

What is the purpose of the `TRANS_COUNT` register?
TRANS_COUNT how many transfer units the DMA channel should move
\*Not always bytes. It depends on transfer size.

---

## Question 7

What is a DREQ signal and why is it used?
DREQ means Data Request

A DREQ signal is used to pace DMA transfers.
Without pacing, DMA may transfer data as fast as possible.

## \*That is fine for memory-to-memory copying. But for peripherals, this can be dangerous.

## Question 8

What is DMA chaining?
It means one DMA channel automatically starts another DMA channel when it finishes

E.g. Channel 0 finishes -> automatically starts Channel 1
Channel 1 finishes -> automatically starts Channel 2

---

## Question 9

What are DMA aliases and why does the RP2040 provide multiple aliases for each DMA channel?

Aliases are alternate register views of the same DMA channel.
Because another DMA channel can configure or restart a DMA channel by writing to its alias registers.
This helps with advanced patterns like:
automatic reloading
repeating transfers
DMA controlling DMA
chained transfers

---

## Question 10

Describe the general DMA workflow from configuration to completion.

1. Prepare source data.
2. Prepare destination buffer.
3. Claim a DMA channel.
4. Create/get DMA channel configuration.
5. Set transfer size.
6. Set address increment behavior.
7. Optionally set DREQ pacing.
8. Optionally enable interrupt.
9. Configure read address, write address, and transfer count.
10. Start DMA.
11. Wait for completion or interrupt.
12. Check destination data.
