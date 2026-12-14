#include "microtrade/OrderBook.hpp"

#include <algorithm>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using microtrade::Order;
using microtrade::OrderBook;
using microtrade::OrderType;
using Result = OrderBook::Result;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void require_snapshot(const OrderBook& book, const std::vector<Order>& expected,
                      const char* message) {
    const auto actual = book.snapshot();
    require(std::ranges::equal(actual, expected, [](const Order& left, const Order& right) {
        return left.type == right.type && left.id == right.id && left.price == right.price &&
               left.quantity == right.quantity && left.sequence == right.sequence;
    }), message);
}

void partial_fill_preserves_fifo() {
    OrderBook book;
    require(book.add({OrderType::Sell, 41, 101, 10, 1}) == Result::Success, "add sell 41");
    require(book.add({OrderType::Sell, 42, 101, 8, 2}) == Result::Success, "add sell 42");

    require(book.reduce(41, 4) == Result::Success, "partially fill sell 41");
    require_snapshot(book, {{OrderType::Sell, 41, 101, 6, 1}, {OrderType::Sell, 42, 101, 8, 2}},
                     "partially filled sell 41 must retain its six shares and queue priority over sell 42");
}

void replacement_joins_back_of_price_level() {
    OrderBook book;
    require(book.add({OrderType::Sell, 41, 101, 10, 1}) == Result::Success, "add sell 41");
    require(book.add({OrderType::Sell, 42, 101, 8, 2}) == Result::Success, "add sell 42");

    require(book.replace(41, 43, 101, 7, 3) == Result::Success, "replace sell 41 at the same price");
    require_snapshot(book, {{OrderType::Sell, 42, 101, 8, 2}, {OrderType::Sell, 43, 101, 7, 3}},
                     "replacement sell 43 must queue behind sell 42");
    require(book.replace(43, 44, 102, 5, 4) == Result::Success, "replace sell 43 at a different price");
    require_snapshot(book, {{OrderType::Sell, 42, 101, 8, 2}, {OrderType::Sell, 44, 102, 5, 4}},
                     "replacement sell 44 must appear only at its new price");
    require(book.add({OrderType::Sell, 41, 101, 1, 5}) == Result::Success,
            "a replacement must release the original order ID");
}

void removing_last_order_prunes_price_level() {
    OrderBook book;
    require(book.add({OrderType::Buy, 1, 99, 5, 1}) == Result::Success, "add bid at 99");
    require(book.add({OrderType::Buy, 2, 100, 7, 2}) == Result::Success, "add first bid at 100");
    require(book.add({OrderType::Buy, 3, 100, 9, 3}) == Result::Success, "add second bid at 100");

    require(book.erase(2) == Result::Success, "delete the first bid at 100");
    require(book.best_bid() == 100, "level 100 must stay while another order rests there");
    require(book.reduce(3, 9) == Result::Success, "fill the last bid at 100");
    require(book.best_bid() == 99, "best bid must fall back to 99 when level 100 is empty");
    require(book.erase(1) == Result::Success, "delete the final bid");
    require(!book.best_bid(), "empty bid side must have no best price");
    require_snapshot(book, {}, "the book must be empty after its final order is removed");
    require(book.add({OrderType::Buy, 2, 100, 1, 4}) == Result::Success, "delete must release the order ID");
    require(book.add({OrderType::Buy, 3, 100, 1, 5}) == Result::Success, "a full fill must release the order ID");
}

void snapshot_follows_price_time_order() {
    OrderBook book;
    require(!book.best_bid() && !book.best_ask(), "an empty book has no best prices");
    require(book.add({OrderType::Sell, 5, 104, 1, 1}) == Result::Success, "add ask at 104");
    require(book.add({OrderType::Buy, 4, 100, 2, 2}) == Result::Success, "add bid at 100");
    require(book.add({OrderType::Buy, 3, 101, 3, 3}) == Result::Success, "add first bid at 101");
    require(book.add({OrderType::Sell, 2, 102, 4, 4}) == Result::Success, "add ask at 102");
    require(book.add({OrderType::Buy, 1, 101, 5, 5}) == Result::Success, "add second bid at 101");

    require(book.best_bid() == 101 && book.best_ask() == 102, "best prices must ignore insertion order");
    require_snapshot(book, {{OrderType::Buy, 3, 101, 3, 3}, {OrderType::Buy, 1, 101, 5, 5},
                            {OrderType::Buy, 4, 100, 2, 2}, {OrderType::Sell, 2, 102, 4, 4},
                            {OrderType::Sell, 5, 104, 1, 1}},
                     "snapshot must list bids descending and asks ascending, with FIFO at each price");
}

void invalid_mutations_leave_book_unchanged() {
    OrderBook book;
    const std::vector<Order> original{{OrderType::Buy, 40, 100, 4, 1}, {OrderType::Sell, 41, 101, 10, 2}};
    require(book.add(original[0]) == Result::Success, "add initial bid");
    require(book.add(original[1]) == Result::Success, "add initial ask");

    const auto require_rejection = [&](Result actual, Result expected, const char* operation) {
        require(actual == expected, operation);
        require_snapshot(book, original, "a rejected mutation must preserve the entire book");
    };
    require_rejection(book.add({static_cast<OrderType>(2), 42, 102, 1, 3}), Result::InvalidSide,
                      "reject unrecognized order side");
    require_rejection(book.add({OrderType::Sell, 42, 0, 1, 3}), Result::InvalidPrice,
                      "reject zero price");
    require_rejection(book.add({OrderType::Sell, 42, 102, -1, 3}), Result::InvalidQuantity,
                      "reject negative quantity");
    require_rejection(book.add({OrderType::Sell, 40, 102, 1, 3}), Result::DuplicateOrderId,
                      "reject duplicate ID across sides");
    require_rejection(book.reduce(41, 0), Result::InvalidQuantity, "reject zero reduction");
    require_rejection(book.reduce(41, 11), Result::ReductionExceedsQuantity, "reject oversized reduction");
    require_rejection(book.reduce(99, 1), Result::OrderNotFound, "reject reduction of a missing order");
    require_rejection(book.erase(99), Result::OrderNotFound, "reject deletion of a missing order");
    require_rejection(book.replace(99, 42, 102, 1, 3), Result::OrderNotFound,
                      "reject replacement of a missing order");
    require_rejection(book.replace(41, 40, 102, 1, 3), Result::DuplicateOrderId,
                      "reject replacing with an active ID");
    require_rejection(book.replace(41, 41, 102, 1, 3), Result::DuplicateOrderId,
                      "reject reusing the original ID in its replacement");
    require_rejection(book.replace(41, 42, -1, 1, 3), Result::InvalidPrice,
                      "reject replacement at a negative price");
    require_rejection(book.replace(41, 42, 102, 0, 3), Result::InvalidQuantity,
                      "reject replacement with zero quantity");
}
}

int main() {
    bool failed = false;
    for (const auto test : {partial_fill_preserves_fifo, replacement_joins_back_of_price_level,
                            removing_last_order_prunes_price_level, snapshot_follows_price_time_order,
                            invalid_mutations_leave_book_unchanged}) {
        try {
            test();
        } catch (const std::exception& error) {
            std::cerr << error.what() << '\n';
            failed = true;
        }
    }
    return failed ? 1 : 0;
}
