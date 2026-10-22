
#include "Dashboard.h"

#include <QVBoxLayout>

// Dashboard page
Dashboard::Dashboard(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("dashboardPage");

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    // TODO: Add dashboard content when features are ready
}
