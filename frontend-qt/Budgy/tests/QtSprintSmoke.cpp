#include <QtTest>
#include <QDialog>
#include <QComboBox>
#include <QInputDialog>
#include <QDialogButtonBox>
#include <QDateEdit>
#include <QScrollArea>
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
#include "../pages/StudentHub.h"
#include "../pages/FriendsDebt.h"
#include "../pages/BudgetWrapped.h"
#include "../components/ProfileMenu.h"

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
            call("POST","api/auth/register",{{"username",user},{"password",password},{"email",user+"@example.test"}});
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
        QCOMPARE(api->username(),alice);QCOMPARE(api->role(),QString("user"));QCOMPARE(api->email(),alice+"@example.test");
        auto* transactions=window.findChild<Transactions*>();QVERIFY(transactions);
        auto hasTransactionName=[&](const QString& name){for(auto* label:transactions->findChildren<QLabel*>("txName"))if(label->isVisible()&&label->text()==name)return true;return false;};
        auto emptyTransactions=[&]{for(auto* label:transactions->findChildren<QLabel*>("txEmpty"))if(label->isVisible())return true;return false;};
        auto* status=transactions->findChild<QLabel*>("backendStatus");QVERIFY(status);
        QTRY_VERIFY_WITH_TIMEOUT(status->text().startsWith("Live backend"),20000);
        QVERIFY(transactions->isVisible());QTRY_VERIFY_WITH_TIMEOUT(emptyTransactions(),20000);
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
            QLineEdit* name=nullptr;QLineEdit* amount=nullptr;
            for(auto* input:modal->findChildren<QLineEdit*>()){if(input->property("transactionInput")=="name")name=input;if(input->property("transactionInput")=="amount")amount=input;}
            auto* submit=modal->findChild<QPushButton*>("modalAddBtn");
            if(!name || !amount || !submit) return;
            QComboBox* category=nullptr;for(auto* input:modal->findChildren<QComboBox*>())if(input->property("transactionInput")=="category")category=input;
            if(!category || category->findText("Groceries")<0) return;
            category->setCurrentText("Groceries");
            filled=true;name->setText("Sprint demo groceries");amount->setText("24.50");submit->click();
        });
        timer.start();
        QTimer::singleShot(20000,this,[]{if(auto* modal=qobject_cast<QDialog*>(QApplication::activeModalWidget())) modal->reject();});
        QMetaObject::invokeMethod(transactions,"onOpenAddModal");timer.stop();QVERIFY(filled);
        QTRY_VERIFY_WITH_TIMEOUT(hasTransactionName("Sprint demo groceries"),20000);
        QTRY_VERIFY_WITH_TIMEOUT(([&]{for(auto* label:transactions->findChildren<QLabel*>("txAmountNeg"))if(label->isVisible()&&label->text()=="-$24.50")return true;return false;})(),20000);
        // The updated main UI's category selector must persist a PATCH, not only recolor locally.
        for(const QString name:{QString("Uncategorized"),QString("Groceries")}){
            QComboBox* category=nullptr;
            QTRY_VERIFY_WITH_TIMEOUT(([&]{for(auto* c:transactions->findChildren<QComboBox*>())if(c->isVisible()&&c->isEnabled()&&c->property("transactionId").isValid()){category=c;return true;}return false;})(),20000);
            const int index=category->findText(name);QVERIFY(index>=0);category->setCurrentIndex(index);QMetaObject::invokeMethod(category,"activated",Q_ARG(int,index));
            QTRY_VERIFY_WITH_TIMEOUT(status->text().startsWith("Live backend"),20000);
            call("GET","api/transactions",{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
            const auto selected=result.toArray()[0].toObject()["category_id"];
            if(name=="Uncategorized")QVERIFY(selected.isNull());else QCOMPARE(selected.toInteger(),categoryId);
        }
        auto* dashboard=window.findChild<Dashboard*>();QVERIFY(dashboard);
        QLabel* expenses=nullptr;for(auto* label:dashboard->findChildren<QLabel*>()) if(label->property("financeMetric").toString()=="expenses") expenses=label;QVERIFY(expenses);
        QTRY_COMPARE_WITH_TIMEOUT(expenses->text(),QString("$24.50"),20000);
        auto* layout=window.findChild<Layout*>();QVERIFY(layout);
        layout->showPage("budget-goals");
        auto* budgets=window.findChild<BudgetGoals*>();QVERIFY(budgets);
        QTRY_VERIFY_WITH_TIMEOUT(budgets->findChild<QLabel*>("budgetBackendStatus")->text().startsWith("No monthly"),20000);
        // Exercise Yash's Add Category form, including its saved monthly limit.
        bool categoryFilled=false;QTimer categoryTimer;categoryTimer.setInterval(30);
        connect(&categoryTimer,&QTimer::timeout,this,[&]{
            auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog || categoryFilled)return;
            auto* name=dialog->findChild<QLineEdit*>("newCategoryName");auto* limit=dialog->findChild<QDoubleSpinBox*>("newCategoryLimit");auto* spent=dialog->findChild<QDoubleSpinBox*>("newCategorySpent");auto* buttons=dialog->findChild<QDialogButtonBox*>();
            if(!name || !limit || !spent || !buttons)return;
            categoryFilled=true;name->setText("Transport");limit->setValue(25);spent->setValue(0);buttons->button(QDialogButtonBox::Ok)->click();
        });
        QPushButton* addCategory=nullptr;for(auto* button:budgets->findChildren<QPushButton*>())if(button->text()=="Add Category" && button->isVisible())addCategory=button;
        QVERIFY(addCategory);categoryTimer.start();addCategory->click();categoryTimer.stop();QVERIFY(categoryFilled);
        QTRY_VERIFY_WITH_TIMEOUT(([&]{for(auto* label:budgets->findChildren<QLabel*>())if(label->isVisible() && label->text()=="Transport")return true;return false;})(),20000);
        // Exercise Yash's real Edit Budget dialog (monthly + category limits).
        bool budgetFilled=false;QTimer budgetTimer;budgetTimer.setInterval(30);
        connect(&budgetTimer,&QTimer::timeout,this,[&]{
            auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog || budgetFilled)return;
            auto* monthly=dialog->findChild<QDoubleSpinBox*>("monthlyBudgetInput");auto* buttons=dialog->findChild<QDialogButtonBox*>();
            if(!monthly || !buttons)return;
            budgetFilled=true;monthly->setValue(100.00);buttons->button(QDialogButtonBox::Save)->click();
        });
        QPushButton* edit=nullptr;for(auto* button:budgets->findChildren<QPushButton*>())if(button->text()=="Edit Budget" && button->isVisible())edit=button;
        QVERIFY(edit);budgetTimer.start();edit->click();budgetTimer.stop();QVERIFY(budgetFilled);
        QTRY_VERIFY_WITH_TIMEOUT(budgets->findChild<QLabel*>("bgTotal")->text().contains("$100.00"),20000);
        call("GET","api/finance?month="+QDate::currentDate().toString("yyyy-MM"),{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QCOMPARE(result.toObject()["budget_cents"].toInteger(),qint64(10000));
        QCOMPARE(result.toObject()["categories"].toArray()[0].toObject()["spent_cents"].toInteger(),qint64(2450));
        // Exercise Megan's Create Goal and Edit Goal dialogs through the deployed API contract.
        bool goalFilled=false;QTimer goalTimer;goalTimer.setInterval(30);
        connect(&goalTimer,&QTimer::timeout,this,[&]{
            auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog || goalFilled)return;
            auto* amount=dialog->findChild<QDoubleSpinBox*>("newGoalAmount");auto* buttons=dialog->findChild<QDialogButtonBox*>();
            if(!amount || !buttons)return;
            goalFilled=true;amount->setValue(500);buttons->button(QDialogButtonBox::Ok)->click();
        });
        QPushButton* addGoal=nullptr;for(auto* button:budgets->findChildren<QPushButton*>())if(button->text()=="Add Goal" && button->isVisible())addGoal=button;
        QVERIFY(addGoal);goalTimer.start();addGoal->click();goalTimer.stop();QVERIFY(goalFilled);
        qint64 goalId=0;
        QTRY_VERIFY_WITH_TIMEOUT(([&]{for(auto* button:budgets->findChildren<QPushButton*>("goalEditButton"))if(button->isVisible()){goalId=button->property("goalId").toLongLong();return goalId>0;}return false;})(),20000);
        bool editGoalFilled=false;QTimer editGoalTimer;editGoalTimer.setInterval(30);
        connect(&editGoalTimer,&QTimer::timeout,this,[&]{
            auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());if(!dialog || editGoalFilled)return;
            auto* saved=dialog->findChild<QDoubleSpinBox*>("editGoalSaved");auto* target=dialog->findChild<QDoubleSpinBox*>("editGoalTarget");auto* buttons=dialog->findChild<QDialogButtonBox*>();
            if(!saved || !target || !buttons)return;
            editGoalFilled=true;saved->setValue(120);target->setValue(600);buttons->button(QDialogButtonBox::Save)->click();
        });
        QPushButton* editGoal=nullptr;for(auto* button:budgets->findChildren<QPushButton*>("goalEditButton"))if(button->isVisible())editGoal=button;
        QVERIFY(editGoal);editGoalTimer.start();editGoal->click();editGoalTimer.stop();QVERIFY(editGoalFilled);
        QTRY_VERIFY_WITH_TIMEOUT(([&]{for(auto* label:budgets->findChildren<QLabel*>())if(label->isVisible() && label->text().contains("Saved $120.00 of $600.00"))return true;return false;})(),20000);
        auto goalScreenshot=qEnvironmentVariable("BUDGY_GOAL_SCREENSHOT");
        if(!goalScreenshot.isEmpty()){
            for(auto* button:budgets->findChildren<QPushButton*>("goalEditButton"))if(button->isVisible())budgets->findChild<QScrollArea*>()->ensureWidgetVisible(button);
            QVERIFY(window.grab().save(goalScreenshot));
        }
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
        QTRY_VERIFY_WITH_TIMEOUT(emptyTransactions(),20000);
        QTRY_COMPARE_WITH_TIMEOUT(expenses->text(),QString("$0.00"),20000);
        call("GET",QString("api/transactions/%1").arg(id),{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);
        QVERIFY(!failure.isEmpty());
        api->logout();username->setText(alice);secret->setText(password);QMetaObject::invokeMethod(login,"handleLogin");
        QTRY_COMPARE_WITH_TIMEOUT(api->username(),alice,20000);
        QTRY_VERIFY_WITH_TIMEOUT(hasTransactionName("Sprint demo groceries"),20000);
        QTRY_COMPARE_WITH_TIMEOUT(expenses->text(),QString("$24.50"),20000);
        call("GET","api/finance?month="+QDate::currentDate().toString("yyyy-MM"),{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QCOMPARE(result.toObject()["budget_cents"].toInteger(),qint64(10000));
        call("GET",QString("api/goals/%1").arg(goalId),{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());QCOMPARE(result.toObject()["current_cents"].toInteger(),qint64(12000));
        call("DELETE",QString("api/goals/%1").arg(goalId),{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        call("DELETE",QString("api/transactions/%1").arg(id),{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        call("POST","api/auth/logout",{});QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        api->logout();
        qInfo("PASS: team Qt pages, real budgets and goal dialogs, persistence, ownership and admin denial.");
    }
    void newTeamPages(){
        auto* api=ApiClient::instance();const auto suffix=QUuid::createUuid().toString(QUuid::Id128).left(12);
        const auto alice="pages_alice_"+suffix,bob="pages_bob_"+suffix,password="Synthetic-only-"+suffix;
        bool done=false;QString failure;QJsonValue result;
        auto finished=[&](const QJsonValue& v,const QString& e){result=v;failure=e;done=true;};
        for(const auto& user:{alice,bob}){done=false;api->registerAccount(user,password,"",this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY2(failure.isEmpty(),qPrintable(failure));}
        Budgy window;window.show();
        auto* login=window.findChild<Login*>();QVERIFY(login);
        login->findChild<QLineEdit*>("loginUsername")->setText(alice);login->findChild<QLineEdit*>("loginPassword")->setText(password);
        QMetaObject::invokeMethod(login,"handleLogin");QTRY_COMPARE_WITH_TIMEOUT(api->username(),alice,20000);
        auto* layout=window.findChild<Layout*>();QVERIFY(layout);layout->showPage("student-hub");
        auto* student=window.findChild<StudentHub*>();QVERIFY(student);
        auto* status=student->findChild<QLabel*>("studentBackendStatus");
        auto* save=student->findChild<QPushButton*>("studentSaveButton");QVERIFY(status);QVERIFY(save);
        QTRY_COMPARE_WITH_TIMEOUT(status->text(),QString("Saved on server"),20000);
        // Use the real teammate academic-year input dialog.
        QTimer yearTimer;yearTimer.setInterval(20);bool yearFilled=false;
        connect(&yearTimer,&QTimer::timeout,this,[&]{if(auto* dialog=qobject_cast<QInputDialog*>(QApplication::activeModalWidget())){yearFilled=true;dialog->setIntValue(2026);dialog->accept();}});
        auto* year=student->findChild<QComboBox*>("studentYearSelector");QVERIFY(year);
        yearTimer.start();year->setCurrentIndex(year->count()-1);yearTimer.stop();QVERIFY(yearFilled);
        QTRY_VERIFY_WITH_TIMEOUT(student->findChild<QComboBox*>("studentSemesterSelector")!=nullptr,10000);
        QTimer termTimer;termTimer.setInterval(20);bool termFilled=false;
        connect(&termTimer,&QTimer::timeout,this,[&]{if(auto* dialog=qobject_cast<QInputDialog*>(QApplication::activeModalWidget())){termFilled=true;dialog->setTextValue("Fall");dialog->accept();}});
        auto* term=student->findChild<QComboBox*>("studentSemesterSelector");QVERIFY(term);
        termTimer.start();term->setCurrentIndex(term->count()-1);termTimer.stop();QVERIFY(termFilled);
        QPushButton* addCourse=nullptr;
        QTRY_VERIFY_WITH_TIMEOUT(([&]{for(auto* b:student->findChildren<QPushButton*>())if(b->isVisible()&&b->text()=="+ Add a course row"){addCourse=b;return true;}return false;})(),10000);
        addCourse->click();
        QTableWidget* courses=nullptr;for(auto* t:student->findChildren<QTableWidget*>())if(t->property("studentSection")=="courses")courses=t;
        QVERIFY(courses);QCOMPARE(courses->rowCount(),1);
        courses->item(0,0)->setText("ELEC376");courses->item(0,1)->setText("Software");courses->item(0,2)->setText("3.5");courses->item(0,3)->setText("2500.00");
        save->setFocus();save->click();QTRY_COMPARE_WITH_TIMEOUT(status->text(),QString("Saved on server"),20000);
        done=false;api->getStudentHub(this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        auto plan=result.toObject();QCOMPARE(plan["revision"].toInteger(),qint64(1));
        QCOMPARE(plan["years"].toArray()[0].toObject()["semesters"].toArray()[0].toObject()["courses"].toArray()[0].toObject()["tuition_cents"].toInteger(),qint64(250000));
        // Invalid input stays editable rather than discarding the local plan.
        courses->item(0,3)->setText("invalid");save->click();
        QTRY_VERIFY_WITH_TIMEOUT(status->text().contains("Invalid"),20000);QVERIFY(save->isEnabled());
        courses->item(0,3)->setText("2500.00");
        auto* dashboard=window.findChild<Dashboard*>();QVERIFY(dashboard);
        QTRY_COMPARE_WITH_TIMEOUT(dashboard->findChild<QLabel*>("dashboardTuitionValue")->text(),QString("$2500.00"),20000);
        QTRY_COMPARE_WITH_TIMEOUT(dashboard->findChild<QLabel*>("dashboardGapValue")->text(),QString("Remaining gap: $2500.00"),20000);
        // Another device saves: the stale UI must show a conflict, not overwrite it.
        done=false;api->saveStudentHub(plan["years"].toArray(),1,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        save->click();QTRY_VERIFY_WITH_TIMEOUT(status->text().contains("another device"),20000);QVERIFY(!save->isEnabled());
        auto* reload=student->findChild<QPushButton*>("studentReloadButton");QVERIFY(reload);reload->click();QTRY_COMPARE_WITH_TIMEOUT(status->text(),QString("Saved on server"),20000);
        layout->showPage("friends-debt");auto* debts=window.findChild<FriendsDebt*>();QVERIFY(debts);
        auto* debtStatus=debts->findChild<QLabel*>("debtBackendStatus");QVERIFY(debtStatus);
        QTRY_COMPARE_WITH_TIMEOUT(debtStatus->text(),QString("Saved on server"),20000);
        QTimer debtTimer;debtTimer.setInterval(20);bool debtFilled=false;
        connect(&debtTimer,&QTimer::timeout,this,[&]{auto* dialog=qobject_cast<AddDebtModal*>(QApplication::activeModalWidget());if(!dialog||debtFilled)return;
            QLineEdit* name=nullptr;QLineEdit* amount=nullptr;
            for(auto* input:dialog->findChildren<QLineEdit*>()){if(input->property("debtInput")=="friend")name=input;if(input->property("debtInput")=="amount")amount=input;}
            if(!name||!amount)return;
            debtFilled=true;name->setText("Meeting friend");amount->setText("24.50");QMetaObject::invokeMethod(dialog,"handleSubmit");});
        auto* addDebt=debts->findChild<QPushButton*>("dbAddBtn");QVERIFY(addDebt);debtTimer.start();addDebt->click();debtTimer.stop();QVERIFY(debtFilled);
        QTRY_COMPARE_WITH_TIMEOUT(debtStatus->text(),QString("Saved on server"),20000);
        done=false;api->listDebts(100,0,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());QCOMPARE(result.toArray().size(),1);
        const auto debtId=result.toArray()[0].toObject()["id"].toInteger();QCOMPARE(result.toArray()[0].toObject()["amount_cents"].toInteger(),qint64(2450));
        api->logout();QTRY_COMPARE_WITH_TIMEOUT(student->findChild<QComboBox*>("studentYearSelector")->count(),2,10000);QVERIFY(debts->findChildren<QPushButton*>("dbDelBtn").isEmpty());
        done=false;api->login(bob,password,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(status->text(),QString("Saved on server"),20000);QCOMPARE(student->findChild<QComboBox*>("studentYearSelector")->count(),2);
        QTRY_COMPARE_WITH_TIMEOUT(debtStatus->text(),QString("Saved on server"),20000);QVERIFY(debts->findChildren<QPushButton*>("dbDelBtn").isEmpty());
        api->logout();done=false;api->login(alice,password,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(status->text(),QString("Saved on server"),20000);QCOMPARE(student->findChild<QComboBox*>("studentYearSelector")->count(),3);
        QTRY_COMPARE_WITH_TIMEOUT(debtStatus->text(),QString("Saved on server"),20000);QCOMPARE(debts->findChildren<QPushButton*>("dbDelBtn").size(),1);
        done=false;api->deleteDebt(debtId,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());api->logout();
        qInfo("PASS: real Student Hub and Friends & Debts forms, cents, conflict handling, invalid input recovery, relogin persistence and account switching.");
    }

    void wrappedWorkflow(){
        auto* api=ApiClient::instance();const auto suffix=QUuid::createUuid().toString(QUuid::Id128).left(12);
        const auto alice="wrapped_alice_"+suffix,bob="wrapped_bob_"+suffix,password="Synthetic-only-"+suffix;
        bool done=false;QString failure;QJsonValue result;
        auto finished=[&](const QJsonValue& value,const QString& error){result=value;failure=error;done=true;};
        for(const auto& user:{alice,bob}){done=false;api->registerAccount(user,password,"",this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());}
        done=false;api->login(alice,password,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        const auto month=BudgetWrapped::wrappedMonth();
        done=false;api->createTransaction({"Wrapped test merchant",month,-2450,std::nullopt},this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        done=false;api->createTransaction({"Wrapped income excluded",month,99000,std::nullopt},this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        BudgetWrapped page;page.show();
        auto text=[&]{QString value;for(auto* label:page.findChildren<QLabel*>())if(label->isVisible())value+=label->text()+"\n";return value;};
        QTRY_VERIFY_WITH_TIMEOUT(text().contains("Wrapped is here"),20000);
        auto advance=[&]{for(auto* b:page.findChildren<QPushButton*>())if(b->isVisible()&&b->text()=="Next"){b->click();return;}};
        advance();QVERIFY(text().contains("$24.50"));
        done=false;api->createTransaction({"Wrapped second merchant",month,-100,std::nullopt},this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(text().contains("Wrapped is here"),20000);advance();QVERIFY(text().contains("$25.50"));
        // Navigation and explicit Refresh both use the real backend.
        for(int i=0;i<5;++i){advance();}
        QVERIFY(text().contains("No budget limits set"));
        auto* refresh=page.findChild<QPushButton*>("bwRefreshButton");QVERIFY(refresh);refresh->click();
        QTRY_VERIFY_WITH_TIMEOUT(text().contains("Wrapped is here"),20000);
        api->logout();QVERIFY(!text().contains("$25.50"));QTRY_VERIFY(text().contains("Sign in"));
        done=false;api->login(bob,password,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QTRY_VERIFY_WITH_TIMEOUT(text().contains("No spending recorded"),20000);QVERIFY(!text().contains("Wrapped test merchant"));
        api->logout();
        qInfo("PASS: Wrapped real backend, signed cents, correct month, refresh, updates, no-limit wording and account isolation.");
    }

    void serverProfilePicture(){
        auto* api=ApiClient::instance();const auto suffix=QUuid::createUuid().toString(QUuid::Id128).left(12);
        const auto alice="avatar_alice_"+suffix,bob="avatar_bob_"+suffix,password="Synthetic-only-"+suffix;
        bool done=false;QString failure;QJsonValue result;
        auto finished=[&](const QJsonValue& value,const QString& error){result=value;failure=error;done=true;};
        for(const auto& user:{alice,bob}){done=false;api->registerAccount(user,password,"",this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());}
        ProfileMenu menu;
        auto* status=menu.findChild<QLabel*>("profileBackendStatus");QVERIFY(status);
        done=false;api->login(alice,password,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(status->text(),QString("Profile loaded from server"),20000);QVERIFY(menu.profilePicture().isNull());
        QImage red(16,16,QImage::Format_RGBA8888);red.fill(QColor(Qt::red));menu.setProfilePicture(red);
        QTRY_COMPARE_WITH_TIMEOUT(status->text(),QString("Profile picture saved on server"),20000);QVERIFY(!menu.profilePicture().isNull());
        QCOMPARE(menu.profilePicture().toImage().pixelColor(0,0),QColor(Qt::red));
        done=false;api->getAvatar(this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());const auto saved=result;
        QCOMPARE(saved.toObject()["avatar"].toObject()["width"].toInt(),96);
        // A separate client has no local picture/settings to rely on.
        ApiClient secondDevice;done=false;secondDevice.login(alice,password,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        done=false;secondDevice.getAvatar(this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());QCOMPARE(result,saved);
        api->logout();QVERIFY(menu.profilePicture().isNull());
        done=false;api->login(bob,password,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(status->text(),QString("Profile loaded from server"),20000);QVERIFY(menu.profilePicture().isNull());
        api->logout();done=false;api->login(alice,password,this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());
        QTRY_COMPARE_WITH_TIMEOUT(status->text(),QString("Profile loaded from server"),20000);QVERIFY(!menu.profilePicture().isNull());
        QCOMPARE(menu.profilePicture().toImage().pixelColor(0,0),QColor(Qt::red));
        QMetaObject::invokeMethod(&menu,"removeProfilePicture");QTRY_COMPARE_WITH_TIMEOUT(status->text(),QString("Profile picture removed on server"),20000);QVERIFY(menu.profilePicture().isNull());
        done=false;secondDevice.getAvatar(this,finished);QTRY_VERIFY_WITH_TIMEOUT(done,20000);QVERIFY(failure.isEmpty());QVERIFY(result.toObject()["avatar"].isNull());
        secondDevice.logout();api->logout();
        qInfo("PASS: actual profile upload path, server readback, separate client, relogin, account isolation and deletion; no local avatar files.");
    }

};
QTEST_MAIN(QtSprintSmoke)
#include "QtSprintSmoke.moc"
