#include <QtTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <QPointer>
#include <QJsonDocument>
#include <memory>
#include "../network/ApiClient.h"

#include "HttpFixture.h"

class ApiClientTest : public QObject {
    Q_OBJECT
private slots:
    void destinationsAndHeaders() {
        Fixture server,other;qputenv("BUDGY_API_BASE_URL",server.base());ApiClient client;
        server.handler=[](QTcpSocket* socket,const Incoming& req) {
            Fixture::respond(socket,200,req.path.endsWith("/login") ? Fixture::session() : QByteArray("{}"));
        };
        bool done=false;QString failure;
        client.login("alice","synthetic-password",this,[&](const QJsonValue&,const QString& error){failure=error;done=true;});
        QTRY_VERIFY(done);QVERIFY(failure.isEmpty());QVERIFY(client.authenticated());
        const QStringList paths{QString::fromUtf8(other.base()+"api/me"),"https://example.invalid/api/me",
            "//example.invalid/api/me","/api/me","api/../private","api/x/../../private",
            "api/%2e%2e/private","api/%252e%252e/private","api/x%2fy","api//me","api/me#fragment","api/./me","api/\\me"};
        for(const auto& path:paths) {
            bool rejected=false;
            client.requestDetailed("GET",path,{},this,[&](const QJsonValue&,const ApiError& error){rejected=error.kind==ApiErrorKind::InvalidRequest;});
            QVERIFY2(rejected,qPrintable(path));
        }
        QTest::qWait(30);QCOMPARE(server.requests.size(),1);QCOMPARE(other.requests.size(),0);
        done=false;
        client.requestDetailed("GET","api/finance?month=2026-11",{},this,[&](const QJsonValue&,const ApiError& error){QVERIFY(!error.failed());done=true;});
        QTRY_VERIFY(done);QCOMPARE(server.requests.last().path,QByteArray("/budgy-debug/api/finance?month=2026-11"));
        QCOMPARE(server.requests.last().headers["authorization"],QByteArray("Bearer ")+QByteArray(64,'a'));
        QCOMPARE(server.requests.last().headers["x-budgy-request"],QByteArray("1"));
        QCOMPARE(server.requests.last().headers["content-type"],QByteArray("application/json"));
    }
    void rejectsInvalidConfigurationAndOversizedBody() {
        const QList<QByteArray> endpoints{"https:///", "http://example.invalid/", "https://user@example.invalid/", "https://example.invalid/?x=1", "https://example.invalid/#x"};
        for(const auto& endpoint:endpoints) {
            qputenv("BUDGY_API_BASE_URL",endpoint);ApiClient client;bool rejected=false;
            client.requestDetailed("GET","api/me",{},this,[&](const QJsonValue&,const ApiError& error){rejected=error.kind==ApiErrorKind::InvalidRequest;});QVERIFY(rejected);
        }
        Fixture server;qputenv("BUDGY_API_BASE_URL",server.base());ApiClient client;
        for(const auto& method:{QByteArray("POST"),QByteArray("TRACE")}) {
            bool rejected=false;
            client.requestDetailed(method,"api/transactions",{{"name",QString(8193,'x')}},this,[&](const QJsonValue&,const ApiError& error){rejected=error.kind==ApiErrorKind::InvalidRequest;});QVERIFY(rejected);
        }
        QTest::qWait(20);QCOMPARE(server.requests.size(),0);
    }
    void malformedSuccessIsNotSuccess() {
        Fixture server;qputenv("BUDGY_API_BASE_URL",server.base());ApiClient client;QSignalSpy changed(&client,&ApiClient::dataChanged);
        for(const auto& body:{QByteArray("{broken"),QByteArray(),QByteArray("true")}) {
            server.handler=[body](QTcpSocket* socket,const Incoming&){Fixture::respond(socket,200,body);};
            bool done=false;ApiError result;
            client.requestDetailed("POST","api/transactions",{},this,[&](const QJsonValue&,const ApiError& error){result=error;done=true;});
            QTRY_VERIFY(done);QCOMPARE(result.kind,ApiErrorKind::InvalidResponse);QVERIFY(result.outcomeUnknown);QCOMPARE(result.httpStatus,200);QCOMPARE(result.requestId,QString("fixture-request"));
        }
        server.handler=[](QTcpSocket* socket,const Incoming&){Fixture::respond(socket,200,"{}","text/html");};
        bool done=false;ApiError result;
        client.requestDetailed("GET","api/me",{},this,[&](const QJsonValue&,const ApiError& error){result=error;done=true;});
        QTRY_VERIFY(done);QCOMPARE(result.kind,ApiErrorKind::InvalidResponse);QVERIFY(!result.outcomeUnknown);QCOMPARE(changed.count(),0);
        server.handler=[](QTcpSocket* socket,const Incoming&){Fixture::respond(socket,204,{});};done=false;
        client.requestDetailed("DELETE","api/transactions/1",{},this,[&](const QJsonValue&,const ApiError& error){result=error;done=true;});
        QTRY_VERIFY(done);QVERIFY(!result.failed());QCOMPARE(changed.count(),1);
    }
    void structuredHttpErrorsAndSessionExpiry() {
        Fixture server;qputenv("BUDGY_API_BASE_URL",server.base());ApiClient client;
        server.handler=[](QTcpSocket* socket,const Incoming&){Fixture::respond(socket,200,Fixture::session());};
        bool done=false;
        client.login("alice","synthetic-password",this,[&](const QJsonValue&,const QString& error){QVERIFY(error.isEmpty());done=true;});QTRY_VERIFY(done);
        for(int status:{403,429,500,401}) {
            server.handler=[status](QTcpSocket* socket,const Incoming&){Fixture::respond(socket,status,"{\"error\":\"Refused\"}");};
            ApiError result;done=false;
            client.requestDetailed("POST","api/transactions",{},this,[&](const QJsonValue&,const ApiError& error){result=error;done=true;});
            QTRY_VERIFY(done);QCOMPARE(result.kind,ApiErrorKind::Http);QCOMPARE(result.httpStatus,status);QCOMPARE(result.message,QString("Refused"));QCOMPARE(result.outcomeUnknown,status>=500);
            QVERIFY(result.displayMessage().contains("fixture-request"));
        }
        QVERIFY(!client.authenticated());QVERIFY(client.username().isEmpty());QVERIFY(client.role().isEmpty());
    }
    void redirectsAreNotFollowedAndLostWritesAreUncertain() {
        Fixture server,other;qputenv("BUDGY_API_BASE_URL",server.base());ApiClient client;
        server.handler=[&](QTcpSocket* socket,const Incoming&){Fixture::respond(socket,302,{},"text/html","Location: "+other.base()+"api/me\r\n");};
        bool done=false;ApiError result;
        client.requestDetailed("GET","api/me",{},this,[&](const QJsonValue&,const ApiError& error){result=error;done=true;});
        QTRY_VERIFY(done);QCOMPARE(result.httpStatus,302);QCOMPARE(other.requests.size(),0);
        server.handler=[](QTcpSocket* socket,const Incoming&){socket->abort();};done=false;
        client.requestDetailed("POST","api/transactions",{},this,[&](const QJsonValue&,const ApiError& error){result=error;done=true;});
        QTRY_VERIFY(done);QCOMPARE(result.kind,ApiErrorKind::Network);QVERIFY(result.outcomeUnknown);
    }
    void invalidSessionsAreRejected() {
        Fixture server;qputenv("BUDGY_API_BASE_URL",server.base());ApiClient client;
        for(const auto& data:{Fixture::session("alice",QString(64,'Z')),Fixture::session("bob")}) {
            server.handler=[data](QTcpSocket* socket,const Incoming&){Fixture::respond(socket,200,data);};
            bool done=false;QString failure;
            client.login("alice","synthetic-password",this,[&](const QJsonValue&,const QString& error){failure=error;done=true;});
            QTRY_VERIFY(done);QVERIFY(!failure.isEmpty());QVERIFY(!client.authenticated());
        }
    }
    void lateResponsesAndDestroyedPagesAreIgnored() {
        Fixture server;qputenv("BUDGY_API_BASE_URL",server.base());ApiClient client;QPointer<QTcpSocket> pending;
        server.handler=[&](QTcpSocket* socket,const Incoming& req) {
            if(req.path.contains("/transactions")) pending=socket;
            else if(req.path.endsWith("/login")) Fixture::respond(socket,200,Fixture::session(QJsonDocument::fromJson(req.body).object()["username"].toString()));
            else Fixture::respond(socket,204,{});
        };
        bool done=false;client.login("alice","synthetic-password",this,[&](const QJsonValue&,const QString&){done=true;});QTRY_VERIFY(done);
        bool delivered=false;
        client.listTransactions(50,0,this,[&](const QJsonValue&,const QString&){delivered=true;});QTRY_VERIFY(pending);
        client.logout();done=false;client.login("bob","synthetic-password",this,[&](const QJsonValue&,const QString& error){QVERIFY(error.isEmpty());done=true;});QTRY_VERIFY(done);
        Fixture::respond(pending,200,"[{\"name\":\"Alice private row\"}]");QTest::qWait(30);QVERIFY(!delivered);QCOMPARE(client.username(),QString("bob"));
        pending=nullptr;auto* page=new QObject;
        client.listTransactions(50,0,page,[&](const QJsonValue&,const QString&){delivered=true;});QTRY_VERIFY(pending);delete page;
        Fixture::respond(pending,200,"[]");QTest::qWait(30);QVERIFY(!delivered);
    }
    void updateAndDeleteTransactionUseTheRecordPath() {
        Fixture server;qputenv("BUDGY_API_BASE_URL",server.base());ApiClient client;QSignalSpy changed(&client,&ApiClient::dataChanged);
        server.handler=[](QTcpSocket* socket,const Incoming& req) {
            if(req.method=="DELETE") Fixture::respond(socket,204,{});
            else Fixture::respond(socket,200,"{\"id\":42}");
        };
        bool done=false;QString failure;
        client.updateTransaction(42,{"Groceries",QDate(2026,12,1),-2450,std::optional<qint64>(7)},this,
            [&](const QJsonValue&,const QString& error){failure=error;done=true;});
        QTRY_VERIFY(done);QVERIFY(failure.isEmpty());
        QCOMPARE(server.requests.last().method,QByteArray("PUT"));
        QCOMPARE(server.requests.last().path,QByteArray("/budgy-debug/api/transactions/42"));
        const auto body=QJsonDocument::fromJson(server.requests.last().body).object();
        QCOMPARE(body["name"].toString(),QString("Groceries"));QCOMPARE(body["date"].toString(),QString("2026-12-01"));
        QCOMPARE(body["amount_cents"].toInteger(),qint64(-2450));QCOMPARE(body["category_id"].toInteger(),qint64(7));
        done=false;
        client.deleteTransaction(42,this,[&](const QJsonValue&,const QString& error){failure=error;done=true;});
        QTRY_VERIFY(done);QVERIFY(failure.isEmpty());
        QCOMPARE(server.requests.last().method,QByteArray("DELETE"));
        QCOMPARE(server.requests.last().path,QByteArray("/budgy-debug/api/transactions/42"));
        QCOMPARE(changed.count(),2);  // both writes tell the Dashboard and Transactions pages to reload
    }
};
QTEST_GUILESS_MAIN(ApiClientTest)
#include "ApiClientTest.moc"
