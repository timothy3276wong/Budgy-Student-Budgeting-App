QT += core gui widgets network testlib
CONFIG += c++17 testcase
TARGET = ProfilePageTest
TEMPLATE = app
SOURCES += network/ApiClient.cpp components/ProfileMenu.cpp tests/ProfilePageTest.cpp
HEADERS += network/ApiClient.h components/ProfileMenu.h tests/HttpFixture.h
RESOURCES += resources.qrc
