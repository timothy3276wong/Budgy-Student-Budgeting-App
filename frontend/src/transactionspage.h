#ifndef TRANSACTIONSPAGE_H
#define TRANSACTIONSPAGE_H

#include <QWidget>
#include <QDialog>
#include <QString>
#include <QDate>
#include <QVector>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QDateEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QHash>
#include "budgyapi.h"   // Transaction, Category, BudgyApi

// Popup window for creating a new transaction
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

// Main Transactions Page Widget
class TransactionsPage : public QWidget {
    Q_OBJECT

public:
    explicit TransactionsPage(QWidget *parent = nullptr);

private slots:
    void onSearchChanged(const QString &text);
    void onFilterClicked(const QString &category);
    void onOpenAddModal();
    void onPrevPage();
    void onNextPage();

    // Backend responses
    void onCategoriesLoaded(const QVector<Category> &categories);
    void onTransactionsLoaded(const QVector<Transaction> &list);
    void onTransactionAdded(qint64 id);
    void onRequestFailed(const QString &message);

private:
    void setupUi();
    void applyStyles();
    void refreshUI();
    void onCategoryChanged(qint64 txId, const QString &newCategory);
    QVector<Transaction> getFilteredTransactions() const;
    QString getCategoryColor(const QString &category) const;
    QString formatAmount(qint64 amountCents) const;

    // Backend
    BudgyApi *api;
    QHash<QString, int> categoryIds;   // "Groceries" -> 4, filled from GET /categories
    bool loading = true;

    // State variables
    QVector<Transaction> transactions;
    QString currentFilter = "All";
    QString currentSearch = "";
    int currentPage = 1;
    static const int PAGE_SIZE = 4;

    // UI Pointers
    QLabel *statusLabel;   // shows backend errors
    QLineEdit *searchInput;
    QHBoxLayout *filterLayout;
    QVBoxLayout *rowsContainerLayout;
    QLabel *footerInfoLabel;
    QPushButton *backBtn;
    QPushButton *nextBtn;
    QVector<QPushButton*> filterButtons;
};

#endif // TRANSACTIONSPAGE_H