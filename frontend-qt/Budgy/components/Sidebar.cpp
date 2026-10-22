
#include "Sidebar.h"

#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>

// Creates the universal sidebar
Sidebar::Sidebar(QWidget *parent)
    : QFrame(parent)
{
    setObjectName("sidebar");
    setFixedWidth(250);

    QVBoxLayout *sidebarLayout = new QVBoxLayout(this);
    sidebarLayout->setContentsMargins(0, 0, 0, 0);
    sidebarLayout->setSpacing(0);

    // Budgy branding area
    QFrame *titleArea = new QFrame(this);
    titleArea->setObjectName("sidebarTitle");
    titleArea->setFixedHeight(120);

    QVBoxLayout *titleLayout = new QVBoxLayout(titleArea);
    titleLayout->setContentsMargins(36, 0, 20, 0);
    titleLayout->setSpacing(4);
    titleLayout->setAlignment(Qt::AlignVCenter);

    QLabel *title = new QLabel("Budgy", titleArea);
    title->setObjectName("sidebarBrand");

    QLabel *subtitle = new QLabel("Budgeting for Students", titleArea);
    subtitle->setObjectName("sidebarSubtitle");

    titleLayout->addWidget(title);
    titleLayout->addWidget(subtitle);

    sidebarLayout->addWidget(titleArea);

    // Navigation container
    QWidget *navContainer = new QWidget(this);
    navContainer->setObjectName("sidebarNav");

    QVBoxLayout *navLayout = new QVBoxLayout(navContainer);
    navLayout->setContentsMargins(20, 28, 20, 0);
    navLayout->setSpacing(12);

    // Navigation tabs
    addNavButton("Dashboard", "dashboard", navLayout);
    addNavButton("Transactions", "transactions", navLayout);
    addNavButton("Budget && Goals", "budget-goals", navLayout);
    addNavButton("Student Hub", "student-hub", navLayout);
    addNavButton("Friends && Debts", "friends-debt", navLayout);
    addNavButton("Budget Wrapped", "budget-wrapped", navLayout);

    navLayout->addStretch();
    sidebarLayout->addWidget(navContainer, 1);

    // Default selected page
    setActivePage("dashboard");
}

// Creates a reusable navigation button
void Sidebar::addNavButton(const QString &title,
                           const QString &page,
                           QVBoxLayout *layout)
{
    QPushButton *button = new QPushButton(title, this);
    button->setObjectName("navTab");
    button->setCursor(Qt::PointingHandCursor);
    button->setMinimumHeight(44);

    // Used by QSS to style the active tab
    button->setProperty("active", false);

    layout->addWidget(button);
    navButtons.insert(page, button);

    connect(button, &QPushButton::clicked,
            this, [this, page]() {
                emit pageRequested(page);
            });
}

// Updates the highlighted navigation tab
void Sidebar::setActivePage(const QString &page)
{
    for (auto it = navButtons.begin(); it != navButtons.end(); ++it) {
        QPushButton *button = it.value();
        bool isActive = (it.key() == page);

        button->setProperty("active", isActive);

        // Refresh Qt stylesheet after property change
        button->style()->unpolish(button);
        button->style()->polish(button);
        button->update();
    }
}
