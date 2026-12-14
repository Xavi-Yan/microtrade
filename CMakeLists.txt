cmake_minimum_required(VERSION 4.4)
project(microtrade)

set(CMAKE_CXX_STANDARD 20)

add_executable(microtrade src/main.cpp
        src/OrderBook.cpp
        include/microtrade/OrderBook.hpp
        include/microtrade/Order.hpp)
