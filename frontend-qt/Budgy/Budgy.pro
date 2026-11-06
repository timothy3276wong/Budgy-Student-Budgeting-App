
# Budgy - Qt Frontend
# ELEC 376 Group 4

QT += core gui widgets network

CONFIG += c++17

TARGET = Budgy
TEMPLATE = app

#Main application and shared components
SOURCES += \
    main.cpp \
    budgy.cpp \
    components/AuthCard.cpp \
    components/Header.cpp \
    components/Sidebar.cpp \
    components/Layout.cpp \
    components/ProfileMenu.cpp \
    pages/Login.cpp \
    pages/CreateAccount.cpp \
    pages/Dashboard.cpp \
    pages/Transactions.cpp \
    pages/BudgetGoals.cpp \
    pages/StudentHub.cpp \
    pages/FriendsDebt.cpp \
    pages/BudgetWrapped.cpp

#Header files for the application, components, and pages
HEADERS += \
    budgy.h \
    components/AuthCard.h \
    components/Header.h \
    components/Sidebar.h \
    components/Layout.h \
    components/ProfileMenu.h \
    components/QtIncludes.h \
    pages/Login.h \
    pages/CreateAccount.h \
    pages/Dashboard.h \
    pages/Transactions.h \
    pages/BudgetGoals.h \
    pages/StudentHub.h \
    pages/FriendsDebt.h \
    pages/BudgetWrapped.h 
    

#Existing Qt Designer form
#Currently retained but not used by the code-based UI
FORMS += \
    budgy.ui

#Qt resources (stylesheets and future assets)
RESOURCES += \
    resources.qrc

#Stylesheets
DISTFILES += \
    styles/Global.qss \
    styles/Auth.qss \
    styles/Header.qss \
    styles/Sidebar.qss \
    styles/Layout.qss \
    styles/ProfileMenu.qss \
    styles/Dashboard.qss \
    styles/Transactions.qss \
    styles/BudgetGoals.qss \
    styles/StudentHub.qss \
    styles/FriendsDebt.qss \
    styles/BudgetWrapped.qss

#Default deployment rules
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

SOURCES += network/ApiClient.cpp
HEADERS += network/ApiClient.h
