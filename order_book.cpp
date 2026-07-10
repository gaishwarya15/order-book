// order_book.cpp
// A single-threaded limit order book with price-time (FIFO) priority matching.

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <list>
#include <map>
#include <unordered_map>
#include <vector>

using OrderId  = std::uint64_t;
using Price    = std::int64_t;    // price in integer ticks (e.g. cents)
using Quantity = std::uint64_t;

enum class Side { Buy, Sell };

struct Order {
    OrderId  id;
    Side     side;
    Price    price;
    Quantity qty;     // REMAINING quantity
};

struct Trade {
    OrderId  aggressor;   // the incoming order that crossed the spread
    OrderId  resting;     // the passive order that was already in the book
    Price    price;       // execution price = resting order's price
    Quantity qty;
};

class OrderBook {
public:
    // Submit a limit order. Returns any trades it generated immediately.
    std::vector<Trade> addLimit(OrderId id, Side side, Price price, Quantity qty);

    // Cancel a resting order by id. Returns false if it isn't in the book.
    bool cancel(OrderId id);

    void print() const;

private:
    using BidMap = std::map<Price, std::list<Order>, std::greater<Price>>;
    using AskMap = std::map<Price, std::list<Order>, std::less<Price>>;

    BidMap bids_;
    AskMap asks_;

    // Where an order lives, so we can cancel it without searching.
    struct Location {
        Side  side;
        Price price;
        std::list<Order>::iterator it;
    };
    std::unordered_map<OrderId, Location> index_;

    template <class BookToMatch, class PriceOk>
    Quantity match(OrderId incomingId, Quantity qty,
                   BookToMatch& book, std::vector<Trade>& trades, PriceOk priceOk);
};

template <class BookToMatch, class PriceOk>
Quantity OrderBook::match(OrderId incomingId, Quantity qty,
                          BookToMatch& book, std::vector<Trade>& trades,
                          PriceOk priceOk) {
    while (qty > 0 && !book.empty()) {
        auto levelIt = book.begin();          // best price on the opposite side
        Price levelPrice = levelIt->first;
        if (!priceOk(levelPrice)) break;      // best price no longer crosses -> stop

        auto& queue = levelIt->second;        // FIFO list at this price level
        while (qty > 0 && !queue.empty()) {
            Order& resting = queue.front();   // oldest order = time priority
            Quantity fill = std::min(qty, resting.qty);

            trades.push_back(Trade{incomingId, resting.id, levelPrice, fill});
            qty         -= fill;
            resting.qty -= fill;

            if (resting.qty == 0) {           // resting order fully consumed
                index_.erase(resting.id);
                queue.pop_front();
            }
        }
        if (queue.empty())
            book.erase(levelIt);              // remove the now-empty price level
    }
    return qty;                              
}

std::vector<Trade> OrderBook::addLimit(OrderId id, Side side, Price price, Quantity qty) {
    std::vector<Trade> trades;

    if (side == Side::Buy) {
        // A buy crosses asks priced <= our price.
        qty = match(id, qty, asks_, trades, [&](Price ask){ return ask <= price; });
        if (qty > 0) {                        // remainder rests as a passive bid
            auto& q = bids_[price];
            q.push_back(Order{id, side, price, qty});
            index_[id] = Location{side, price, std::prev(q.end())};
        }
    } else {
        // A sell crosses bids priced >= our price.
        qty = match(id, qty, bids_, trades, [&](Price bid){ return bid >= price; });
        if (qty > 0) {                       
            auto& q = asks_[price];
            q.push_back(Order{id, side, price, qty});
            index_[id] = Location{side, price, std::prev(q.end())};
        }
    }
    return trades;
}

bool OrderBook::cancel(OrderId id) {
    auto it = index_.find(id);
    if (it == index_.end()) return false;  

    const Location& loc = it->second;
    if (loc.side == Side::Buy) {
        auto levelIt = bids_.find(loc.price);
        levelIt->second.erase(loc.it);       
        if (levelIt->second.empty()) bids_.erase(levelIt);
    } else {
        auto levelIt = asks_.find(loc.price);
        levelIt->second.erase(loc.it);
        if (levelIt->second.empty()) asks_.erase(levelIt);
    }
    index_.erase(it);
    return true;
}

void OrderBook::print() const {
    std::cout << "----- BOOK -----\n  ASKS (low->high):\n";
    for (auto it = asks_.rbegin(); it != asks_.rend(); ++it) {
        Quantity total = 0;
        for (const auto& o : it->second) total += o.qty;
        std::cout << "    " << it->first << " x " << total << "\n";
    }
    std::cout << "  BIDS (high->low):\n";
    for (const auto& [price, queue] : bids_) {
        Quantity total = 0;
        for (const auto& o : queue) total += o.qty;
        std::cout << "    " << price << " x " << total << "\n";
    }
    std::cout << "----------------\n";
}

static void printTrades(const std::vector<Trade>& trades) {
    for (const auto& t : trades)
        std::cout << "  TRADE: aggressor " << t.aggressor
                  << " vs resting " << t.resting
                  << "  " << t.qty << " @ " << t.price << "\n";
}

int main() {
    OrderBook book;

    std::cout << "Resting two sell orders:\n";
    printTrades(book.addLimit(1, Side::Sell, 100, 10)); 
    printTrades(book.addLimit(2, Side::Sell, 101,  5));  
    book.print();

    std::cout << "\nBuy 4 @ 100 (partially fills resting order 1):\n";
    printTrades(book.addLimit(3, Side::Buy, 100, 4));   
    book.print();

    std::cout << "\nAggressive buy 20 @ 102 (sweeps both levels, remainder rests):\n";
    printTrades(book.addLimit(4, Side::Buy, 102, 20));   
    book.print();

    std::cout << "\nCancel resting buy order 4:\n";
    std::cout << "  cancel(4) -> " << (book.cancel(4) ? "ok" : "not found") << "\n";
    book.print();

    return 0;
}
