#include "network/ApiClient.h"
#include <QLabel>

#include "budgy.h"

// Authentication pages
#include "pages/Login.h"
#include "pages/CreateAccount.h"

// Main application pages
#include "pages/Dashboard.h"
#include "pages/Transactions.h"
#include "pages/BudgetGoals.h"
#include "pages/StudentHub.h"
#include "pages/FriendsDebt.h"
#include "pages/BudgetWrapped.h"

// Universal layout
#include "components/Layout.h"

#include <QStackedWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QFile>
#include <QDebug>

// Main Budgy application window
Budgy::Budgy(QWidget *parent): QWidget(parent){
    setWindowTitle("Budgy");
    resize(1100, 750);

    // Main application page container
    pages = new QStackedWidget(this);

    // Authentication pages
    loginPage = new Login(this);
    createAccountPage = new CreateAccount(this);

    pages->addWidget(loginPage);
    pages->addWidget(createAccountPage);

    // One universal layout for all authenticated pages
    appLayout = new Layout(this);

    // Register all application pages
    Dashboard *dashboard = new Dashboard();
    appLayout->addPage("dashboard", "Dashboard", dashboard);

    // Dashboard section headings navigate to their pages
    connect(dashboard, &Dashboard::pageRequested,
            appLayout, &Layout::showPage);

    appLayout->addPage(
        "transactions",
        "Transactions",
        new Transactions()
    );

    appLayout->addPage(
        "budget-goals",
        "Budget & Goals",
        new BudgetGoals()
    );

    auto* studentHub = new StudentHub();
    appLayout->addPage("student-hub","Student Hub",studentHub);
    connect(studentHub,&StudentHub::financesChanged,dashboard,&Dashboard::setStudentFinances);

    appLayout->addPage(
        "friends-debt",
        "Friends & Debts",
        new FriendsDebt()
    );

    appLayout->addPage(
        "budget-wrapped",
        "Budget Wrapped",
        new BudgetWrapped()
    );

    // Default page after login
    appLayout->showPage("dashboard");
    pages->addWidget(appLayout);

    // Login -> Create Account
    connect(loginPage, &Login::createAccountRequested,
            this, [this]() {
        pages->setCurrentWidget(createAccountPage);
    });

    // Create Account -> Login
    connect(createAccountPage, &CreateAccount::loginRequested,
            this, [this]() {
        pages->setCurrentWidget(loginPage);
    });

    // Login -> live transactions (other pages retain team mockups)
    connect(loginPage, &Login::loginSuccessful,
            this, [this]() {
        appLayout->showPage("transactions");
        pages->setCurrentWidget(appLayout);
    });

    // Profile Menu -> Log Out -> Login
    connect(appLayout, &Layout::logoutRequested,
            this, [this]() {
        ApiClient::instance()->logout();
        pages->setCurrentWidget(loginPage);
    });
    connect(ApiClient::instance(), &ApiClient::sessionChanged, this, [this] {
        if(!ApiClient::instance()->authenticated()) pages->setCurrentWidget(loginPage);
    });

    // Main window layout
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    auto* scope=new QLabel("Connected: accounts, Transactions, Dashboard, budgets, Goals, Student Hub and Friends & Debts.",this);
    scope->setWordWrap(true);mainLayout->addWidget(scope);
    mainLayout->addWidget(pages);

    // Load universal stylesheets
    QString stylesheet;

    const QStringList styleFiles = {
        ":/styles/Auth.qss",
        ":/styles/Header.qss",
        ":/styles/ProfileMenu.qss",
        ":/styles/Sidebar.qss",
        ":/styles/Layout.qss",
        ":/styles/Dashboard.qss",
        ":/styles/Transactions.qss",
        ":/styles/BudgetGoals.qss",
        ":/styles/StudentHub.qss",
        ":/styles/FriendsDebt.qss",
        ":/styles/BudgetWrapped.qss"
    };

    for (const QString &path : styleFiles) {
        QFile file(path);

        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            stylesheet += QString::fromUtf8(file.readAll()) + "\n";
        } else {
            qWarning() << "Could not load stylesheet:" << path;
        }
    }

    setStyleSheet(stylesheet);

    // Start on Login
    pages->setCurrentWidget(loginPage);
}
