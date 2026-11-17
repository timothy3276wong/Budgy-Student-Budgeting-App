#ifndef BUDGETGOALS_H
#define BUDGETGOALS_H

#include <QWidget>
#include <QString>
#include <QVector>
#include "../../../backend/src/goals.h"
#include <QDate>

class QVBoxLayout;
class QScrollArea;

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
    double monthlyBudget = 0;
    QString month;
    QString backendMessage;
    bool loaded=false;
    QVector<Goal> goals;
    QVBoxLayout* goalsListLayout=nullptr;
    void reloadFromServer();
    void reloadGoals();
    void showEvent(QShowEvent* event) override;
    void addGoal();
    void displayGoals(QVBoxLayout* layout);
    void editGoal(int index);
    QString goalTitle(const Goal& goal) const;

    QVBoxLayout *mainLayout = nullptr;   // outer layout, created once
    QScrollArea* scrollArea=nullptr;
    QWidget *content = nullptr;          // everything on the page, rebuilt when data changes

    void setupUI();
    void refreshUI();

    double calculateTotalSpent() const;
    QString formatCurrency(double amount) const;
    QWidget *createCategoryRow(const BudgetCategory &category);

    void openAddCategoryDialog();
    void openEditBudgetDialog();
};

#endif // BUDGETGOALS_H