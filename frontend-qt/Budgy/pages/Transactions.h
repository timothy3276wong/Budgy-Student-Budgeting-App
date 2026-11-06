
#ifndef TRANSACTIONS_H
#define TRANSACTIONS_H

#include <QWidget>
#include <QVector>
#include <QString>
#include <QDate>
#include <QJsonArray>

class QLineEdit;
class QPushButton;
class QTableWidget;
class QLabel;
class QHBoxLayout;

// Represents one transaction
struct Transaction
{
    qint64 id;
    QString name;
    QString category;
    QDate date;
    double amount;
};

// Transactions page
class Transactions : public QWidget
{
    Q_OBJECT

public:
    explicit Transactions(QWidget *parent = nullptr);

private slots:
    // Search and filtering
    void updateSearch(const QString &text);
    void updateFilter(const QString &category);

    // Pagination
    void previousPage();
    void nextPage();

    // Transaction management
    void openAddTransaction();
    void changeCategory(qint64 transactionId, const QString &category);

private:
    // Local transaction data
    QVector<Transaction> transactions;

    // Filter and pagination state
    QString currentFilter = "All";
    QString currentSearch;
    int currentPage = 1;
    static constexpr int PAGE_SIZE = 4;

    // Page widgets
    QLineEdit *searchInput;
    QTableWidget *transactionTable;
    QLabel *paginationLabel;
    QPushButton *backButton;
    QPushButton *nextButton;

    // Category filter buttons
    QVector<QPushButton *> filterButtons;

    // Page setup
    void setupUI();
    void loadCategories();
    QJsonArray categoryOptions;
    void reloadFromServer();
    QLabel *backendStatus;

    // Update visible transactions
    void refreshTransactions();
    void updateFilterButtons();

    // Formatting helpers
    QString formatAmount(double amount) const;
    QString formatDate(const QDate &date) const;
};

#endif // TRANSACTIONS_H
