
#include "BudgetWrapped.h"

#include <QVBoxLayout>

BudgetWrapped::BudgetWrapped(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("budgetWrappedPage");

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    // TODO: Implement BudgetWrapped frontend
}
