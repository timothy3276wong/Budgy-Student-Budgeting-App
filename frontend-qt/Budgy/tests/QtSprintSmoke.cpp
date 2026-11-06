#include <QtTest>
#include <QDialog>
#include <QComboBox>
#include <QInputDialog>
#include "../pages/Dashboard.h"
#include "../pages/BudgetGoals.h"
#include "../components/Layout.h"
#include <QDoubleSpinBox>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QUuid>
#include "../budgy.h"
#include "../network/ApiClient.h"
#include "../pages/Login.h"
#include "../pages/Transactions.h"

class QtSprintSmoke:public QObject {
    Q_OBJECT
private slots:
    void actualWidgetsAndApi() {
        ApiClient* api=ApiClient::instance();
        const auto suffix=QUuid::createUuid().toString(QUuid::Id128).left(12);
        const QString alice="qt_alice_"+suffix,bob="qt_bob_"+suffix,password="Synthetic-only-"+suffix;
        bool done=false;QString failure;QJsonValue result;
        auto call=[&](const QByteArray& method,const QString& path,const QJsonObject& body) {
            done=false;failure.clear();result={};
            api->request(method,path,body,this,[&](const QJsonValue& value,const QString& error){result=value;failure=error;done=true;});
        };
        for(const auto& user:{alice,bob}) {
            call("POST","api/auth/register",{{"username",user},{"password",password}});
            QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY2(failure.isEmpty(),qPrintable(failure));
        }
        Budgy window;window.show();
        auto* login=window.findChild<Login*>();QVERIFY(login);
        auto* username=login->findChild<QLineEdit*>("loginUsername");
        auto* secret=login->findChild<QLineEdit*>("loginPassword");QVERIFY(username);QVERIFY(secret);
        username->setText(alice);secret->setText("wrong-password");
        QMetaObject::invokeMethod(login,"handleLogin");
        QTRY_VERIFY_WITH_TIMEOUT(secret->text().isEmpty(),20000);
        QVERIFY(!api->authenticated());QVERIFY(login->isVisible());
        secret->setText(password);QMetaObject::invokeMethod(login,"handleLogin");
        QTRY_VERIFY_WITH_TIMEOUT(api->authenticated(),20000);
        QCOMPARE(api->username(),alice);QCOMPARE(api->role(),QString("user"));
        auto* transactions=window.findChild<Transactions*>();QVERIFY(transactions);
        auto* table=transactions->findChild<QTableWidget*>("txTable");QVERIFY(table);
        auto* status=transactions->findChild<QLabel*>("backendStatus");QVERIFY(status);
        QTRY_VERIFY_WITH_TIMEOUT(status->text().startsWith("Live backend"),20000);
        QVERIFY(transactions->isVisible());QCOMPARE(table->item(0,0)->text(),QString("No transactions found."));
        call("POST","api/categories",{{"name","Groceries"}});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        auto categoryId=result.toObject()["id"].toInteger();
        QTRY_VERIFY_WITH_TIMEOUT(status->text().startsWith("Live backend"),20000);
        QTest::qWait(250);
        // A caller can bypass UI validation: the server must still reject invalid data.
        done=false;failure.clear();
        api->createTransaction({"Invalid SDK date",QDate(),-100,std::nullopt},this,
            [&](const QJsonValue&,const QString& error){failure=error;done=true;});
        QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(!failure.isEmpty());
        // Exercise the real modal and its connected Add slot within Qt's event loop.
        bool filled=false;
        QTimer timer;timer.setInterval(20);
        connect(&timer,&QTimer::timeout,this,[&] {
            auto* modal=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!modal || filled) return;
            auto* name=modal->findChild<QLineEdit*>("newTransactionName");
            auto* amount=modal->findChild<QDoubleSpinBox*>("newTransactionAmount");
            auto* submit=modal->findChild<QPushButton*>("txAddButton");
            if(!name || !amount || !submit) return;
            auto* category=modal->findChild<QComboBox*>("newTransactionCategory");
            if(!category || category->findText("Groceries")<0) return;
            category->setCurrentText("Groceries");
            filled=true;name->setText("Sprint demo groceries");amount->setValue(24.50);submit->click();
        });
        timer.start();
        QTimer::singleShot(20000,this,[]{if(auto* modal=qobject_cast<QDialog*>(QApplication::activeModalWidget())) modal->reject();});
        QMetaObject::invokeMethod(transactions,"openAddTransaction");timer.stop();QVERIFY(filled);
        QTRY_VERIFY_WITH_TIMEOUT(table->item(0,0)->text()=="Sprint demo groceries",20000);
        QCOMPARE(table->item(0,3)->text(),QString("-$24.50"));
        auto* dashboard=window.findChild<Dashboard*>();QVERIFY(dashboard);
        QLabel* expenses=nullptr;for(auto* label:dashboard->findChildren<QLabel*>()) if(label->property("financeMetric").toString()=="expenses") expenses=label;QVERIFY(expenses);
        QTRY_COMPARE_WITH_TIMEOUT(expenses->text(),QString("$24.50"),20000);
        auto* layout=window.findChild<Layout*>();QVERIFY(layout);
        layout->showPage("budget-goals");
        auto* budgets=window.findChild<BudgetGoals*>();QVERIFY(budgets);
        QTRY_VERIFY_WITH_TIMEOUT(budgets->findChild<QLabel*>("budgetBackendStatus")->text().startsWith("No monthly"),20000);
        // Exercise the team's Edit Budget button and both real dialogs.
        int budgetStep=0;QTimer budgetTimer;budgetTimer.setInterval(30);
        connect(&budgetTimer,&QTimer::timeout,this,[&] {
            auto* dialog=qobject_cast<QInputDialog*>(QApplication::activeModalWidget());if(!dialog) return;
            if(budgetStep==0) {++budgetStep;dialog->setTextValue("Monthly total");dialog->accept();}
            else if(budgetStep==1 && dialog->inputMode()==QInputDialog::DoubleInput) {++budgetStep;dialog->setDoubleValue(100.00);dialog->accept();}
        });
        QPushButton* edit=nullptr;for(auto* button:budgets->findChildren<QPushButton*>()) if(button->text()=="Edit Budget") edit=button;
        QVERIFY(edit);budgetTimer.start();edit->click();budgetTimer.stop();QCOMPARE(budgetStep,2);
        QTRY_VERIFY_WITH_TIMEOUT(budgets->findChild<QLabel*>("bgTotal")->text().contains("$100.00"),20000);
        call("GET","api/finance?month="+QDate::currentDate().toString("yyyy-MM"),{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QCOMPARE(result.toObject()["budget_cents"].toInteger(),qint64(10000));
        QCOMPARE(result.toObject()["categories"].toArray()[0].toObject()["spent_cents"].toInteger(),qint64(2450));
        layout->showPage("dashboard");
        QTRY_VERIFY_WITH_TIMEOUT(dashboard->findChild<QLabel*>("dashboardBackendStatus")->text().startsWith("Live backend"),20000);
        auto dashboardScreenshot=qEnvironmentVariable("BUDGY_DASHBOARD_SCREENSHOT");
        if(!dashboardScreenshot.isEmpty()) QVERIFY(window.grab().save(dashboardScreenshot));
        layout->showPage("transactions");
        auto screenshot=qEnvironmentVariable("BUDGY_QT_SCREENSHOT");
        if(!screenshot.isEmpty()) QVERIFY(window.grab().save(screenshot));
        call("GET","api/transactions",{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QCOMPARE(result.toArray().size(),1);auto id=result.toArray()[0].toObject()["id"].toInteger();
        QCOMPARE(result.toArray()[0].toObject()["category_id"].toInteger(),categoryId);
        call("GET","api/admin/users",{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.contains("Administrator"));
        // Revoke first session, then sign into a different account through the same widgets.
        call("POST","api/auth/logout",{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        api->logout();QVERIFY(login->isVisible());
        username->setText(bob);secret->setText(password);QMetaObject::invokeMethod(login,"handleLogin");
        QTRY_COMPARE_WITH_TIMEOUT(api->username(),bob,20000);
        QTRY_VERIFY_WITH_TIMEOUT(status->text().contains(bob) && status->text().startsWith("Live backend"),20000);
        QCOMPARE(table->item(0,0)->text(),QString("No transactions found."));
        QTRY_COMPARE_WITH_TIMEOUT(expenses->text(),QString("$0.00"),20000);
        call("GET",QString("api/transactions/%1").arg(id),{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);
        QVERIFY(!failure.isEmpty());
        api->logout();username->setText(alice);secret->setText(password);QMetaObject::invokeMethod(login,"handleLogin");
        QTRY_COMPARE_WITH_TIMEOUT(api->username(),alice,20000);
        QTRY_VERIFY_WITH_TIMEOUT(table->item(0,0)->text()=="Sprint demo groceries",20000);
        QTRY_COMPARE_WITH_TIMEOUT(expenses->text(),QString("$24.50"),20000);
        call("GET","api/finance?month="+QDate::currentDate().toString("yyyy-MM"),{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QCOMPARE(result.toObject()["budget_cents"].toInteger(),qint64(10000));
        call("DELETE",QString("api/transactions/%1").arg(id),{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        call("POST","api/auth/logout",{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        api->logout();
        qInfo("PASS: actual Qt login, Add dialog, API cents, logout, re-login persistence, two-account isolation and admin denial.");
    }
};
QTEST_MAIN(QtSprintSmoke)
#include "QtSprintSmoke.moc"
