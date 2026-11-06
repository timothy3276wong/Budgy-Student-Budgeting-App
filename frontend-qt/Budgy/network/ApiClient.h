#pragma once
#include <QObject>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QUrl>
#include <functional>
#include <QDate>
#include <optional>

// Public SDK input: dollars are converted to signed integer cents by the UI once.
struct TransactionDraft {
    QString name;
    QDate date;
    qint64 amountCents;
    std::optional<qint64> categoryId;
};

// Shared by all Qt pages. Tokens stay in process memory, never in files or logs.
class ApiClient : public QObject {
    Q_OBJECT
public:
    using Callback=std::function<void(const QJsonValue&,const QString&)>;
    static ApiClient* instance();
    explicit ApiClient(QObject* parent=nullptr);
    void request(const QByteArray& method,const QString& path,const QJsonObject& body,QObject* context,Callback callback);
    void login(const QString& username,const QString& password,QObject* context,Callback callback);
    void logout();
    // Named remote operations. Pages do not need HTTP paths or JSON field names.
    void createTransaction(const TransactionDraft& draft,QObject* context,Callback callback);
    void listTransactions(int limit,int offset,QObject* context,Callback callback);
    void getFinance(const QString& month,QObject* context,Callback callback);
    void listCategories(QObject* context,Callback callback);

    bool authenticated() const {return !token_.isEmpty();}
    QString username() const {return username_;}
    QString role() const {return role_;}
    QString baseUrl() const {return base_.toString();}
signals:
    void sessionChanged();
    void dataChanged();
private:
    QNetworkAccessManager network_;
    QUrl base_;
    QByteArray token_;
    QString username_,role_;
    unsigned generation_=0;
};
