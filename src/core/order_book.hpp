#pragma once
#include "order.hpp"
#include "rbtree.hpp"
#include <list>
#include <unordered_map>
#include <vector>
#include <functional>
#include <iostream>
#include <iomanip>

using OrderQueue = std::list<Order>;

struct TradeEvent {
    uint64_t    buy_order_id;
    uint64_t    sell_order_id;
    double      price;
    uint64_t    quantity;
    std::string symbol;
};

struct DescCmp {
    bool operator()(const double& a, const double& b) const {
        return a > b;
    }
};

class OrderBook {
public:
    std::string symbol;
    std::function<void(const TradeEvent&)> onTrade;

    explicit OrderBook(const std::string& sym) : symbol(sym) {}

    void addOrder(Order order) {
        if (order.type == OrderType::MARKET) {
            matchMarket(order);
            return;
        }
        if (order.side == Side::BUY) {
            matchLimitBuy(order);
        } else {
            matchLimitSell(order);
        }
    }

    void cancelOrder(uint64_t id) {
        auto it = orderIndex.find(id);
        if (it == orderIndex.end()) return;
        auto& [price, side, listIt] = it->second;
        if (side == Side::BUY) {
            auto node = bids.find(price);
            if (node) {
                node->value.erase(listIt);
                if (node->value.empty()) bids.remove(price);
            }
        } else {
            auto node = asks.find(price);
            if (node) {
                node->value.erase(listIt);
                if (node->value.empty()) asks.remove(price);
            }
        }
        orderIndex.erase(it);
    }

    void bidLevels(std::function<void(double, uint64_t)> fn) {
        bids.inorder([&](auto* node) {
            uint64_t total = 0;
            for (auto& o : node->value) total += o.remaining;
            fn(node->key, total);
        });
    }

    void askLevels(std::function<void(double, uint64_t)> fn) {
        asks.inorder([&](auto* node) {
            uint64_t total = 0;
            for (auto& o : node->value) total += o.remaining;
            fn(node->key, total);
        });
    }

    void printBook(int depth = 5) const {
        std::cout << "\n===== Order Book: " << symbol << " =====\n";
        std::vector<std::pair<double,uint64_t>> askLvls, bidLvls;

        const_cast<RBTree<double,OrderQueue>&>(asks).inorder(
            [&](auto* node) {
                uint64_t total = 0;
                for (auto& o : node->value) total += o.remaining;
                askLvls.push_back({node->key, total});
            });
        for (int i = std::min((int)askLvls.size()-1, depth-1); i >= 0; i--)
            std::cout << std::setw(10) << askLvls[i].second
                      << " @ " << std::fixed << std::setprecision(2)
                      << askLvls[i].first << "\n";

        std::cout << "----------\n";

        const_cast<RBTree<double,OrderQueue,DescCmp>&>(bids).inorder(
            [&](auto* node) {
                uint64_t total = 0;
                for (auto& o : node->value) total += o.remaining;
                bidLvls.push_back({node->key, total});
            });
        for (int i = 0; i < std::min((int)bidLvls.size(), depth); i++)
            std::cout << std::fixed << std::setprecision(2)
                      << bidLvls[i].first << " @ "
                      << std::setw(10) << bidLvls[i].second << "\n";
        std::cout << "=========================\n";
    }

private:
    RBTree<double, OrderQueue, DescCmp> bids;
    RBTree<double, OrderQueue>          asks;

    struct IndexEntry {
        double               price;
        Side                 side;
        OrderQueue::iterator listIt;
    };
    std::unordered_map<uint64_t, IndexEntry> orderIndex;

    void emitTrade(uint64_t bid_id, uint64_t ask_id,
                   double price, uint64_t qty) {
        if (onTrade) onTrade({bid_id, ask_id, price, qty, symbol});
    }

    void matchLimitBuy(Order& incoming) {
        while (incoming.remaining > 0 && !asks.empty()) {
            auto* best = asks.minimum();
            if (!best || incoming.price < best->key) break;
            auto& queue = best->value;
            while (incoming.remaining > 0 && !queue.empty()) {
                Order& passive = queue.front();
                uint64_t fill = std::min(incoming.remaining, passive.remaining);
                incoming.remaining -= fill;
                passive.remaining  -= fill;
                emitTrade(incoming.id, passive.id, best->key, fill);
                if (passive.remaining == 0) {
                    orderIndex.erase(passive.id);
                    queue.pop_front();
                }
            }
            if (queue.empty()) asks.remove(best->key);
        }
        if (incoming.remaining > 0)
            addToBook(incoming, bids, Side::BUY);
    }

    void matchLimitSell(Order& incoming) {
        while (incoming.remaining > 0 && !bids.empty()) {
            auto* best = bids.maximum();
            if (!best || incoming.price > best->key) break;
            auto& queue = best->value;
            while (incoming.remaining > 0 && !queue.empty()) {
                Order& passive = queue.front();
                uint64_t fill = std::min(incoming.remaining, passive.remaining);
                incoming.remaining -= fill;
                passive.remaining  -= fill;
                emitTrade(passive.id, incoming.id, best->key, fill);
                if (passive.remaining == 0) {
                    orderIndex.erase(passive.id);
                    queue.pop_front();
                }
            }
            if (queue.empty()) bids.remove(best->key);
        }
        if (incoming.remaining > 0)
            addToBook(incoming, asks, Side::SELL);
    }

    void matchMarket(Order& order) {
        if (order.side == Side::BUY) {
            while (order.remaining > 0 && !asks.empty()) {
                auto* best = asks.minimum();
                if (!best) break;
                auto& queue = best->value;
                while (order.remaining > 0 && !queue.empty()) {
                    Order& passive = queue.front();
                    uint64_t fill = std::min(order.remaining, passive.remaining);
                    order.remaining    -= fill;
                    passive.remaining  -= fill;
                    emitTrade(order.id, passive.id, best->key, fill);
                    if (passive.remaining == 0) {
                        orderIndex.erase(passive.id);
                        queue.pop_front();
                    }
                }
                if (queue.empty()) asks.remove(best->key);
            }
        } else {
            while (order.remaining > 0 && !bids.empty()) {
                auto* best = bids.maximum();
                if (!best) break;
                auto& queue = best->value;
                while (order.remaining > 0 && !queue.empty()) {
                    Order& passive = queue.front();
                    uint64_t fill = std::min(order.remaining, passive.remaining);
                    order.remaining    -= fill;
                    passive.remaining  -= fill;
                    emitTrade(passive.id, order.id, best->key, fill);
                    if (passive.remaining == 0) {
                        orderIndex.erase(passive.id);
                        queue.pop_front();
                    }
                }
                if (queue.empty()) bids.remove(best->key);
            }
        }
    }

    template<typename Tree>
    void addToBook(Order& order, Tree& tree, Side side) {
        auto* node = tree.find(order.price);
        if (!node) {
            tree.insert(order.price, OrderQueue{});
            node = tree.find(order.price);
        }
        node->value.push_back(order);
        auto listIt = std::prev(node->value.end());
        orderIndex[order.id] = {order.price, side, listIt};
    }
};