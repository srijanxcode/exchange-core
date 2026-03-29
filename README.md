# exchange-core

A high-performance limit order book engine modeled after real exchange matching systems (NSE, NASDAQ).

Built from scratch in C++ with a live React dashboard.

![Dashboard](docs/dashboard.png)
## System Architecture

![Architecture](docs/order_book_architecture.svg)

## Architecture
```
┌─────────────────────────────────────┐
│         React Dashboard             │
│  Depth Chart │ Trade Feed │ Orders  │
└──────────────┬──────────────────────┘
               │ WebSocket (JSON)
┌──────────────▼──────────────────────┐
│         Matching Engine (C++)        │
│  Validator → Router → Match → Emit  │
└──────────────┬──────────────────────┘
               │
┌──────────────▼──────────────────────┐
│         Order Book DSA Layer         │
│  Buy Side        │  Sell Side        │
│  Max RB-Tree     │  Min RB-Tree      │
│  (best bid top)  │  (best ask top)   │
│  Each node → FIFO queue of orders   │
└─────────────────────────────────────┘
```

## Features

- Custom Red-Black Tree implementation (no STL map)
- Price-time priority FIFO matching
- Limit and market order support
- O(log n) insert, cancel, match
- WebSocket server streaming live depth + trades
- React dashboard with live price chart, depth ladder, order entry
- 1M order benchmark suite

## Benchmark Results (Apple M-series)

| Metric | Value |
|---|---|
| Throughput | 3.5M orders/sec |
| p50 latency | 167 ns |
| p90 latency | 541 ns |
| p99 latency | 833 ns |
| p99.9 latency | 2083 ns |

p99 under 1 microsecond — production-grade performance.

## Stack

| Layer | Tech |
|---|---|
| Matching engine | C++20 |
| Data structure | Custom Red-Black Tree |
| WebSocket server | Boost.Beast (async) |
| Dashboard | React + TypeScript + Recharts |
| Build system | CMake |

## Complexity

| Operation | Time |
|---|---|
| Insert order | O(log n) |
| Cancel order | O(log n) + O(1) hashmap lookup |
| Match order | O(log n) |
| Best bid/ask | O(log n) |
| Depth snapshot | O(k log n) |

## Build & Run

### Prerequisites
- macOS with Homebrew
- `brew install boost cmake node`

### C++ Engine
```bash
mkdir build && cd build
cmake ..
make
./exchange_core        # start server on ws://localhost:9001
./bench                # run 1M order benchmark
```

### React Dashboard
```bash
cd dashboard
npm install
npm start              # opens localhost:3000
```

## Project Structure
```
exchange-core/
├── src/
│   ├── core/
│   │   ├── order.hpp           # Order struct
│   │   ├── rbtree.hpp          # Red-Black Tree from scratch
│   │   ├── order_book.hpp      # Matching engine + depth
│   │   └── matching_engine.cpp # Atomic IDs, nanosecond timestamps
│   ├── network/
│   │   └── ws_server.hpp       # Boost.Beast WebSocket server
│   └── main.cpp
├── benchmarks/
│   └── bench.cpp               # 1M order latency stress test
├── dashboard/
│   └── src/
│       └── App.tsx             # Live React dashboard
└── CMakeLists.txt
```

## How Matching Works

Each price level in the Red-Black Tree holds a FIFO queue of orders:
```
RBTree Node (price = 101.00)
  └── Queue: [Order#1 qty:200] → [Order#2 qty:150] → [Order#3 qty:50]
                 ↑ matched first (earliest timestamp)
```

- Buy side: Max RB-Tree (best bid = tree maximum)
- Sell side: Min RB-Tree (best ask = tree minimum)
- On match: walk FIFO queue at best price level, fill until exhausted

## Author

Srijan Sharma — ECE Undergraduate, RV College of Engineering