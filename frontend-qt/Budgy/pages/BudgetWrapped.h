#ifndef BUDGETWRAPPED_H
#define BUDGETWRAPPED_H

#include <QWidget>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QDate>
#include <QJsonObject>

class QVBoxLayout;
class QStackedWidget;
class QPushButton;
class QLabel;

/*
 * ===================== BACKEND HOOK-UP GUIDE =====================
 *
 * 1. Which month to load:
 *      QDate month = BudgetWrapped::wrappedMonth();
 *      // use month.year() and month.month()
 *    (Shows LAST month's Wrapped until the last day of the current
 *     month, when the current month's Wrapped unlocks.)
 *
 * 2. Send that month's data as JSON in this shape:
 *    {
 *      "year": 2026,
 *      "month": 10,
 *      "monthlyBudget": 2000.0,
 *      "categories": [
 *        { "name": "Groceries", "limit": 300.0, "color": "#ff6fae" }
 *      ],
 *      "transactions": [
 *        { "merchant": "Metro", "category": "Groceries",
 *          "amount": 54.20, "date": "2026-10-03" }
 *      ]
 *    }
 *    "categories"   = the limits set in Budget & Goals
 *    "transactions" = every purchase in that month
 *
 * 3. Give it to the page (it redraws itself):
 *      page->setWrappedData(WrappedData::fromJson(jsonObject));
 *
 * 4. The Refresh button emits refreshRequested(year, month).
 *    Connect it to your fetch code, then call setWrappedData again.
 *
 * All the stats (totals, top categories, biggest purchase, etc.)
 * are worked out by the page, so the backend only sends raw data.
 * ================================================================
 */

struct WrappedTransaction
{
    QString merchant;
    QString category;
    double amount = 0.0;
    QDate date;
};

struct WrappedCategoryBudget
{
    QString name;
    double limit = 0.0;
    QString color;
};

struct WrappedData
{
    int year = 0;
    int month = 0;
    double monthlyBudget = 0.0;
    QVector<WrappedCategoryBudget> categories;
    QVector<WrappedTransaction> transactions;

    static WrappedData fromJson(const QJsonObject &json);
};

class BudgetWrapped : public QWidget
{
    Q_OBJECT

public:
    explicit BudgetWrapped(QWidget *parent = nullptr);

    // Replace the page's data and redraw (call this from the backend code)
    void setWrappedData(const WrappedData &newData);

    // Which month the Wrapped should show on a given day
    static QDate wrappedMonth(const QDate &today = QDate::currentDate());

signals:
    // Emitted when the user clicks Refresh
    void refreshRequested(int year, int month);

private:
    struct CategoryTotal
    {
        QString name;
        double spent = 0.0;
        double limit = 0.0;
        QString color;
    };

    struct MerchantTotal
    {
        QString name;
        double spent = 0.0;
        int visits = 0;
    };

    // Everything the slides show, worked out from the raw data
    struct WrappedStats
    {
        bool hasTransactions = false;
        double totalSpent = 0.0;
        int transactionCount = 0;
        QVector<CategoryTotal> topCategories;   // biggest first
        QVector<CategoryTotal> overLimit;       // categories over their limit
        bool overMonthlyBudget = false;
        WrappedTransaction mostExpensive;
        WrappedTransaction leastExpensive;
        MerchantTotal topMerchant;              // most money spent
        MerchantTotal mostVisited;              // most visits
    };

    WrappedData data;
    WrappedStats stats;
    int currentSlide = 0;

    QVBoxLayout *mainLayout = nullptr;
    QWidget *content = nullptr;
    QStackedWidget *slides = nullptr;
    QPushButton *backButton = nullptr;
    QPushButton *nextButton = nullptr;
    QVector<QLabel *> dots;

    void loadSampleData();
    WrappedStats computeStats() const;

    void setupUI();
    void refreshUI();
    void buildSlides();
    void goToSlide(int index);

    QString formatCurrency(double amount) const;
    QString monthName() const;

    QWidget *createSlide(const QString &theme,
                         const QString &kicker,
                         const QString &headline,
                         const QString &detail,
                         QWidget *extra = nullptr);
    QWidget *createList(const QStringList &lines);
    QWidget *createSummaryGrid();
};

#endif // BUDGETWRAPPED_H