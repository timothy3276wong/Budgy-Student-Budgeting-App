cmake_minimum_required(VERSION 3.16)
project(BudgyBackend LANGUAGES CXX)
# vcpkg on the team's machines, system SQLite for local development.
find_package(unofficial-sqlite3 CONFIG QUIET)
if(TARGET unofficial::sqlite3::sqlite3)
    set(BUDGY_SQLITE_TARGET unofficial::sqlite3::sqlite3)
else()
    find_package(SQLite3 REQUIRED)
    if(TARGET SQLite3::SQLite3)
        set(BUDGY_SQLITE_TARGET SQLite3::SQLite3)
    else()
        set(BUDGY_SQLITE_TARGET SQLite::SQLite3)
    endif()
endif()
add_library(budgy_sqlite
    src/database/SqliteConnection.cpp
    src/database/Transaction.cpp
    src/database/TransactionRepository.cpp)
target_include_directories(budgy_sqlite PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(budgy_sqlite PUBLIC cxx_std_17)
target_link_libraries(budgy_sqlite PRIVATE ${BUDGY_SQLITE_TARGET})
# Adapted teammate modules; all request handlers still share one authenticated service.
add_library(budgy_team_repositories src/Database.cpp src/TransactionRepository.cpp src/CategoryRepository.cpp)
target_include_directories(budgy_team_repositories PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(budgy_team_repositories PUBLIC cxx_std_17)
target_link_libraries(budgy_team_repositories PUBLIC budgy_sqlite ${BUDGY_SQLITE_TARGET})
add_library(budgy_goal_rules src/Goals.cpp)
target_include_directories(budgy_goal_rules PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(budgy_goal_rules PUBLIC cxx_std_17)
add_executable(budgy_db_init src/database/InitializeDatabase.cpp)
target_compile_features(budgy_db_init PRIVATE cxx_std_17)
target_link_libraries(budgy_db_init PRIVATE ${BUDGY_SQLITE_TARGET})
add_executable(budgy_repository_demo examples/RepositoryDemo.cpp)
target_link_libraries(budgy_repository_demo PRIVATE budgy_sqlite)
include(CTest)
if(BUILD_TESTING)
    foreach(test_name transaction_validation transaction_repository sqlite_connection)
        add_executable(${test_name}_test tests/${test_name}_test.cpp)
        target_link_libraries(${test_name}_test PRIVATE budgy_sqlite ${BUDGY_SQLITE_TARGET})
        target_compile_definitions(${test_name}_test PRIVATE
            BUDGY_SQL_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/sql")
        add_test(NAME ${test_name} COMMAND ${test_name}_test)
    endforeach()
    add_executable(team_repository_test tests/team_repository_test.cpp)
    target_link_libraries(team_repository_test PRIVATE budgy_team_repositories)
    target_compile_definitions(team_repository_test PRIVATE BUDGY_SQL_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/sql")
    add_test(NAME team_repository COMMAND team_repository_test)
    add_executable(budgy_tests tests/RepositoryTests.cpp)
    target_link_libraries(budgy_tests PRIVATE budgy_team_repositories)
    target_compile_definitions(budgy_tests PRIVATE BUDGY_SQL_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/sql")
    add_test(NAME repository_tests COMMAND budgy_tests)
    add_executable(goal_rules_test tests/goal_rules_test.cpp)
    target_link_libraries(goal_rules_test PRIVATE budgy_goal_rules)
    add_test(NAME goal_rules COMMAND goal_rules_test)
    add_test(NAME database_deployment COMMAND ${CMAKE_COMMAND}
        -DINITIALIZER=$<TARGET_FILE:budgy_db_init>
        -DDEMO=$<TARGET_FILE:budgy_repository_demo>
        -DSQL_DIRECTORY=${CMAKE_CURRENT_SOURCE_DIR}/sql
        -DTEST_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/deployment-tests
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/database_deployment_test.cmake)
endif()

# Enable the authenticated service; Qt teammates can use the shared deployment.
option(BUDGY_BUILD_MANAGEMENT "Build authenticated Crow management service" OFF)
if(BUDGY_BUILD_MANAGEMENT)
    find_package(Crow CONFIG REQUIRED)
    find_package(OpenSSL REQUIRED)
    add_executable(budgy_management server/ManagementServer.cpp)
    target_compile_definitions(budgy_management PRIVATE CROW_DISABLE_STATIC_DIR)
    target_link_libraries(budgy_management PRIVATE budgy_sqlite budgy_team_repositories budgy_goal_rules Crow::Crow OpenSSL::Crypto ${BUDGY_SQLITE_TARGET})
    add_executable(budgy_backend src/main.cpp)
    target_compile_definitions(budgy_backend PRIVATE CROW_DISABLE_STATIC_DIR)
    target_link_libraries(budgy_backend PRIVATE budgy_sqlite budgy_team_repositories budgy_goal_rules Crow::Crow OpenSSL::Crypto ${BUDGY_SQLITE_TARGET})
    if(BUILD_TESTING)
        find_package(Python3 COMPONENTS Interpreter REQUIRED)
        add_test(NAME management_http COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/management_http_test.py
            $<TARGET_FILE:budgy_management> $<TARGET_FILE:budgy_db_init>
            ${CMAKE_CURRENT_SOURCE_DIR})
    endif()
endif()
