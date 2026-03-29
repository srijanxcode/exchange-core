#include "core/order_book.hpp"
#include "core/matching_engine.cpp"
#include "network/ws_server.hpp"
#include <boost/asio.hpp>
#include <thread>
#include <sstream>
#include <iostream>
#include <iomanip>

namespace asio = boost::asio;

std::string tradeToJson(const TradeEvent& t) {
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(2);
    ss << "{"
       << "\"type\":\"trade\","
       << "\"symbol\":\"" << t.symbol << "\","
       << "\"price\":"    << t.price  << ","
       << "\"quantity\":" << t.quantity << ","
       << "\"buy_id\":"   << t.buy_order_id << ","
       << "\"sell_id\":"  << t.sell_order_id
       << "}";
    return ss.str();
}

std::string depthToJson(OrderBook& book) {
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(2);
    ss << "{\"type\":\"depth\",\"bids\":[";
    bool first = true;
    book.bidLevels([&](double price, uint64_t qty) {
        if (!first) ss << ",";
        ss << "[" << price << "," << qty << "]";
        first = false;
    });
    ss << "],\"asks\":[";
    first = true;
    book.askLevels([&](double price, uint64_t qty) {
        if (!first) ss << ",";
        ss << "[" << price << "," << qty << "]";
        first = false;
    });
    ss << "]}";
    return ss.str();
}

int main() {
    asio::io_context ioc;
    WsServer server(ioc, 9001);

    OrderBook book("AAPL");

    book.onTrade = [&](const TradeEvent& t) {
        std::string msg = tradeToJson(t);
        std::cout << "[TRADE] " << msg << "\n";
        server.broadcast(msg);
        server.broadcast(depthToJson(book));
    };

    // seed the book
    book.addOrder(makeOrder(Side::BUY,  OrderType::LIMIT,  99.00, 100, "AAPL"));
    book.addOrder(makeOrder(Side::BUY,  OrderType::LIMIT,  98.50, 200, "AAPL"));
    book.addOrder(makeOrder(Side::BUY,  OrderType::LIMIT,  97.00, 150, "AAPL"));
    book.addOrder(makeOrder(Side::SELL, OrderType::LIMIT, 101.00, 100, "AAPL"));
    book.addOrder(makeOrder(Side::SELL, OrderType::LIMIT, 102.00, 200, "AAPL"));
    book.addOrder(makeOrder(Side::SELL, OrderType::LIMIT, 103.00, 150, "AAPL"));

    server.onConnect = [&](auto session) {
    session->send(depthToJson(book));
    session->onMessage = [&](const std::string& msg) {
        try {
            // parse: {"side":"BUY","type":"LIMIT","price":101.5,"quantity":50}
            auto get = [&](const std::string& key) -> std::string {
                auto pos = msg.find("\"" + key + "\":");
                if (pos == std::string::npos) return "";
                pos += key.size() + 3;
                auto end = msg.find_first_of(",}", pos);
                std::string val = msg.substr(pos, end - pos);
                if (!val.empty() && val[0] == '"') {
                    val = val.substr(1, val.size() - 2);
                }
                return val;
            };

            Side side = get("side") == "SELL" ? Side::SELL : Side::BUY;
            OrderType type = get("type") == "MARKET" ? OrderType::MARKET : OrderType::LIMIT;
            double price = type == OrderType::MARKET ? 0.0 : std::stod(get("price"));
            uint64_t qty = std::stoull(get("quantity"));

            std::cout << "[ORDER] " << (side == Side::BUY ? "BUY" : "SELL")
                      << " " << qty << " @ " << price << "\n";

            book.addOrder(makeOrder(side, type, price, qty, "AAPL"));
            server.broadcast(depthToJson(book));
        } catch (...) {
            std::cerr << "[ERROR] bad order msg: " << msg << "\n";
        }
    };
};

    // simulate live order flow
    std::thread simulator([&]() {
    uint64_t tick = 0;
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(800));
        tick++;

        // always replenish both sides
        book.addOrder(makeOrder(Side::SELL, OrderType::LIMIT,
                      101.00 + (tick % 4), 50 + tick % 30, "AAPL"));
        book.addOrder(makeOrder(Side::BUY,  OrderType::LIMIT,
                      99.00  - (tick % 4), 50 + tick % 30, "AAPL"));

        // occasional crossing order to generate trades
        if (tick % 3 == 0)
            book.addOrder(makeOrder(Side::BUY, OrderType::LIMIT,
                          102.00 + (tick % 2), 10 + tick % 20, "AAPL"));
        if (tick % 5 == 0)
            book.addOrder(makeOrder(Side::SELL, OrderType::LIMIT,
                          99.00 - (tick % 2), 10 + tick % 20, "AAPL"));

        server.broadcast(depthToJson(book));
    }
});
    simulator.detach();

    std::cout << "WebSocket server running on ws://localhost:9001\n";
    ioc.run();
    return 0;
}