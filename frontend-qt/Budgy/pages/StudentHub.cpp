
#include "StudentHub.h"

#include <QVBoxLayout>

StudentHub::StudentHub(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("studentHubPage");

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    // TODO: Implement StudentHub frontend
}
