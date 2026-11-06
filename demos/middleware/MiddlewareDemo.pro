QT += core gui widgets network
CONFIG += c++17
TEMPLATE = app
TARGET = BudgyMiddlewareDemo
SOURCES += main.cpp ../../frontend-qt/Budgy/network/ApiClient.cpp
HEADERS += ../../frontend-qt/Budgy/network/ApiClient.h
