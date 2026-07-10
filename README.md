# Limit Order Book

A simple single-threaded limit order book implemented in C++ using **price-time (FIFO) priority**.

The order book supports:

- Buy and sell limit orders
- Price-time FIFO priority
- Partial and complete order fills
- Multiple price levels
- Order cancellation by ID
- Trade generation
- Aggregated order book display

## How It Works

Buy orders are matched against the lowest available sell prices.
Sell orders are matched against the highest available buy prices.

At the same price level, orders are processed in FIFO order, meaning the oldest order is matched first.

Trades execute at the **resting** order's price (so an aggressor can receive price improvement — e.g. a buy at 102 that fills against a resting ask at 100 trades at 100).

Any unfilled quantity from an incoming order is added to the order book as a resting order.

## Data Structures

The implementation uses:

- `std::map` for sorted bid and ask price levels
- `std::list` for FIFO order queues at each price
- `std::unordered_map` for fast order lookup and cancellation
- `std::vector` for returning generated trades

Bids are stored from highest to lowest price.
Asks are stored from lowest to highest price.

Each order's location (side, price, and list iterator) is cached in the lookup map so cancellation is done without searching the book.

## Building

```sh
g++ -std=c++17 -O2 -o order_book order_book.cpp
./order_book
```

Requires a C++17 compiler.

## API

### Add a Limit Order

```cpp
std::vector<Trade> addLimit(OrderId id, Side side, Price price, Quantity qty);
```

Submits a limit order and immediately attempts to match it against the opposite side of the book. Returns a vector of any `Trade`s generated. Any quantity left unmatched rests in the book as a passive order.

```cpp
book.addLimit(orderId, side, price, quantity);
```

### Cancel an Order

```cpp
bool cancel(OrderId id);
```

Removes a resting order by ID. Returns `false` if the ID is not in the book (e.g. already fully filled or never rested), `true` otherwise.

```cpp
if (book.cancel(orderId)) { /* removed */ }
```

### Print the Book

```cpp
void print() const;
```

Prints the aggregated quantity at each price level, asks first (shown from high to low, so the best ask sits nearest the spread) then bids (high to low).

## Types

- `OrderId` — `std::uint64_t`
- `Price` — `std::int64_t`, expressed in integer ticks (e.g. cents) to avoid floating-point issues
- `Quantity` — `std::uint64_t`
- `Side` — `enum class { Buy, Sell }`

A `Trade` records the aggressor order ID, the resting order ID, the execution price, and the filled quantity.

## Example

```cpp
OrderBook book;

book.addLimit(1, Side::Sell, 100, 10);  
book.addLimit(2, Side::Sell, 101,  5); 

book.addLimit(3, Side::Buy,  100,  4);  
book.addLimit(4, Side::Buy,  102, 20);  

book.cancel(4);                         
```

## Limitations

- Single-threaded.
- Limit orders only — no market, IOC, FOK, or stop orders.
- Orders can be cancelled but not modified in place (cancel and re-add instead).
- No self-trade prevention or per-account ownership.
- Prices must be supplied as integer ticks.
