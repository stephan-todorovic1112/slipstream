# Slipstream

## Introduction

The Slipstream project is a volume-aware single-instrument execution engine that consumes a binary market data feed (Quotes / Trades) over stream sockets from two separate clients (Market Data Client for Quotes / Order Entry Client for Trades) and maintains a rolling Volume Weighted Average Price (VWAP) benchmark to determine whether trades beat VWAP. On each Trade a `NewOrder` message is generated and sent to the Order Entry Client with a status of Accepted / Rejected (with exceptions listed in Assumption 8). The following additional factors are considered when determining OrderStatus:

1. Participation Cap - Upper bound for the ratio of total trade_qty over total quote_qty for any given window.
2. Maximum Quantity - The ceiling on any individual trade_qty.
3. Warm-up Window - A full window-ms has passed and at least 10 quotes are used for VWAP calculation at any given point.
4. Band Basis Points - Tolerance for determining if a trade beat VWAP by the band (trade prices must be at least band-bps above / below VWAP for Sell and Buy orders respectively).

A median tick-to-order latency of 23 µs at p50 and 123 µs at p99 was measured across 5 runs on loopback under WSL2 at 60x replay. [Latency](#latency)

### Build and Run

#### Requirements

1. Linux (Ubuntu 26.04 tested)
2. GCC 14+ (15.2 tested)
3. CMake 3.28+ (4.2.3 tested)
4. Internet access on first configure (CLI11 and GoogleTest download)

#### Build and Test

Replace `<new-directory>` with a directory of your choosing.

```bash
cd ~ && git clone https://github.com/stephan-todorovic1112/slipstream.git <new-directory> && cd <new-directory>
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DSLIPSTREAM_SANITIZER=none && cmake --build build -j
ctest --test-dir build
```

#### CLI Arguments

1. Server:
- `--symbol`: {SYNTH1 | SYNTH2 | SYNTH3 | SYNTH4 | SYNTH5}
- `--max-quantity`: whole number above 0
- `--participation-cap`: [0,1], up to 6 decimals
- `--vwap-window-ms`: [1,466032]
- `--band-bps`: 0 to 10,000 up to 2 decimals

2. Clients
- `--speed`: a whole number, default 1 (use the same value for both)

Tip: The window will run on real time, so scale it with speed. For example, 30,000 ms at 1x speed is 500 ms at 60x speed.

#### Run

Three separate terminals, one for each program (Slipstream / MD Client / OE Client). Start Slipstream first then MD / OE back to back as close as possible. All three must be run from cloned directory.

1. Slipstream

```bash
./build/slipstream/slipstream --symbol SYNTH1 --max-quantity 100 --participation-cap 0.15 --vwap-window-ms 500 --band-bps 1 --md-host 127.0.0.1 --md-port 9001 --oe-host 127.0.0.1 --oe-port 9002
```

2. Market Data Client

```bash
./build/md_client/md_client --host 127.0.0.1 --port 9001 --csv_path data/quotes_and_trades.csv --speed 60
```

3. Order Entry Client

```bash
./build/oe_client/oe_client --host 127.0.0.1 --port 9002 --csv_path data/quotes_and_trades.csv --speed 60
```

#### Console and Output

During a run, the console can accept `SessionControl` commands `HALT` / `OPEN` / `CLOSE`.

* `HALT` will stop `NewOrder` messages from being sent.
* `OPEN` will re-open a prior `HALT` and start sending `NewOrder`s.
* `CLOSE` will gracefully shut down all three programs and print the execution report.

Execution Report will be printed to the Slipstream Console at the end of each run when the Market Data Client finishes, for example:

```
=== SLIPSTREAM EXECUTION REPORT ===
symbol              SYNTH1
market qty          1064400
executed qty        92535   (8.69%)
avg fill price      101.2462
session VWAP        101.2484
slippage vs VWAP    0.65 bps (adverse)
participation       7.40% (cap 15.00%)
halted trade count  0
tick-to-order p50   31.7 us
tick-to-order p99   105.2 us
tick-to-order p99.9 206.0 us
latency samples     1058
latency dropped     0
```

Note: Latency may vary run by run (see benchmark medians below)

## Design Overview

### Programs

The three main components to the Slipstream project are two clients and one server. The Market Data (MD) Client, Order Entry (OE) Client, and Slipstream Server. Quotes and Trades are sent from the MD / OE Clients respectively to the Slipstream server over TCP on a relative wall-time schedule. The server receives these messages, processes relevant quotes and trades, and sends `NewOrder`s with an "Accepted / Rejected" status to the OE Client. 

```mermaid
flowchart LR
    MD["MD Client<br/>replays quotes from CSV"]
    OE["OE Client<br/>replays trades from CSV"]
    CON["Console<br/>HALT / OPEN / CLOSE"]

    subgraph SRV["Slipstream Server"]
        NET["Network Thread<br/>sockets, framing, heartbeats"]
        BIZ["Business Thread<br/>rolling VWAP, trade window, decision engine"]
    end

    MD -->|"Quotes (TCP)"| NET
    OE -->|"Trades (TCP)"| NET
    CON -->|"session commands"| NET
    NET -->|"Market Event Queue (SPSC)"| BIZ
    BIZ -->|"Order Queue (SPSC)"| NET
    NET -->|"NewOrder, Heartbeat, SessionControl (TCP)"| OE
```

Each program has similar logic as it pertains to the network layer. The socket file descriptor is wrapped in a RAII `TcpConnection` class with private constructor and public static factory. This class exposes public interfaces for setup, teardown, sending and receiving data on the underlying Socket. 

Furthermore, the Slipstream server and OE Client utilize a `FrameAccumulator` for storing raw bytes, implemented as a Linear Buffer (moves unread bytes to the front after free space is less than a maximum size frame), to `recv()` into. MD Client only sends data.

After `recv()`-ing into the accumulator, the program can call `GetFrame()` in a loop to drain the buffer, decode the message and process it accordingly. All message types can be stored in the accumulator. 

### Market Data Client

Simple single threaded process that reads in the CSV Data rows for Quotes, calculates a relative wall-time offset from the first row and sleeps until the target time is reached before sending. Shuts down cleanly when reaching the end of file.

### Order Entry Client

The order entry client uses two threads, a Sender and Receiver. The sender is responsible for reading in CSV Rows, calculating relative wall-time offset and sending Trades to the Slipstream server (mirroring MD Client). The receiver is responsible for listening for the following messages from the Slipstream server (all printed to the console for simplicity):

1. `NewOrder`s - One for each trade with an "Accepted / Rejected" status (exceptions to this listed in Assumption 8).
2. Heartbeats - Sent by Slipstream with 5s timeouts if no Trades are received
3. `SessionControl` - Sent by Slipstream to inform the client of updates to session state with the following possible values
    - `OPEN` (initial state) - continue sending orders
    - `HALT` - Server will stop sending `NewOrder`s
    - `CLOSE` - Stops the Sender, Receiver continues reading until Slipstream Server closes the connection, ensuring no `NewOrder`s are lost.

### Slipstream Server

At a high level, the Slipstream server also uses two threads, a Network Thread and a Business Thread with the following shared data between them (wrapped in a `ThreadChannels` structure):

1. Market Event / Order Lock-Free Single-Producer Single-Consumer Queues
2. Atomic Flags to indicate whether each thread is still alive

This decision was made to decouple the network communications from the business logic. Both threads can then busy-poll, trading two cores at 100% to minimize latency. 

#### Slipstream - Network Thread

Owns both Order Entry and Market Data sockets and sends OE Client messages for `NewOrder`, HeartBeat, and `SessionControl`. It will busy-`poll()` on all three file descriptors to:

* **Receive Market Data:** `recv()`'s into each connection's `FrameAccumulator`, decodes frames and pushes events with arrival time onto Market Event SPSC Queue
* **Handle Console Inputs:** Reads STDIN into a `LineBuffer`, parses `OPEN` / `HALT` / `CLOSE`, applies the state transition if valid, sends `SessionControl` to OE Client and pushes it onto Market Event Queue to notify Business Thread.
* **Send Orders:** Pops off the Order SPSC Queue, encode / send `NewOrder` to the OE Client, records tick-to-order latency.

#### Slipstream - Business Thread

The Business Thread is the consumer of market events from the SPSC Queue. It owns the Rolling VWAP Window, Trade Window, Accept / Reject Decisions and the L1 Book.

* **Quotes:** Filters by Symbol, updates warm-up gate, L1 Book, `SessionStats`, and inserts into Rolling VWAP Ring Buffer.
* **Trades:** Filters by Symbol, inserts Trades into Trade Window Ring Buffer, Snapshot taken for Participation, Map Aggressor (Buyer / Seller / Unknown) to Side (Buy / Sell) and push `NewOrder` with Accepted status if the following checks pass (otherwise Rejected):
    * Warm up gate is completed
    * Bought below / sold above VWAP by at least `band_bps`
    * Total quantity in Trade Window at or below participation cap
    * Trade Quantity at or below max quantity.
* **`SessionControl`:** Update the engine state, stop `NewOrder`s on `HALT`, trades during a `HALT` are still counted and VWAP / Trade Windows continue updating.

#### Slipstream - End-to-End Trade Path

```mermaid
sequenceDiagram
    participant OE as OE Client
    participant NET as Network Thread
    participant BIZ as Business Thread

    OE->>NET: Trade (TCP)
    Note over NET: poll() returns, latency clock starts
    NET->>NET: recv() and decode frame
    NET->>BIZ: Push to Market Event Queue
    BIZ->>BIZ: Filter symbol, update trade window
    BIZ->>BIZ: Check warm-up, VWAP band,<br/>participation cap, max quantity
    BIZ->>NET: Push NewOrder (A/R) to Order Queue
    NET->>OE: NewOrder (TCP)
    Note over NET: send() returns, latency clock stops
```

## Testing

Extensive unit tests using GoogleTest included, all passing under ASan / UBSan,  to cover critical logic such as:

1. Framing - Split frames, multiple frames at once, and corrupted input
2. Decisions - Every Accept / Reject rule tested including boundary cases
3. Rolling Window - Full Buffers, bursts containing identical timestamps, and expiry boundary.
4. SPSC Queue - A million items across two threads, clean under ThreadSanitizer

Not Covered: Automated end-to-end tests, full sessions were checked by hand.

## Latency

During each session, we collect metrics on tick-to-order and trade-to-order latency. 

* **tick-to-order**  the time in microseconds from the moment `poll()` returns on the Order Entry Client Socket to right after a `NewOrder` message was sent back. 
* **trade-to-order** the time in microseconds from the moment `send()` is called on the Order Entry Client for the Trade to right after a corresponding `NewOrder` with the same `trade_id` is received and decoded.

### Latency Numbers

The following numbers were collected as a median of 5 runs on an Intel i7-12800H Processor run in WSL with loopback at 60x replay speed (no core pinning, Release Build, other apps closed).

| Metric         | Percentile | Median (µs) | Min–Max (µs) |
|:---------------|:----------:|------------:|-------------:|
| Tick-to-order  | p50        |        23.0 |    22.2–25.1 |
|                | p99        |       123.4 |   81.1–135.8 |
|                | p99.9      |       251.4 |  155.2–472.2 |
| Trade-to-order | p50        |        51.2 |    48.7–53.4 |
|                | p99        |       216.0 |  178.8–232.4 |
|                | p99.9      |       332.9 |  260.6–971.4 |


Note: Each run has 1,058 orders, so p99.9 is the second slowest order in each run and should be treated as a rough figure.

I chose to include measurements for trade-to-order because tick-to-order measurements stop when `send()` returns. This means that it is unable to detect how long a message is held by the kernel.

Measuring trade-to-order latency revealed a significant stall, with a p99 of 56.5 ms compared to ~100 µs for tick-to-order. I suspected the cause to be an interaction between Nagle's algorithm buffering small outgoing messages while waiting for prior ACKs and TCP delayed ACKs (which can introduce delays of ~40ms on Linux). Enabling `TCP_NODELAY` flag on the sockets resulted in a significant improvement in p99 trade-to-order latency, dropping from 56.5 ms to 0.22 ms (median over 5 runs, before and after). Running the benchmark at 60x replay speed makes this stall more likely, since trades will arrive ~20 ms apart instead of over a second.

Tick-to-order showed no clear difference and the tail latency (p99 of 123 µs) has not been traced to a root cause. 

### How to Reproduce 

1. Compile with Release build (requires bash 5.1+, `ss` from iproute2)
2. Execute `scripts/benchmark.sh build data/quotes_and_trades.csv`
3. Run takes 5 minutes (at 60x speed) and writes to `results/`
4. tick-to-order is printed at the end and saved in `results/run_N.txt`; trade-to-order is only saved in `results/run_N_oe.txt`

## Assumptions and Decisions

1. VWAP calculation comes from Quotes (not Trade Prints)
2. VWAP is pooled over every quote in the window (not the average of per-quote VWAP) so that larger quotes are weighted more than smaller ones.
3. Server arrival time dictates the window and warm-up gate, not the event time in the CSV (`ts_ns` field). (This causes variation in "Accepted" count from run-to-run).
4. Warm-up is re-checked on every trade. If there are less than 10-Quotes in any given window, this is treated as noise and the trade is rejected. We should not have acted on a thin VWAP
5. Trade's own price is tested against the band, not the best bid/ask since we want to determine whether this specific trade was taken correctly.
6. Participation is measured as the traded_qty over the quoted_qty in the same window and "Rejected" trades are still counted as they already happened. This has the following potential consequence(s):
    - Breach of Participation Cap at any point can cause later rejections.
7. Rejected Trades also contribute to Executed Quantity for the same reason.
8. Exceptions to "Every Trade gets a corresponding 'Accepted' / 'Rejected' `NewOrder`":
    - Trades for any symbol other than `--symbol` are ignored, no `NewOrder` is sent and they do not count toward participation cap.
        - For example, sample data contains 3,095 Trades with 1,058 having symbol `SYNTH1` = 1,058 NewOrders 
    - Unknown Aggressor - When the side (Buyer / Seller) field of a Trade is unknown, we cannot determine whether or not this was taken correctly (a side would have to be invented), therefore no `NewOrder` is generated but it is still counted toward participation cap.
    - Trades during `HALT` - Mimics prevention of stopping order origination in a live system. (Still counted toward participation cap).
    - Invalid Price / Quantity - Trades with Price / Qty outside the valid range (at or below zero, or above the maximum) are dropped and not counted towards participation.

### Key Tradeoffs

#### 1. 64-bit sums with a proven bound

Instead of using a 128-bit integer, which would require compiler extensions or third party library, I chose to impose limits on price, quantity, and window size such that window sums do not overflow a signed 64-bit integer. This is checked with `static_assert` at compile time for the rolling window sums and session totals checked at runtime. The key tradeoff here is that quotes above a Max Price of $10,000 or Max Quantity of 10,000 are dropped (so something like Berkshire Hathaway Class A, trading far above $10,000, would not work). This also imposes limits on the maximum window size for VWAP which is around 7.8 minutes.

#### 2. `std::variant` over base class with virtual functions

For the Market Data types stored in the Market Event SPSC Queue, I chose to use `std::variant` of the message bodies instead of creating an Event base class with virtual functions and subclasses. The benefit of this is that events are quickly copied by value into the Queue with no heap allocations or pointer chasing. With inheritance, the queue would have to store base class pointers, typically resulting in more cache misses, pointer chasing, and deallocating on an entirely different thread. The cost is that each slot must be large enough to accommodate the largest message body and space is wasted on messages with small bodies (for example Session State).

#### 3. Linear Buffer with compaction instead of a Ring Buffer

For the `FrameAccumulator` class, I chose to implement it as a linear buffer with occasional compaction over a ring buffer. This allows every frame to stay contiguous in memory with the cost of an occasional `std::memmove`. This is mitigated by the fact that compaction only happens when there is not enough space left to write the maximum size frame. 

#### 4. Waiting when SPSC Queue is full instead of dropping

I chose to not drop Trades when the queue is full in order to minimize data loss. The network thread will continue retrying to push the Trade it holds onto the Queue while not-yet-decoded frames stay in the `FrameAccumulator`. As new bytes continue to pile up in the kernel's receive buffer (since `recv()` stops being called), eventually TCP will inform the client to stop sending and the clients `send()` will block until the server catches up. The tradeoff here is that we accept a potential delay, where the Network thread will stop reading both sockets and sending orders, over losing Trades. 

### Known Issues

1. Accepted counts will vary from run-to-run since the window runs on server time.
2. Starting clients apart will shift the replay, the effect is larger at higher speeds. For example at 60x a 1 second difference is a full minute of market time.
3. During shutdown, trades still unread in the Order Entry Client socket are discarded without a `NewOrder`. This can be fixed by processing the remaining trades before closing.
4. Clients do not distinguish a server crash from a normal `CLOSE`, both exit with `EXIT_SUCCESS`
5. The L1 Book is updated but no decision uses it (Trade Price is used for band test instead of L1)
6. Both threads could deadlock in theory if both queues fill up, however this behavior was not observed in four 20,000 trade bursts. This can be fixed by allowing the Network Thread to continue sending orders while waiting to push.

## Execution Report

On session close an Execution Report is printed to the console. Less obvious values are calculated as follows:

1. Market Quantity - ⅀ `quote_qty`
    - `quote_qty` = (`bid_qty` + `ask_qty`)
2. Executed Quantity - ⅀ `buy_qty` + ⅀ `sell_qty` ("Accepted" and "Rejected" Trades)
3. Average Fill Price  - (⅀ `buy_notional` + ⅀ `sell_notional`) / `executed_qty` ("Accepted" and "Rejected" Trades)
4. Session VWAP - ⅀ `quote_notional` / `market_qty`
5. `slippage` vs VWAP
    - `excess_notional` = (`buy_notional` - `session_vwap` * `buy_qty`) - (`sell_notional` - `session_vwap` * `sell_qty`)
        - Positive --> Adverse
        - Negative --> Favorable
    - `slippage` = `excess_notional` / (`session_vwap` * `executed_qty`)
6. Participation - Ratio of current window (as of the last valid trade) `traded_qty` over the current window `quoted_qty`
    - Counts Rejected / halted Trades
    - May differ from Executed Quantity (does not count halted / Unknown Aggressor trades over entire session).

| | Participation | Executed Quantity |
| :--- | :--- | :--- |
| **Rejected trades** | counted | counted |
| **Halted and Unknown Aggressor trades** | counted | not counted |
| **Time covered** | the rolling window at the last valid trade | the whole session |