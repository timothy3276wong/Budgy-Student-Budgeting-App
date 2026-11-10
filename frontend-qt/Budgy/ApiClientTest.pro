QT += core network testlib
QT -= gui
CONFIG += c++17 testcase console
TEMPLATE = app
TARGET = ApiClientTest
SOURCES += network/ApiClient.cpp tests/ApiClientTest.cpp
HEADERS += network/ApiClient.h
