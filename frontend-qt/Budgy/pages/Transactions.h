#pragma once

#include "../components/QtIncludes.h"
#include <QVector>
#include <QDate>

// A single transaction (negative amount = purchase, positive = income)
struct Transaction {
    qint64 id;
    QString name;
    QString category;
    QDate date;
    double amount;
};

// Popup used to add a new transaction
class AddTransactionModal : public QDialog {
    Q_OBJECT

public:
    explicit AddTransactionModal(QWidget *parent = nullptr);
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
    void onPrevPage();
    void onNextPage();

private:
    void seedInitialTransactions();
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