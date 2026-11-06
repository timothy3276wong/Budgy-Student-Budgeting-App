
#ifndef BUDGETGOALS_H
#define BUDGETGOALS_H

#include <QWidget>
#include <QString>
#include <QVector>

struct BudgetCategory
{
    qint64 id;
    QString name;
    double budget;   // amount spent so far
    double limit;    // monthly limit for this category
    QString color;
};

class BudgetGoals : public QWidget
{
    Q_OBJECT

public:
    explicit BudgetGoals(QWidget *parent = nullptr);

private:
    QVector<BudgetCategory> categories;
    double monthlyBudget = 0.0;
    QString month;
    QString backendMessage;
    bool loaded = false;
    void reloadFromServer();
    void rebuild();
    void showEvent(QShowEvent *event) override;
    void addCategory();
    void editBudget();

    void setupUI();

    double calculateTotalSpent() const;
    QString formatCurrency(double amount) const;
    QWidget *createCategoryRow(const BudgetCategory &category);
};

#endif // BUDGETGOALS_H
