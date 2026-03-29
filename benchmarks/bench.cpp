#include "../src/core/order_book.hpp"
#include "../src/core/matching_engine.cpp"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <vector>
#include <numeric>
#include <algorithm>
#include <random>

using namespace std::chrono;

int main() {
    const int WARMUP   = 10'000;
    const int N        = 1'000'000;

    OrderBook book("BENCH");
    book.onTrade = [](const TradeEvent&) {};

    // seed with deep book
    for (int i = 1; i <= 50; i++) {
        book.addOrder(makeOrder(Side::BUY,  OrderType::LIMIT, 100.0 - i * 0.01, 1000, "BENCH"));
        book.addOrder(makeOrder(Side::SELL, OrderType::LIMIT, 100.0 + i * 0.01, 1000, "BENCH"));
    }

    std::mt19937 rng(42);
    std::uniform_real_distribution<double> priceDist(99.5, 100.5);
    std::uniform_int_distribution<int>     qtyDist(1, 100);
    std::uniform_int_distribution<int>     sideDist(0, 1);

    // warmup
    for (int i = 0; i < WARMUP; i++) {
        Side s = sideDist(rng) ? Side::BUY : Side::SELL;
        book.addOrder(makeOrder(s, OrderType::LIMIT,
                      priceDist(rng), qtyDist(rng), "BENCH"));
    }

    // benchmark
    std::vector<double> latencies;
    latencies.reserve(N);

    auto total_start = high_resolution_clock::now();

    for (int i = 0; i < N; i++) {
        Side s = sideDist(rng) ? Side::BUY : Side::SELL;
        double price = priceDist(rng);
        uint64_t qty = qtyDist(rng);

        auto t0 = high_resolution_clock::now();
        book.addOrder(makeOrder(s, OrderType::LIMIT, price, qty, "BENCH"));
        auto t1 = high_resolution_clock::now();

        latencies.push_back(
            duration_cast<nanoseconds>(t1 - t0).count());
    }

    auto total_end = high_resolution_clock::now();
    double total_ms = duration_cast<microseconds>(
        total_end - total_start).count() / 1000.0;

    std::sort(latencies.begin(), latencies.end());

    double mean = std::accumulate(latencies.begin(), latencies.end(), 0.0)
                  / latencies.size();

    auto pct = [&](double p) {
        return latencies[(size_t)(p / 100.0 * latencies.size())];
    };

    std::cout << "\n========== BENCHMARK RESULTS ==========\n";
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Orders:        " << N << "\n";
    std::cout << "Total time:    " << total_ms << " ms\n";
    std::cout << "Throughput:    "
              << (int)(N / (total_ms / 1000.0)) << " orders/sec\n";
    std::cout << "---------------------------------------\n";
    std::cout << "Latency (ns):\n";
    std::cout << "  Mean:        " << (int)mean        << " ns\n";
    std::cout << "  p50:         " << (int)pct(50)     << " ns\n";
    std::cout << "  p90:         " << (int)pct(90)     << " ns\n";
    std::cout << "  p99:         " << (int)pct(99)     << " ns\n";
    std::cout << "  p99.9:       " << (int)pct(99.9)   << " ns\n";
    std::cout << "  Max:         " << (int)latencies.back() << " ns\n";
    std::cout << "=======================================\n";

    return 0;
}