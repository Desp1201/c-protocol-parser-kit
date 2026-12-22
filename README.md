# c-protocol-parser-kit

Production-oriented, **zero-malloc, portable C99** binary protocol parser, byte ring buffer, and CRC-16/CCITT-FALSE starter kit — built for embedded systems (UART / SPI / I2C streams) and verified completely on the host with **Unity** unit tests, **AddressSanitizer / UBSan**, **`cppcheck`**, and **GitHub Actions CI**.

---

## Key Features

- **Zero dynamic allocation (`malloc`-free)**: Caller owns all parser and ring-buffer state (`proto_parser_t`, `ring_buffer_t`), safe for deterministic MCU firmware.
- **Portable strict C99**: Compiles cleanly with `-Wall -Wextra -Wpedantic -Werror -Wshadow -Wconversion -Wstrict-prototypes` on GCC/Clang and `/W4 /WX` on MSVC. Easily drops into Keil, IAR, STM32CubeIDE, or GCC toolchains.
- **Streaming resilience**:
  - Byte-by-byte and arbitrary chunk streaming (UART ISR / DMA friendly)
  - Back-to-back concatenated frames
  - Leading/interleaved line noise and repeated false `0xAA` start-of-frame bytes (`0xAA 0xAA 0x55`)
  - Oversized `LEN` rejection without buffer overflow
  - CRC mismatch rejection with automatic resynchronization and diagnostic counters (`proto_stats_t`)
- **Host-first verification**: Full Unity test suite, zero-dependency Python CLI frame generator/decoder (`tools/frame_tool.py`), Docker reproducible Linux build, and multi-compiler GitHub Actions CI.

---

## Wire Format

```text
+---------+---------+--------+--------+------------------+------------+------------+
|  SOF0   |  SOF1   |  LEN   |  CMD   |     PAYLOAD      |  CRC16_HI  |  CRC16_LO  |
|  0xAA   |  0x55   | 0..240 |  1 B   |   (LEN bytes)    | (Big-End.) | (Big-End.) |
+---------+---------+--------+--------+------------------+------------+------------+
```

- **CRC16**: `CRC-16/CCITT-FALSE` (`poly = 0x1021`, `init = 0xFFFF`, check value for `"123456789"` = `0x29B1`), calculated over `[LEN, CMD, PAYLOAD...]`.
- **Max payload length**: Configurable at compile time via `PROTO_MAX_PAYLOAD_LEN` (default `240` bytes).

---

## Project Layout

```text
c-protocol-parser-kit/
├── include/proto/
│   ├── crc16.h               # Incremental & one-shot CRC-16/CCITT-FALSE
│   ├── ring_buffer.h         # Zero-malloc byte ring buffer
│   └── protocol_parser.h     # Streaming FSM parser & frame encoder
├── src/
│   ├── crc16.c
│   ├── ring_buffer.c
│   └── protocol_parser.c
├── tests/
│   ├── test_crc16.c
│   ├── test_ring_buffer.c
│   └── test_protocol_parser.c
├── tools/
│   └── frame_tool.py         # Zero-dependency Python CLI test vector tool
├── .github/workflows/ci.yml  # Linux GCC/Clang + Sanitizers, Windows MSVC, cppcheck
├── CMakeLists.txt
└── Dockerfile
```

---

## Quick Start (Host Build & Unit Tests)

### Native Build (CMake + GCC / Clang / MSVC)

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

With AddressSanitizer + UndefinedBehaviorSanitizer (Linux GCC/Clang):

```bash
cmake -S . -B build -G Ninja -DPROTO_ENABLE_SANITIZERS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

### Reproducible Docker Build (Linux GCC + Sanitizers + `cppcheck`)

```bash
docker build -t c-protocol-parser-kit .
docker run --rm c-protocol-parser-kit
```

### Python Frame Vector CLI

```bash
# Encode a wire frame
python3 tools/frame_tool.py encode --cmd 0x10 --payload deadbeef

# Decode a hex stream (handles noise & multiple frames)
python3 tools/frame_tool.py decode --hex "AA 55 04 10 DE AD BE EF 12 34"

# Run built-in vector self-tests
python3 tools/frame_tool.py self-test
```

---

## Minimal Integration Example (MCU Pattern)

```c
#include "proto/protocol_parser.h"
#include "proto/ring_buffer.h"

static uint8_t rx_storage[256];
static ring_buffer_t rx_rb;
static proto_parser_t parser;

static void on_valid_frame(const proto_frame_t *frame, void *ctx)
{
    (void)ctx;
    /* Handle frame->cmd, frame->payload[0..frame->len-1] */
}

void app_init(void)
{
    rb_init(&rx_rb, rx_storage, sizeof(rx_storage));
    proto_parser_init(&parser, on_valid_frame, NULL);
}

/* Call from UART RX ISR */
void uart_rx_isr_byte(uint8_t byte)
{
    (void)rb_push(&rx_rb, byte);
}

/* Call periodically from main loop */
void app_poll(void)
{
    (void)proto_parser_feed_rb(&parser, &rx_rb);
}
```

---

## License

MIT
