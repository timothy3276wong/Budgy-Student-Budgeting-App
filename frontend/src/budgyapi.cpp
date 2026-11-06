#include "budgyapi.h"
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

BudgyApi::BudgyApi(const QUrl &baseUrl, QObject *parent)
    : QObject(parent), m_base(baseUrl) {}

QUrl BudgyApi::endpoint(const QString &path) const {
    return m_base.resolved(QUrl(path));
}

// Shared reply handling: 2xx -> onSuccess(body), anything else -> requestFailed
void BudgyApi::handleReply(QNetworkReply *reply,
                           std::function<void(const QByteArray &)> onSuccess,
                           std::function<void()> onFailure) {
    connect(reply, &QNetworkReply::finished, this, [this, reply, onSuccess, onFailure] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();

        if (status >= 200 && status < 300) {
            onSuccess(body);
            return;
        }
        if (onFailure)
            onFailure();
        if (status == 0) {
            // No HTTP response at all: connection refused, timeout, etc.
            emit requestFailed(QString("Can't reach the Budgy backend at %1. Is it running?")
                                   .arg(m_base.toString()));
        } else {
            // Backend error bodies are plain text, e.g. "FOREIGN KEY constraint failed"
            emit requestFailed(QString("Server error %1: %2").arg(status).arg(QString::fromUtf8(body)));
        }
    });
}

void BudgyApi::fetchCategories() {
    QNetworkReply *reply = m_net.get(QNetworkRequest(endpoint("/categories")));
    handleReply(reply, [this](const QByteArray &body) {
        QVector<Category> out;
        for (const QJsonValue &v : QJsonDocument::fromJson(body).array()) {
            QJsonObject o = v.toObject();
            out.append({o["id"].toInt(), o["name"].toString()});
        }
        emit categoriesLoaded(out);
    });
}

void BudgyApi::fetchTransactions() {
    QNetworkReply *reply = m_net.get(QNetworkRequest(endpoint("/transactions")));
    handleReply(reply, [this](const QByteArray &body) {
        QVector<Transaction> out;
        for (const QJsonValue &v : QJsonDocument::fromJson(body).array()) {
            QJsonObject o = v.toObject();
            Transaction t;
            t.id          = o["id"].toInteger();
            t.name        = o["name"].toString();
            t.amountCents = o["amount_cents"].toInteger();
            t.date        = QDate::fromString(o["date"].toString(), Qt::ISODate);
            t.categoryId  = o["category_id"].isNull() ? 0 : o["category_id"].toInt();
            t.category    = o["category"].toString();
            out.append(t);
        }
        emit transactionsLoaded(out);
    });
}

void BudgyApi::addTransaction(const Transaction &tx) {
    QJsonObject body{
        {"name", tx.name},
        {"amount_cents", tx.amountCents},
        {"date", tx.date.toString(Qt::ISODate)}   // "2026-10-01"
    };
    if (tx.categoryId > 0)
        body["category_id"] = tx.categoryId;

    QNetworkRequest req(endpoint("/transactions"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    QNetworkReply *reply = m_net.post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    handleReply(reply, [this](const QByteArray &body) {
        emit transactionAdded(QJsonDocument::fromJson(body).object()["id"].toInteger());
    });
}

void BudgyApi::setTransactionCategory(qint64 txId, int categoryId) {
    QJsonObject body;
    body["category_id"] = categoryId > 0 ? QJsonValue(categoryId) : QJsonValue(QJsonValue::Null);

    QNetworkRequest req(endpoint(QString("/transactions/%1").arg(txId)));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    QNetworkReply *reply = m_net.sendCustomRequest(req, "PATCH",
                                                   QJsonDocument(body).toJson(QJsonDocument::Compact));
    handleReply(reply,
        [this, txId](const QByteArray &) { emit transactionUpdated(txId); },
        [this, txId] { emit transactionUpdateFailed(txId); });
}
