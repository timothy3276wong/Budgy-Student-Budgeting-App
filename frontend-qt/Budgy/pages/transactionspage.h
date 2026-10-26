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

// Data structure representing a single transaction
struct Transaction {
    qint64 id;
    QString name;
    QString category;
    QDate date;
    double amount; // Positive for Income, Negative for Expense
};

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

private:
    void seedInitialTransactions();
    void setupUi();
    void applyStyles();
    void refreshUI();
    QVector<Transaction> getFilteredTransactions() const;
    QString getCategoryColor(const QString &category) const;
    QString formatAmount(double amount) const;

    // State variables
    QVector<Transaction> transactions;
    QString currentFilter = "All";
    QString currentSearch = "";
    int currentPage = 1;
    static const int PAGE_SIZE = 4;

    // UI Pointers
    QLineEdit *searchInput;
    QHBoxLayout *filterLayout;
    QVBoxLayout *rowsContainerLayout;
    QLabel *footerInfoLabel;
    QPushButton *backBtn;
    QPushButton *nextBtn;
    QVector<QPushButton*> filterButtons;
};

#endif // TRANSACTIONSPAGE_H