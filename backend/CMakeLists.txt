cmake_minimum_required(VERSION 3.16)

project(BudgyBackend LANGUAGES CXX)

add_executable(budgy_backend src/main.cpp)

target_compile_features(budgy_backend PRIVATE cxx_std_17)
