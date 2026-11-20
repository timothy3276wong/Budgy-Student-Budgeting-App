QT += core gui widgets network testlib
CONFIG += c++17 testcase
TARGET = BudgetWrappedTest
TEMPLATE = app
SOURCES += network/ApiClient.cpp pages/BudgetWrapped.cpp tests/BudgetWrappedTest.cpp
HEADERS += network/ApiClient.h pages/BudgetWrapped.h tests/HttpFixture.h
