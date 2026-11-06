include(Budgy.pro)
QT += testlib
CONFIG += testcase
TARGET = BudgySprintSmoke
SOURCES -= main.cpp
SOURCES += tests/QtSprintSmoke.cpp
