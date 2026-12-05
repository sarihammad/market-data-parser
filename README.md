# Zero-Copy Market Data Parser

C++20 parser for ITCH-style binary market data. It decodes messages in place, hands them off through an MPMC queue, and logs asynchronously. Focused on predictable latency and clean, inspectable code.

## Scope

- ITCH message parsing with packed wire structs (see *Known limitations* for how this differs from the NASDAQ spec)
- Lock-free MPMC queue for handoff
- Async logger with MMAP / O_DIRECT / buffered modes
- System utilities for CPU pinning, scheduling, and memory locking

## Architecture

- `include/itch_parser.hpp`: zero-copy parsing on mapped buffers
- `include/mpmc_queue.hpp`: bounded, cache-line aligned ring with sequence numbers
- `include/async_logger.hpp`: background writer thread and aligned buffers
- `include/system_utils.hpp`: affinity, priority, TSC helpers

## Build

Prereqs: C++20 compiler, CMake 3.20+, Linux for system-level features.

```bash
./build.sh

# Or manually
mkdir -p build && cd build
cmake -DCMAKE_BUILD_TYPE=Release ..
make -j$(nproc)
```

## Test

```bash
cd build
./parser_test
```

## Demo

```bash
cd build
./parser_demo
```

## Benchmark

```bash
cd build
./parser_benchmark
./parser_benchmark 50000000
```

## Benchmarks

`stream_benchmark` builds a contiguous stream of 20M length-prefixed messages (60% Add Order, 40% Order Executed) and parses all of it on one thread. Results:

| Metric | Result |
|---|---|
| Parse cost | **~6 ns/message** |
| Throughput | **~160M messages/s**, ~6 GB/s |

**Setup**
- Hardware: Apple M1, macOS 15.5
- Compiler: Apple clang 17, `-O3 -mcpu=native`
- Reported value: median of 7 runs, each timed over the whole stream
- Per-message work includes the counter read the parser does for its `parse_timestamp_ns` stamp.

To reproduce:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --target stream_benchmark
./build/stream_benchmark

# macOS: the system utilities are Linux-only, so compile the header-only benchmark directly
clang++ -std=c++20 -O3 -mcpu=native -DNDEBUG -Iinclude src/stream_benchmark.cpp -o stream_benchmark
```

On ARM, the x86-only pieces have portable equivalents:
- `rdtsc` becomes a read of the `cntvct_el0` counter.
- `pause` becomes `yield`.

## Usage

```cpp
#include "itch_parser.hpp"
#include "async_logger.hpp"
#include "system_utils.hpp"

using namespace fast_market;

int main() {
    ScopedCPUPin pin(0);

    ITCHParser parser;
    AsyncLogger logger("output.bin", AsyncLogger::WriteMode::MMAP);
    logger.start();

    while (receiving_data) {
        uint8_t* data = get_next_message();
        size_t size = get_message_size();

        if (auto parsed = parser.parse(data, size)) {
            logger.log(*parsed);
            if (parsed->type == MessageType::ADD_ORDER) {
                handle_add_order(parsed->add_order);
            }
        }
    }

    logger.stop();
    return 0;
}
```

## Known limitations

- **The header timestamp is 8 bytes; NASDAQ ITCH 5.0 uses 6.** Every message here is 2 bytes longer than the spec: Add Order is 38 bytes instead of 36, and Order Executed is 33 instead of 31. To parse real NASDAQ files, `ITCHMessageHeader::timestamp` needs to become a 48-bit field.
- **`get_timestamp_ns()` returns raw counter ticks** (TSC on x86, `cntvct_el0` on ARM), not nanoseconds.

## References

- NASDAQ ITCH Specification
- Intel 64 and IA-32 Architectures Optimization Reference Manual
- Linux kernel documentation: CPU isolation
- C++20 standard library reference

## License

MIT. See `LICENSE`.
