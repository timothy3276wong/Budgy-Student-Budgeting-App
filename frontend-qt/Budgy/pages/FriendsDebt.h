#ifndef FRIENDSDEBT_H
#define FRIENDSDEBT_H

#include <QWidget>
#include <QDialog>
#include <QString>
#include <QDate>
#include <QVector>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QComboBox>
#include <QDateEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>

// amount > 0: they owe me. amount < 0: I owe them.
struct DebtEntry {
    qint64 id;
    QString friendName;
    QString note;
    QDate date;
    double amount;
};

// Popup used to add a new debt entry
class AddDebtModal : public QDialog {
    Q_OBJECT

public:
    explicit AddDebtModal(QWidget *parent = nullptr);
    DebtEntry getNewEntry() const;

private slots:
    void handleSubmit();

private:
    QLineEdit *friendInput;
    QComboBox *directionSelect;
    QLineEdit *amountInput;
    QDateEdit *dateInput;
    QPlainTextEdit *noteInput;
    QLabel *errorLabel;
    DebtEntry createdEntry;
};

// The Friends Debt page
class FriendsDebt : public QWidget
{
    Q_OBJECT

public:
    explicit FriendsDebt(QWidget *parent = nullptr);

private slots:
    void onSearchChanged(const QString &text);
    void onFilterClicked(const QString &filter);
    void onOpenAddModal();
    void onPrevPage();
    void onNextPage();

private:
    void setupUi();
    void applyStyles();
    void refreshUI();
    void reloadFromServer();
    void loadPage(int offset,unsigned requestEpoch);
    void setBusy(bool busy);
    QLabel* backendStatus = nullptr;
    QPushButton* reloadButton = nullptr;
    bool busy = true;
    unsigned epoch = 0;
    QVector<DebtEntry> getFilteredEntries() const;
    QString formatMoney(double amount) const;

    QVector<DebtEntry> entries;
    QString currentFilter = "All";
    QString currentSearch = "";
    int currentPage = 1;
    static const int PAGE_SIZE = 5;

    QLineEdit *searchInput;
    QVBoxLayout *rowsContainerLayout;
    QLabel *footerInfoLabel;
    QPushButton *backBtn;
    QPushButton *nextBtn;
    QVector<QPushButton*> filterButtons;
};

#endif // FRIENDSDEBT_H