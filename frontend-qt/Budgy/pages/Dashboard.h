
#ifndef DASHBOARD_H
#define DASHBOARD_H

#include <QWidget>
#include <QString>
#include <QVector>

class QLabel;
class QTableWidget;
class QVBoxLayout;

// Dashboard page content.
// Sample values can later be replaced with C++ backend data.
class Dashboard : public QWidget{
    Q_OBJECT

public:
    explicit Dashboard(QWidget *parent = nullptr);

    struct SummaryMetrics {
        double bankBalance = 0.0;
        double income = 0.0;
        double monthlyExpenses = 0.0;
        double tuitionCosts = 0.0;
    };

    struct CategorySpending {
        QString name;
        double amount;
        QString color;
    };

    struct FinanceEntry {
        QString label;
        double amount;
    };

    struct DebtEntry {
        QString name;
        QString description;
        double amount;
    };

    struct RecentTransaction {
        QString name;
        QString category;
        QString date;
        double amount;
        QString categoryColor;
    };

    struct DashboardData {
        SummaryMetrics metrics;
        QVector<CategorySpending> categories;
        QVector<FinanceEntry> finances;
        QVector<DebtEntry> debts;
        QVector<RecentTransaction> transactions;
    };

    void setDashboardData(const DashboardData &data);
    void setStudentFinances(double credits,double tuition,double funding,double gap);

signals:
    void pageRequested(const QString &pageId);

private:
    void setupUI();
    void refreshUI();

    QWidget *makeSectionHeading(const QString &title,
                                const QString &pageId);

    QWidget *makeSummaryCard(const QString &title,
                             QLabel **valueLabel);

    QWidget *makeBudgetSection();
    QWidget *makeFinancesSection();
    QWidget *makeDebtsSection();
    QWidget *makeTransactionsSection();

    static QString money(double value, bool showSign = false);
    void reloadFromServer();
    void reloadDebtSummary();
    QVector<DebtEntry> serverDebts;
    void showEvent(QShowEvent *event) override;
    QLabel *backendStatus = nullptr;

    DashboardData currentData;
    QVector<FinanceEntry> studentFinances;
    double studentTuition = 0;
    double studentGap = 0.0;

    QLabel *balanceValue = nullptr;
    QLabel *incomeValue = nullptr;
    QLabel *expensesValue = nullptr;
    QLabel *tuitionValue = nullptr;
    QLabel *gapValue = nullptr;

    QWidget *budgetChart = nullptr;
    QVBoxLayout *legendLayout = nullptr;
    QVBoxLayout *financesLayout = nullptr;
    QVBoxLayout *debtsLayout = nullptr;
    QTableWidget *transactionsTable = nullptr;
};

#endif // DASHBOARD_H
