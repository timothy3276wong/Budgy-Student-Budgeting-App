cmake_minimum_required(VERSION 3.20)
project(BudgyBackend LANGUAGES CXX)

find_package(Crow CONFIG REQUIRED)
find_package(unofficial-sqlite3 CONFIG REQUIRED)

add_executable(budgy_backend src/main.cpp)
target_compile_features(budgy_backend PRIVATE cxx_std_17)
target_link_libraries(budgy_backend PRIVATE Crow::Crow unofficial::sqlite3::sqlite3)