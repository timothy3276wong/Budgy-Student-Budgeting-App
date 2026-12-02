#include "ApiClient.h"
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonParseError>
#include <QRegularExpression>

ApiClient* ApiClient::instance() {
    static auto* client=new ApiClient(QCoreApplication::instance());return client;
}
ApiClient::ApiClient(QObject* parent):QObject(parent),network_(this) {
    QString endpoint=qEnvironmentVariable("BUDGY_API_BASE_URL","https://ttinker.net/budgy-debug/");
    if(!endpoint.endsWith('/')) endpoint+='/';
    base_=QUrl(endpoint);
}
void ApiClient::request(const QByteArray& method,const QString& path,const QJsonObject& body,QObject* context,Callback callback) {
    requestDetailed(method,path,body,context,[callback=std::move(callback)](const QJsonValue& value,const ApiError& error) {
        callback(value,error.displayMessage());
    });
}
void ApiClient::requestDetailed(const QByteArray& method,const QString& path,const QJsonObject& body,QObject* context,DetailedCallback callback) {
    const bool local=base_.host()=="127.0.0.1" || base_.host()=="localhost";
    auto reject=[&](const QString& message) {
        callback({}, {ApiErrorKind::InvalidRequest,0,message,{},false});
    };
    if(!base_.isValid() || base_.host().isEmpty() || !base_.userInfo().isEmpty() || base_.hasQuery() || base_.hasFragment() ||
       (base_.scheme()!="https" && !(local && base_.scheme()=="http"))) {
        reject("Backend URL must use HTTPS with a host and no credentials, query or fragment (HTTP only on localhost).");return;
    }
    // Do not allow a caller to redirect a credential-bearing request outside this API.
    const QUrl relative(path,QUrl::StrictMode);
    static const QRegularExpression apiPath("^api/[A-Za-z0-9_./@-]+$");
    const auto encodedPath=relative.path(QUrl::FullyEncoded);
    const auto segments=encodedPath.split('/');
    if(!relative.isValid() || !relative.isRelative() || !relative.authority().isEmpty() || relative.hasFragment() ||
       !apiPath.match(encodedPath).hasMatch() || segments.contains(".") || segments.contains("..") || encodedPath.contains("//")) {
        reject("Use a relative api/... path without traversal, encoding or an external URL.");return;
    }
    if(method!="GET" && method!="POST" && method!="PUT" && method!="PATCH" && method!="DELETE") {
        reject("Unsupported HTTP method.");return;
    }
    const auto payload=method=="GET" ? QByteArray() : QJsonDocument(body).toJson(QJsonDocument::Compact);
    const auto maxBody=(relative.path()=="api/student-hub" || relative.path()=="api/profile/avatar") ? 65536 : 8192;
    if(payload.size()>maxBody) {reject(QString("Request exceeds the %1-byte limit.").arg(maxBody));return;}
    QNetworkRequest req(base_.resolved(relative));
    req.setTransferTimeout(15000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    req.setHeader(QNetworkRequest::ContentTypeHeader,"application/json");
    req.setRawHeader("X-Budgy-Request","1");
    if(!token_.isEmpty()) req.setRawHeader("Authorization","Bearer "+token_);
    auto* reply=network_.sendCustomRequest(req,method,payload);
    const auto generation=generation_;
    connect(reply,&QNetworkReply::finished,reply,&QObject::deleteLater);
    connect(reply,&QNetworkReply::finished,context,[this,reply,generation,callback,method,path] {
        if(generation!=generation_) return; // Never deliver old-account data to the new session.
        const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto requestId=QString::fromLatin1(reply->rawHeader("X-Request-Id"));
        const auto content=reply->readAll();
        QJsonParseError parseError;
        const auto doc=QJsonDocument::fromJson(content,&parseError);
        const bool validJson=parseError.error==QJsonParseError::NoError && (doc.isObject() || doc.isArray());
        const bool write=method!="GET";
        if(status<200 || status>=300 || reply->error()!=QNetworkReply::NoError) {
            QString message=validJson ? doc.object().value("error").toString() : QString();
            const bool httpFailure=status!=0 && (status<200 || status>=300);
            if(message.isEmpty()) message=httpFailure ? QString("Backend returned HTTP %1.").arg(status) : "Cannot reach the backend. Check connection and retry.";
            ApiError error{httpFailure ? ApiErrorKind::Http : ApiErrorKind::Network,status,message,requestId,
                           write && (!httpFailure || status>=500)};
            if(error.outcomeUnknown && !httpFailure) error.message="Connection failed; check your records before repeating this write.";
            if(status==401 && authenticated()) {token_.clear();username_.clear();role_.clear();email_.clear();++generation_;emit sessionChanged();}
            callback({},error);return;
        }
        const auto mediaType=reply->header(QNetworkRequest::ContentTypeHeader).toString().section(';',0,0).trimmed();
        if(status!=204 && (!validJson || mediaType.compare("application/json",Qt::CaseInsensitive)!=0)) {
            callback({}, {ApiErrorKind::InvalidResponse,status,
                write ? "Invalid server response; check your records before repeating this write." : "Backend returned an invalid JSON response.",
                requestId,write});return;
        }
        const QJsonValue value=status==204 ? QJsonValue() : doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
        if(write && (path.startsWith("api/transactions") || path.startsWith("api/categories") || path=="api/finance" || path.startsWith("api/goals"))) emit dataChanged();
        if(write && path.startsWith("api/debts"))emit debtsChanged();
        callback(value,{});
    });
}
void ApiClient::login(const QString& username,const QString& password,QObject* context,Callback callback) {
    request("POST","api/auth/login",{{"username",username},{"password",password}},context,[this,callback,username](const QJsonValue& value,const QString& error) {
        if(!error.isEmpty()) {callback(value,error);return;}
        auto object=value.toObject();
        auto token=object.value("token").toString().toLatin1();
        static const QRegularExpression tokenFormat("^[a-f0-9]{64}$");
        const auto role=object.value("role").toString();
        if(!tokenFormat.match(QString::fromLatin1(token)).hasMatch() || object.value("username").toString()!=username ||
           (role!="user" && role!="admin") || !object.value("enabled").toBool()) {
            callback({},"Backend returned an invalid session.");return;
        }
        token_=token;username_=object.value("username").toString();role_=object.value("role").toString();email_=object.value("user").toObject().value("email").toString();
        ++generation_;emit sessionChanged();callback(value,{});
    });
}
void ApiClient::logout() {
    if(authenticated()) request("POST","api/auth/logout",{},this,[](const QJsonValue&,const QString&){});
    token_.clear();username_.clear();role_.clear();email_.clear();++generation_;emit sessionChanged();
}

void ApiClient::createTransaction(const TransactionDraft& draft,QObject* context,Callback callback) {
    request("POST","api/transactions",
        {{"name",draft.name},{"date",draft.date.toString(Qt::ISODate)},
         {"amount_cents",draft.amountCents},
         {"category_id",draft.categoryId ? QJsonValue(*draft.categoryId) : QJsonValue(QJsonValue::Null)}},
        context,std::move(callback));
}
void ApiClient::updateTransaction(qint64 id,const TransactionDraft& draft,QObject* context,Callback callback) {
    request("PUT",QString("api/transactions/%1").arg(id),
        {{"name",draft.name},{"date",draft.date.toString(Qt::ISODate)},
         {"amount_cents",draft.amountCents},
         {"category_id",draft.categoryId ? QJsonValue(*draft.categoryId) : QJsonValue(QJsonValue::Null)}},
        context,std::move(callback));
}
void ApiClient::deleteTransaction(qint64 id,QObject* context,Callback callback) {
    request("DELETE",QString("api/transactions/%1").arg(id),{},context,std::move(callback));
}
void ApiClient::listTransactions(int limit,int offset,QObject* context,Callback callback) {
    request("GET",QString("api/transactions?limit=%1&offset=%2").arg(limit).arg(offset),{},context,std::move(callback));
}
void ApiClient::getFinance(const QString& month,QObject* context,Callback callback) {
    request("GET","api/finance?month="+QString::fromLatin1(QUrl::toPercentEncoding(month)),{},context,std::move(callback));
}
void ApiClient::getWrapped(const QString& month,QObject* context,Callback callback) {
    request("GET","api/wrapped?month="+QString::fromLatin1(QUrl::toPercentEncoding(month)),{},context,std::move(callback));
}
void ApiClient::listCategories(QObject* context,Callback callback) {
    request("GET","api/categories",{},context,std::move(callback));
}

void ApiClient::registerAccount(const QString& username,const QString& password,const QString& email,QObject* context,Callback callback){
    request("POST","api/auth/register",{{"username",username},{"password",password},{"email",email}},context,std::move(callback));
}
void ApiClient::verifySession(QObject* context,Callback callback){request("GET","api/auth/verify",{},context,std::move(callback));}
void ApiClient::createCategory(const CategoryDraft& draft,QObject* context,Callback callback){
    request("POST","api/categories",{{"name",draft.name},{"month",draft.month},{"limit_cents",draft.limitCents},{"spent_cents",draft.spentCents},{"date",draft.date.toString(Qt::ISODate)}},context,std::move(callback));
}
void ApiClient::setBudgets(const QString& month,qint64 total,const QVector<BudgetLimit>& limits,QObject* context,Callback callback){
    QJsonArray rows;for(const auto& limit:limits)rows.append(QJsonObject{{"category_id",limit.categoryId},{"limit_cents",limit.limitCents}});
    request("PUT","api/finance",{{"month",month},{"limit_cents",total},{"category_limits",rows}},context,std::move(callback));
}
void ApiClient::changeTransactionCategory(qint64 id,std::optional<qint64> category,QObject* context,Callback callback){
    request("PATCH",QString("api/transactions/%1").arg(id),{{"category_id",category ? QJsonValue(*category) : QJsonValue(QJsonValue::Null)}},context,std::move(callback));
}
void ApiClient::listGoals(QObject* context,Callback callback){request("GET","api/goals?limit=100&offset=0",{},context,std::move(callback));}
void ApiClient::createGoal(const GoalDraft& draft,QObject* context,Callback callback){
    request("POST","api/goals",{{"type",draft.type},{"target_cents",draft.targetCents},{"target_date",draft.targetDate.toString(Qt::ISODate)},{"category_id",draft.categoryId ? QJsonValue(*draft.categoryId) : QJsonValue(QJsonValue::Null)}},context,std::move(callback));
}
void ApiClient::updateGoal(qint64 id,qint64 target,const QDate& deadline,std::optional<qint64> saved,QObject* context,Callback callback){
    QJsonObject body{{"target_cents",target},{"target_date",deadline.toString(Qt::ISODate)}};if(saved)body["saved_cents"]=*saved;
    request("PUT",QString("api/goals/%1").arg(id),body,context,std::move(callback));
}

void ApiClient::getStudentHub(QObject* context,Callback callback){request("GET","api/student-hub",{},context,std::move(callback));}
void ApiClient::saveStudentHub(const QJsonArray& years,qint64 revision,QObject* context,Callback callback){request("PUT","api/student-hub",{{"years",years},{"revision",revision}},context,std::move(callback));}
void ApiClient::listDebts(int limit,int offset,QObject* context,Callback callback){request("GET",QString("api/debts?limit=%1&offset=%2").arg(limit).arg(offset),{},context,std::move(callback));}
void ApiClient::createDebt(const DebtDraft& draft,QObject* context,Callback callback){request("POST","api/debts",{{"friend",draft.friendName},{"note",draft.note},{"date",draft.date.toString(Qt::ISODate)},{"amount_cents",draft.amountCents}},context,std::move(callback));}
void ApiClient::deleteDebt(qint64 id,QObject* context,Callback callback){request("DELETE",QString("api/debts/%1").arg(id),{},context,std::move(callback));}

void ApiClient::saveStudentHubDetailed(const QJsonArray& years,qint64 revision,QObject* context,DetailedCallback callback){requestDetailed("PUT","api/student-hub",{{"years",years},{"revision",revision}},context,std::move(callback));}

void ApiClient::getAvatar(QObject* context,Callback callback){request("GET","api/profile/avatar",{},context,std::move(callback));}
void ApiClient::setAvatar(const AvatarDraft& draft,QObject* context,Callback callback){
    request("PUT","api/profile/avatar",{{"width",draft.width},{"height",draft.height},{"rgba_base64",QString::fromLatin1(draft.rgba.toBase64())}},context,std::move(callback));
}
void ApiClient::deleteAvatar(QObject* context,Callback callback){request("DELETE","api/profile/avatar",{},context,std::move(callback));}

void ApiClient::getWrappedDetails(const QString& month,QObject* context,Callback callback){
    request("GET","api/wrapped/details?month="+QString::fromLatin1(QUrl::toPercentEncoding(month)),{},context,std::move(callback));
}
