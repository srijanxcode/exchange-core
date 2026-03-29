#pragma once
#include <cstdint>
#include <string>

enum class Side { BUY, SELL };

enum class OrderType { LIMIT, MARKET };

struct Order {
    uint64_t    id;         // unique order ID
    Side        side;       // BUY or SELL
    OrderType   type;       // LIMIT or MARKET
    double      price;      // price level (0 for market orders)
    uint64_t    quantity;   // number of shares
    uint64_t    timestamp;  // nanoseconds since epoch
    std::string symbol;     // e.g. "AAPL"

    // remaining qty after partial fills
    uint64_t    remaining;

    Order(uint64_t id, Side side, OrderType type,
          double price, uint64_t qty,
          uint64_t ts, std::string sym)
        : id(id), side(side), type(type),
          price(price), quantity(qty),
          timestamp(ts), symbol(sym),
          remaining(qty) {}
};