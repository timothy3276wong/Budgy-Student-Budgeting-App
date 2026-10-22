
#ifndef BUDGETGOALS_H
#define BUDGETGOALS_H

#include <QWidget>
#include <QString>
#include <QVector>

struct BudgetCategory
{
    int id;
    QString name;
    double budget;
    QString color;
};

class BudgetGoals : public QWidget
{
    Q_OBJECT

public:
    explicit BudgetGoals(QWidget *parent = nullptr);

private:
    QVector<BudgetCategory> categories;
    double monthlyBudget = 2000.0;

    void setupUI();
    void loadSampleCategories();
    double calculateTotalSpent() const;
    QString formatCurrency(double amount) const;
};

#endif // BUDGETGOALS_H
