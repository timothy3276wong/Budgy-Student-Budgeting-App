#pragma once

#include "../components/QtIncludes.h"
#include <QVector>
#include <QDate>
#include <QJsonArray>
#include <optional>

// A single transaction (negative amount = purchase, positive = income)
struct Transaction {
    qint64 id;
    QString name;
    QString category;
    QDate date;
    double amount;
};

// Popup used to add a new transaction, or edit an existing one
class AddTransactionModal : public QDialog {
    Q_OBJECT

public:
    // Pass an existing transaction to open the popup in edit mode (pre-filled)
    explicit AddTransactionModal(const QJsonArray& categories, QWidget *parent = nullptr, const Transaction *existing = nullptr);
    std::optional<qint64> selectedCategory() const;
    Transaction getNewTransaction() const;

private slots:
    void handleSubmit();

private:
    QLineEdit *nameInput;
    QComboBox *typeSelect;
    QLineEdit *amountInput;
    QComboBox *categorySelect;
    QDateEdit *dateInput;
    QLabel *errorLabel;
    Transaction createdTx;
    qint64 editingId = 0;   // 0 = adding a new transaction
};

// The Transactions page
class Transactions : public QWidget {
    Q_OBJECT

public:
    explicit Transactions(QWidget *parent = nullptr);

private slots:
    void onSearchChanged(const QString &text);
    void onFilterClicked(const QString &category);
    void onOpenAddModal();
    void onEditTransaction(qint64 txId);
    void onDeleteTransaction(qint64 txId);
    void onPrevPage();
    void onNextPage();

private:
    void reloadFromServer();
    void loadCategories();
    void rebuildFilters();
    QJsonArray categoryOptions;
    QLabel* backendStatus = nullptr;
    unsigned epoch = 0;
    unsigned rowsRequest = 0;
    unsigned categoriesRequest = 0;
    bool busy = true;
    void setBusy(bool value);
    void setupUi();
    void applyStyles();
    void refreshUI();

    QVector<Transaction> getFilteredTransactions() const;
    QString getCategoryColor(const QString &category) const;
    QString formatAmount(double amount) const;

    // Data and view state
    QVector<Transaction> transactions;
    QString currentFilter = "All";
    QString currentSearch;
    int currentPage = 1;
    static constexpr int PAGE_SIZE = 10;  // keep whatever value your header already uses

    // Widgets
    QLineEdit *searchInput = nullptr;
    QHBoxLayout *filterLayout = nullptr;
    QVector<QPushButton *> filterButtons;
    QVBoxLayout *rowsContainerLayout = nullptr;
    QLabel *footerInfoLabel = nullptr;
    QPushButton *backBtn = nullptr;
    QPushButton *nextBtn = nullptr;
};