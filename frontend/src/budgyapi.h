#ifndef BUDGYAPI_H
#define BUDGYAPI_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QString>
#include <QDate>
#include <QVector>
#include <QUrl>
#include <functional>

class QNetworkReply;

// A single transaction, as the frontend uses it
struct Transaction {
    qint64 id = 0;
    QString name;
    int categoryId = 0;        // 0 = no category
    QString category;          // name, e.g. "Groceries" or "Uncategorized"
    QDate date;
    qint64 amountCents = 0;    // Positive for Income, Negative for Expense
};

struct Category {
    int id = 0;
    QString name;
};

// Talks to the Budgy backend over HTTP. All calls are asynchronous:
// each one returns immediately and emits a signal when the reply arrives.
class BudgyApi : public QObject {
    Q_OBJECT

public:
    explicit BudgyApi(const QUrl &baseUrl = QUrl("http://localhost:18080"),
                      QObject *parent = nullptr);

    void fetchCategories();
    void fetchTransactions();
    void addTransaction(const Transaction &tx);               // uses name, amountCents, date, categoryId
    void setTransactionCategory(qint64 txId, int categoryId);  // categoryId 0 clears it

signals:
    void categoriesLoaded(const QVector<Category> &categories);
    void transactionsLoaded(const QVector<Transaction> &transactions);
    void transactionAdded(qint64 id);
    void transactionUpdated(qint64 id);
    void transactionUpdateFailed(qint64 id);   // also emits requestFailed with the reason
    void requestFailed(const QString &message);

private:
    QUrl endpoint(const QString &path) const;
    void handleReply(QNetworkReply *reply,
                     std::function<void(const QByteArray &)> onSuccess,
                     std::function<void()> onFailure = {});

    QNetworkAccessManager m_net;
    QUrl m_base;
};

#endif // BUDGYAPI_H
