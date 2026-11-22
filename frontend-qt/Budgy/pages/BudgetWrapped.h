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


// Money is kept as integer cents, the same as the API's amount_cents.
struct WrappedTransaction
{
    qint64 id = 0;
    QString merchant;           // the transaction's name
    QString category;
    qint64 amountCents = 0;     // signed: negative is spending, positive is income
    QDate date;

    qint64 spentCents() const { return amountCents < 0 ? -amountCents : 0; }
};

struct WrappedCategoryBudget
{
    QString name;
    qint64 limitCents = 0;
    QString color;
};

struct WrappedData
{
    int year = 0;
    int month = 0;
    bool budgetConfigured = false;
    qint64 monthlyBudgetCents = 0;
    bool truncated = false;     // the server capped the month's rows
    QVector<WrappedCategoryBudget> categories;
    QVector<WrappedTransaction> transactions;

    // Parses GET api/wrapped/details?month=YYYY-MM
    static WrappedData fromJson(const QJsonObject &json);
};

class BudgetWrapped : public QWidget
{
    Q_OBJECT

public:
    explicit BudgetWrapped(QWidget *parent = nullptr);

    // Replace the page's data and redraw
    void setWrappedData(const WrappedData &newData);

    // Which month the Wrapped should show on a given day
    static QDate wrappedMonth(const QDate &today = QDate::currentDate());

public slots:
    // Fetch the current Wrapped month from the backend
    void reloadFromServer();
    void load(int year,int month);

protected:
    void showEvent(QShowEvent *event) override;

private:
    enum class LoadState { SignedOut, Loading, Error, Ready };

    struct CategoryTotal
    {
        QString name;
        qint64 spentCents = 0;
        qint64 limitCents = 0;
        QString color;
    };

    struct MerchantTotal
    {
        QString name;
        qint64 spentCents = 0;
        int visits = 0;
    };

    // Everything the slides show, worked out from the raw data
    struct WrappedStats
    {
        bool hasTransactions = false;
        qint64 totalSpentCents = 0;
        int transactionCount = 0;               // spending rows only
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

    LoadState state = LoadState::SignedOut;
    QString errorMessage;
    bool needsReload = true;     // load on next show
    int requestSerial = 0;       // ignores replies to superseded requests

    QVBoxLayout *mainLayout = nullptr;
    QWidget *content = nullptr;
    QStackedWidget *slides = nullptr;
    QPushButton *backButton = nullptr;
    QPushButton *nextButton = nullptr;
    QVector<QLabel *> dots;

    void resetToMonth(const QDate &month, LoadState newState);
    WrappedStats computeStats() const;
    bool hasMonthlyBudget() const;

    void setupUI();
    void refreshUI();
    void buildSlides();
    void goToSlide(int index);

    QString formatCurrency(qint64 cents) const;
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
