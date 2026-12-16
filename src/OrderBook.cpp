#include "microtrade/OrderBook.hpp"

namespace microtrade {

OrderBook::PriceLevels& OrderBook::levels_for(OrderType side) noexcept {
    return side == OrderType::Buy ? bids_ : asks_;
}

OrderBook::Result OrderBook::add(Order order) {
    if (order.type != OrderType::Buy && order.type != OrderType::Sell) {
        return Result::InvalidSide;
    }
    if (order.price <= 0) {
        return Result::InvalidPrice;
    }
    if (order.quantity <= 0) {
        return Result::InvalidQuantity;
    }
    if (positions_.contains(order.id)) {
        return Result::DuplicateOrderId;
    }

    // Stage the queue node until the level and index entry both exist.
    std::list<Order> pending{order};
    auto& levels = levels_for(order.type);
    auto [level, created] = levels.try_emplace(order.price);
    try {
        positions_.emplace(order.id, OrderPosition{level, pending.begin()});
    } catch (...) {
        if (created) {
            levels.erase(level);
        }
        throw;
    }
    level->second.splice(level->second.end(), pending);
    return Result::Success;
}

OrderBook::Result OrderBook::reduce(OrderId id, Quantity quantity) {
    if (quantity <= 0) {
        return Result::InvalidQuantity;
    }
    const auto position = positions_.find(id);
    if (position == positions_.end()) {
        return Result::OrderNotFound;
    }

    auto& order = *position->second.order;
    if (quantity > order.quantity) {
        return Result::ReductionExceedsQuantity;
    }
    if (quantity == order.quantity) {
        return erase(id);
    }
    order.quantity -= quantity;
    return Result::Success;
}

OrderBook::Result OrderBook::erase(OrderId id) {
    const auto position = positions_.find(id);
    if (position == positions_.end()) {
        return Result::OrderNotFound;
    }

    const auto [level, order] = position->second;
    auto& levels = levels_for(order->type);
    positions_.erase(position);
    level->second.erase(order);
    if (level->second.empty()) {
        levels.erase(level);
    }
    return Result::Success;
}

OrderBook::Result OrderBook::replace(OrderId old_id, OrderId new_id, Price price, Quantity quantity,
                                     std::uint64_t sequence) {
    const auto position = positions_.find(old_id);
    if (position == positions_.end()) {
        return Result::OrderNotFound;
    }

    const auto side = position->second.order->type;
    const auto result = add({side, new_id, price, quantity, sequence});
    if (result != Result::Success) {
        return result;
    }
    return erase(old_id);
}

std::optional<Price> OrderBook::best_bid() const noexcept {
    if (bids_.empty()) {
        return std::nullopt;
    }
    return bids_.rbegin()->first;
}

std::optional<Price> OrderBook::best_ask() const noexcept {
    if (asks_.empty()) {
        return std::nullopt;
    }
    return asks_.begin()->first;
}

std::vector<Order> OrderBook::snapshot() const {
    std::vector<Order> orders;
    orders.reserve(positions_.size());
    for (auto level = bids_.rbegin(); level != bids_.rend(); ++level) {
        orders.insert(orders.end(), level->second.begin(), level->second.end());
    }
    for (const auto& level : asks_) {
        orders.insert(orders.end(), level.second.begin(), level.second.end());
    }
    return orders;
}

}
