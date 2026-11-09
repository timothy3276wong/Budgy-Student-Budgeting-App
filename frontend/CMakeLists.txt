cmake_minimum_required(VERSION 3.16)
project(BudgyQt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)   # generates the code behind Q_OBJECT / signals / slots

find_package(Qt6 REQUIRED COMPONENTS Widgets Network)

add_executable(budgy_qt
    src/main.cpp
    src/budgyapi.h src/budgyapi.cpp
    src/transactionspage.h src/transactionspage.cpp
)

target_link_libraries(budgy_qt PRIVATE Qt6::Widgets Qt6::Network)

# Windows: open as a normal app window, without an extra console window
set_target_properties(budgy_qt PROPERTIES WIN32_EXECUTABLE ON)
