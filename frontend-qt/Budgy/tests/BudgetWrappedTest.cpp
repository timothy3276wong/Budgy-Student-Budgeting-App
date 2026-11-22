#include <QtTest>
#include <QLabel>
#include <QPushButton>
#include <QPointer>
#include <QUrlQuery>
#include "HttpFixture.h"
#include "../network/ApiClient.h"
#include "../pages/BudgetWrapped.h"

class BudgetWrappedTest : public QObject {
    Q_OBJECT
    struct Pending { QPointer<QTcpSocket> socket; QString user,month; };
    Fixture server;
    QVector<Pending> pending;
    bool hold=false, loginDone=false;
    QString loginError;
    ApiClient* api=nullptr;
    static QString marker(const QString& user){return user.toUpper()+"_PRIVATE_<b>merchant</b>";}
    static QByteArray summary(const QString& user,const QString& month){
        const auto date=QDate::fromString(month+"-01",Qt::ISODate);
        QJsonArray rows;
        if(user=="alice")rows.append(QJsonObject{{"id",1},{"name",marker(user)},{"category","Groceries"},{"category_id",QJsonValue::Null},{"amount_cents",-2450},{"date",date.toString(Qt::ISODate)}});
        return QJsonDocument(QJsonObject{{"month",month},{"budget_configured",true},{"budget_cents",10000},{"categories",QJsonArray{}},{"transactions",rows},{"truncated",false}}).toJson();
    }
    void login(const QString& user){
        loginDone=false;loginError.clear();
        api->login(user,"synthetic-password",this,[this](const QJsonValue&,const QString& error){loginError=error;loginDone=true;});
    }
    static QString visibleText(QWidget& page){
        QString result;for(auto* label:page.findChildren<QLabel*>())if(label->isVisible())result+=label->text()+"\n";return result;
    }
    static void next(QWidget& page,int count){
        for(int i=0;i<count;++i)for(auto* button:page.findChildren<QPushButton*>())if(button->isVisible()&&button->text()=="Next"){button->click();break;}
    }
    void reply(int index,int status=200,const QByteArray& body=QByteArray()){
        auto entry=pending[index];QVERIFY(entry.socket);
        Fixture::respond(entry.socket,status,body.isNull()?summary(entry.user,entry.month):body);
    }
private slots:
    void initTestCase(){
        qputenv("BUDGY_API_BASE_URL",server.base());api=ApiClient::instance();
        server.handler=[this](QTcpSocket* socket,const Incoming& req){
            if(req.path.endsWith("/api/auth/login")){
                const auto user=QJsonDocument::fromJson(req.body).object()["username"].toString();
                Fixture::respond(socket,200,Fixture::session(user,QString(64,user=="alice"?'a':'b')));return;
            }
            if(req.path.contains("/api/wrapped/details?")){
                const auto user=req.headers.value("authorization").endsWith(QByteArray(64,'a'))?QString("alice"):QString("bob");
                const auto month=QUrlQuery(QUrl("http://fixture"+QString::fromUtf8(req.path))).queryItemValue("month");
                if(hold)pending.append({socket,user,month});else Fixture::respond(socket,200,summary(user,month));return;
            }
            Fixture::respond(socket,204,{});
        };
    }
    void init(){hold=false;pending.clear();api->logout();}
    void cleanup(){api->logout();for(const auto& entry:pending)if(entry.socket)entry.socket->disconnectFromHost();pending.clear();}
    void monthBoundaries(){
        QCOMPARE(BudgetWrapped::wrappedMonth(QDate(2026,1,1)),QDate(2025,12,1));
        QCOMPARE(BudgetWrapped::wrappedMonth(QDate(2026,2,27)),QDate(2026,1,1));
        QCOMPARE(BudgetWrapped::wrappedMonth(QDate(2026,2,28)),QDate(2026,2,1));
        QCOMPARE(BudgetWrapped::wrappedMonth(QDate(2028,2,28)),QDate(2028,1,1));
        QCOMPARE(BudgetWrapped::wrappedMonth(QDate(2028,2,29)),QDate(2028,2,1));
        QCOMPARE(BudgetWrapped::wrappedMonth(QDate(2026,12,31)),QDate(2026,12,1));
    }
    void sessionSwitchClearsImmediately(){
        BudgetWrapped page;page.show();QTRY_VERIFY(visibleText(page).contains("Sign in"));
        login("alice");QTRY_VERIFY(loginDone);QVERIFY(loginError.isEmpty());
        QTRY_VERIFY(visibleText(page).contains("Wrapped is here"));next(page,4);
        QVERIFY(visibleText(page).contains(marker("alice")));
        for(auto* label:page.findChildren<QLabel*>("bwHeadline"))QCOMPARE(label->textFormat(),Qt::PlainText);
        api->logout();QVERIFY(!visibleText(page).contains("ALICE_PRIVATE"));QTRY_VERIFY(visibleText(page).contains("Sign in"));
        hold=true;login("bob");QTRY_VERIFY(loginDone);QVERIFY(loginError.isEmpty());QTRY_COMPARE(pending.size(),1);
        QVERIFY(!visibleText(page).contains("ALICE_PRIVATE"));QVERIFY(visibleText(page).contains("Wrapping up"));
        reply(0);QTRY_VERIFY(visibleText(page).contains("No spending recorded"));QVERIFY(!visibleText(page).contains("ALICE_PRIVATE"));
    }
    void newerResponsesAndErrorsClearOldData(){
        login("alice");QTRY_VERIFY(loginDone);QVERIFY(loginError.isEmpty());BudgetWrapped page;page.show();
        QTRY_VERIFY(visibleText(page).contains("Wrapped is here"));next(page,4);QVERIFY(visibleText(page).contains("ALICE_PRIVATE"));
        hold=true;page.load(2026,8);page.load(2026,9);QTRY_COMPARE(pending.size(),2);
        QVERIFY(!visibleText(page).contains("ALICE_PRIVATE"));QVERIFY(visibleText(page).contains("Wrapping up"));
        reply(1);QTRY_VERIFY(visibleText(page).contains("September"));QTRY_VERIFY(visibleText(page).contains("Wrapped is here"));
        reply(0);QTest::qWait(50);QVERIFY(visibleText(page).contains("September"));QVERIFY(!visibleText(page).contains("August"));
        page.load(2026,10);QTRY_COMPARE(pending.size(),3);reply(2,500,"{\"error\":\"fixture-unavailable\"}");
        QTRY_VERIFY(visibleText(page).contains("Couldn't load"));QVERIFY(!visibleText(page).contains("ALICE_PRIVATE"));
        page.load(2026,10);QTRY_COMPARE(pending.size(),4);reply(3,200,"{");
        QTRY_VERIFY(visibleText(page).contains("Couldn't load"));QVERIFY(!visibleText(page).contains("ALICE_PRIVATE"));
        page.load(2026,10);QTRY_COMPARE(pending.size(),5);reply(4,401,"{\"error\":\"Session expired\"}");
        QTRY_VERIFY(!api->authenticated());QTRY_VERIFY(visibleText(page).contains("Sign in"));QVERIFY(!visibleText(page).contains("ALICE_PRIVATE"));
    }
    void partialMonthIsNotPresentedAsComplete(){
        login("alice");QTRY_VERIFY(loginDone);QVERIFY(loginError.isEmpty());hold=true;BudgetWrapped page;page.show();
        QTRY_COMPARE(pending.size(),1);
        auto payload=QJsonDocument::fromJson(summary("alice",pending[0].month)).object();payload["truncated"]=true;
        reply(0,200,QJsonDocument(payload).toJson());
        QTRY_VERIFY(visibleText(page).contains("Month too large"));QVERIFY(!visibleText(page).contains("within every limit"));
        QVERIFY(!visibleText(page).contains("Wrapped is here"));
    }
    void logoutDiscardsPendingReply(){
        login("alice");QTRY_VERIFY(loginDone);QVERIFY(loginError.isEmpty());hold=true;BudgetWrapped page;page.show();
        QTRY_COMPARE(pending.size(),1);api->logout();QTRY_VERIFY(visibleText(page).contains("Sign in"));reply(0);
        QTest::qWait(50);QTRY_VERIFY(visibleText(page).contains("Sign in"));QVERIFY(!visibleText(page).contains("ALICE_PRIVATE"));
    }
};
QTEST_MAIN(BudgetWrappedTest)
#include "BudgetWrappedTest.moc"
