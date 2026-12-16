cmake_minimum_required(VERSION 4.4)
project(microtrade)

add_library(microtrade_core src/OrderBook.cpp)
target_include_directories(microtrade_core PUBLIC include)
target_compile_features(microtrade_core PUBLIC cxx_std_20)

add_executable(microtrade src/main.cpp)
target_link_libraries(microtrade PRIVATE microtrade_core)

include(CTest)
if(BUILD_TESTING)
    add_executable(order_book_tests tests/OrderBookTests.cpp)
    target_link_libraries(order_book_tests PRIVATE microtrade_core)
    add_test(NAME order_book COMMAND order_book_tests)
endif()
