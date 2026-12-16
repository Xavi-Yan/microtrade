#pragma once

#include "microtrade/Order.hpp"

#include <cstdint>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace microtrade {

class OrderBook {
public:
    enum class Result {
        Success,
        InvalidSide,
        InvalidPrice,
        InvalidQuantity,
        DuplicateOrderId,
        OrderNotFound,
        ReductionExceedsQuantity,
    };

    OrderBook() = default;
    // The index holds iterators into this book's price levels and queues.
    OrderBook(const OrderBook&) = delete;
    OrderBook& operator=(const OrderBook&) = delete;

    [[nodiscard]] Result add(Order order);
    [[nodiscard]] Result reduce(OrderId id, Quantity quantity);
    [[nodiscard]] Result erase(OrderId id);
    [[nodiscard]] Result replace(OrderId old_id, OrderId new_id, Price price, Quantity quantity,
                                 std::uint64_t sequence);
    [[nodiscard]] std::optional<Price> best_bid() const noexcept;
    [[nodiscard]] std::optional<Price> best_ask() const noexcept;
    [[nodiscard]] std::vector<Order> snapshot() const;

private:
    using PriceLevels = std::map<Price, std::list<Order>>;

    struct OrderPosition {
        PriceLevels::iterator level;
        std::list<Order>::iterator order;
    };

    PriceLevels& levels_for(OrderType side) noexcept;

    PriceLevels bids_;
    PriceLevels asks_;
    std::unordered_map<OrderId, OrderPosition> positions_;
};

}
