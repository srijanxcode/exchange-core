#include "order_book.hpp"
#include <chrono>
#include <atomic>

static std::atomic<uint64_t> orderCounter{1};

uint64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::high_resolution_clock::now().time_since_epoch()
    ).count();
}

uint64_t nextId() { return orderCounter.fetch_add(1); }

Order makeOrder(Side side, OrderType type,
                double price, uint64_t qty,
                const std::string& sym) {
    return Order(nextId(), side, type, price, qty, now_ns(), sym);
}