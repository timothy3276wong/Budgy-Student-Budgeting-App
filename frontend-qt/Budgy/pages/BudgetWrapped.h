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
class QShowEvent;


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

    // Fetch a month's Wrapped from the backend and redraw
    void load(int year, int month);

signals:
    // Emitted when the user clicks Refresh
    void refreshRequested(int year, int month);

protected:
    void showEvent(QShowEvent *event) override;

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
    bool loaded = false;        // true once the backend has answered
    QString loadError;          // last load failure, shown as a slide
    int pendingRequest = 0;     // ignore replies from older requests

    QVBoxLayout *mainLayout = nullptr;
    QWidget *content = nullptr;
    QStackedWidget *slides = nullptr;
    QPushButton *backButton = nullptr;
    QPushButton *nextButton = nullptr;
    QVector<QLabel *> dots;

    void clearData(const QDate& month);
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