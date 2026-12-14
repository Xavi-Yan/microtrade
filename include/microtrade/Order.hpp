#pragma once

#include <cstdint>

namespace microtrade {
    enum class OrderType : uint8_t {
        Buy,
        Sell
    };

    using OrderId = uint64_t;
    using Price = int64_t;
    using Quantity = int64_t;

    struct Order {
        OrderType type;
        OrderId id;
        Price price;
        Quantity quantity;
        uint64_t sequence;
    };
}