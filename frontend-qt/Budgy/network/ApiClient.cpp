#include "ApiClient.h"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>

ApiClient* ApiClient::instance() {
    static auto* client=new ApiClient(QCoreApplication::instance());return client;
}
ApiClient::ApiClient(QObject* parent):QObject(parent),network_(this) {
    QString endpoint=qEnvironmentVariable("BUDGY_API_BASE_URL","https://ttinker.net/budgy-debug/");
    if(!endpoint.endsWith('/')) endpoint+='/';
    base_=QUrl(endpoint);
}
void ApiClient::request(const QByteArray& method,const QString& path,const QJsonObject& body,QObject* context,Callback callback) {
    const bool local=base_.host()=="127.0.0.1" || base_.host()=="localhost";
    if(!base_.isValid() || !base_.userInfo().isEmpty() || (base_.scheme()!="https" && !(local && base_.scheme()=="http"))) {
        callback({},"Backend URL must use HTTPS (HTTP is allowed only on localhost).");return;
    }
    QNetworkRequest req(base_.resolved(QUrl(path)));
    req.setTransferTimeout(15000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    req.setRawHeader("X-Budgy-Request","1");
    if(!token_.isEmpty()) req.setRawHeader("Authorization","Bearer "+token_);
    auto* reply=network_.sendCustomRequest(req,method,method=="GET" ? QByteArray() : QJsonDocument(body).toJson(QJsonDocument::Compact));
    const auto generation=generation_;
    connect(reply,&QNetworkReply::finished,reply,&QObject::deleteLater);
    connect(reply,&QNetworkReply::finished,context,[this,reply,generation,callback,method,path] {
        if(generation!=generation_) return; // Drop a response from an old signed-in account.
        const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        auto doc=QJsonDocument::fromJson(reply->readAll());
        QJsonValue value=doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
        if(status<200 || status>=300 || reply->error()!=QNetworkReply::NoError) {
            QString message=doc.object().value("error").toString();
            if(message.isEmpty()) message=status ? QString("Backend returned HTTP %1.").arg(status) : "Cannot reach the backend. Check connection and retry.";
            const auto requestId=reply->rawHeader("X-Request-Id");
            if(!requestId.isEmpty()) message+=" [request "+QString::fromLatin1(requestId)+"]";
            if(status==401 && authenticated()) {token_.clear();username_.clear();role_.clear();++generation_;emit sessionChanged();}
            callback({},message);return;
        }
        if(method!="GET" && (path.startsWith("api/transactions") || path.startsWith("api/categories") || path=="api/finance")) emit dataChanged();
        callback(value,{});
    });
}
void ApiClient::login(const QString& username,const QString& password,QObject* context,Callback callback) {
    request("POST","api/auth/login",{{"username",username},{"password",password}},context,[this,callback](const QJsonValue& value,const QString& error) {
        if(!error.isEmpty()) {callback(value,error);return;}
        auto object=value.toObject();
        auto token=object.value("token").toString().toLatin1();
        if(token.size()!=64) {callback({},"Backend returned an invalid session.");return;}
        token_=token;username_=object.value("username").toString();role_=object.value("role").toString();
        ++generation_;emit sessionChanged();callback(value,{});
    });
}
void ApiClient::logout() {
    if(authenticated()) request("POST","api/auth/logout",{},this,[](const QJsonValue&,const QString&){});
    token_.clear();username_.clear();role_.clear();++generation_;emit sessionChanged();
}

void ApiClient::createTransaction(const TransactionDraft& draft,QObject* context,Callback callback) {
    request("POST","api/transactions",
        {{"name",draft.name},{"date",draft.date.toString(Qt::ISODate)},
         {"amount_cents",draft.amountCents},
         {"category_id",draft.categoryId ? QJsonValue(*draft.categoryId) : QJsonValue(QJsonValue::Null)}},
        context,std::move(callback));
}
void ApiClient::listTransactions(int limit,int offset,QObject* context,Callback callback) {
    request("GET",QString("api/transactions?limit=%1&offset=%2").arg(limit).arg(offset),{},context,std::move(callback));
}
void ApiClient::getFinance(const QString& month,QObject* context,Callback callback) {
    request("GET","api/finance?month="+QString::fromLatin1(QUrl::toPercentEncoding(month)),{},context,std::move(callback));
}
void ApiClient::listCategories(QObject* context,Callback callback) {
    request("GET","api/categories",{},context,std::move(callback));
}
