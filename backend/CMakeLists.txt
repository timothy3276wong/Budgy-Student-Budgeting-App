cmake_minimum_required(VERSION 3.20)
project(BudgyBackend LANGUAGES CXX)

find_package(Crow CONFIG REQUIRED)
find_package(unofficial-sqlite3 CONFIG REQUIRED)

# Everything except main(), so the server and the tests build the same code
add_library(budgy_core
    src/Database.cpp
    src/CategoryRepository.cpp
    src/TransactionRepository.cpp
    src/CategoryRoutes.cpp
    src/TransactionRoutes.cpp
)
target_include_directories(budgy_core PUBLIC include)
target_compile_features(budgy_core PUBLIC cxx_std_17)
target_link_libraries(budgy_core PUBLIC Crow::Crow unofficial::sqlite3::sqlite3)

# The server
add_executable(budgy_backend src/main.cpp)
target_link_libraries(budgy_backend PRIVATE budgy_core)

# Tests: run with `ctest --test-dir backend/build -C Debug`
enable_testing()
add_executable(budgy_tests tests/RepositoryTests.cpp)
target_link_libraries(budgy_tests PRIVATE budgy_core)
add_test(NAME repository_tests COMMAND budgy_tests)
