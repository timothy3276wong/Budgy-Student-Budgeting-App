#include "../../frontend-qt/Budgy/network/ApiClient.h"
#include <QtWidgets>
#include <QJsonArray>
#include <cmath>
#include <iostream>

// A small new client feature, using exactly the SDK used by the team's real Qt app.
class Demo : public QWidget {
    QLineEdit* name;
    QDoubleSpinBox* amount;
    QPushButton* run;
    QLabel* status;
    QTextEdit* evidence;
    QLabel* code;
    ApiClient* api=ApiClient::instance();
    QString alice,bob,password;
    TransactionDraft draft;
    qint64 id=0;
    int step=0;
    bool automatic=false;
public:
    explicit Demo(bool autoRun):automatic(autoRun) {
        setWindowTitle("Budgy | Build a feature with our middleware");resize(1120,920);
        auto* layout=new QVBoxLayout(this);layout->setContentsMargins(28,24,28,24);layout->setSpacing(18);
        auto* title=new QLabel("One new feature. One C++ call. A real server.");title->setObjectName("title");layout->addWidget(title);
        auto* intro=new QLabel("Demo: add an expense using the same C++ client and backend as our team's Qt app.");intro->setWordWrap(true);layout->addWidget(intro);
        auto* endpoint=new QLabel("Connected to: "+api->baseUrl());endpoint->setTextFormat(Qt::PlainText);layout->addWidget(endpoint);
        auto* columns=new QHBoxLayout;columns->setSpacing(18);layout->addLayout(columns);
        auto* formBox=new QGroupBox("1  Build the frontend feature");auto* form=new QFormLayout(formBox);
        name=new QLineEdit("Sprint groceries");name->setMaxLength(100);form->addRow("Expense",name);
        amount=new QDoubleSpinBox;amount->setRange(.01,1000000);amount->setDecimals(2);amount->setPrefix("$ ");amount->setValue(24.50);form->addRow("Amount",amount);
        auto* help=new QLabel("Enter an expense and click below.\nFresh test accounts are created automatically.");help->setWordWrap(true);form->addRow(help);
        run=new QPushButton("Run live demo");run->setMinimumHeight(46);form->addRow(run);columns->addWidget(formBox,1);
        auto* callBox=new QGroupBox("2  Call our C++ middleware client");auto* callLayout=new QVBoxLayout(callBox);
        code=new QLabel;code->setTextFormat(Qt::PlainText);code->setWordWrap(true);code->setObjectName("code");callLayout->addWidget(code);
        auto* explain=new QLabel("The client handles HTTPS and the login session.\nThe server validates ownership and calls our existing database code.");explain->setWordWrap(true);callLayout->addWidget(explain);columns->addWidget(callBox,1);
        auto updateCode=[this] {code->setText(QString("TransactionDraft expense{\n  name, QDate::currentDate(),\n  %1, std::nullopt\n};\n\nclient->createTransaction(\n  expense, this, onResult\n);").arg(-std::llround(amount->value()*100)));};
        connect(amount,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[updateCode](double){updateCode();});updateCode();
        auto* results=new QGroupBox("3  Watch the real server results");auto* resultLayout=new QVBoxLayout(results);
        evidence=new QTextEdit;evidence->setReadOnly(true);evidence->setMinimumHeight(265);resultLayout->addWidget(evidence);layout->addWidget(results,1);
        status=new QLabel("Ready — no results are simulated.");status->setWordWrap(true);layout->addWidget(status);
        auto* scope=new QLabel("Sprint scope: working client-to-server flow. Future: more named C++ operations, business modules and security hardening.");scope->setWordWrap(true);layout->addWidget(scope);
        setStyleSheet("QWidget{background:#f5f7fc;color:#172343;font-size:15px;} QLabel#title{font-size:27px;font-weight:700;} QGroupBox{background:white;border:1px solid #d7deeb;border-radius:9px;margin-top:14px;padding:18px 12px 12px;font-weight:600;} QGroupBox::title{subcontrol-origin:margin;left:12px;} QLineEdit,QDoubleSpinBox,QTextEdit{background:white;border:1px solid #d7deeb;border-radius:5px;padding:7px;} QPushButton{background:#445ed5;color:white;border:none;border-radius:6px;padding:10px;font-weight:600;} QPushButton:disabled{background:#8795c9;} QLabel#code{font-family:monospace;font-size:16px;background:#eef1fb;padding:12px;}");
        connect(run,&QPushButton::clicked,this,[this]{start();});
        if(automatic) QTimer::singleShot(100,this,[this]{start();});
    }
private:
    void line(const QString& message) {evidence->append(message.toHtmlEscaped());}
    void finish(bool ok,const QString& message) {
        status->setText(message);run->setEnabled(true);name->setEnabled(true);amount->setEnabled(true);
        if(!ok) line("STOP: "+message);
        if(api->authenticated()) api->logout();
        evidence->moveCursor(QTextCursor::Start);
        if(automatic) QTimer::singleShot(250,this,[this,ok]{
            auto screenshot=qEnvironmentVariable("BUDGY_DEMO_SCREENSHOT");
            bool saved=screenshot.isEmpty() || grab().save(screenshot);
            std::cout << evidence->toPlainText().toStdString() << "\n" << status->text().toStdString() << std::endl;QCoreApplication::exit(ok && saved ? 0 : 1);
        });
    }
    void start() {
        if(name->text().trimmed().isEmpty()) {status->setText("Enter an expense name first.");return;}
        run->setEnabled(false);name->setEnabled(false);amount->setEnabled(false);evidence->clear();step=0;
        draft={name->text().trimmed(),QDate::currentDate(),-std::llround(amount->value()*100),std::nullopt};
        const auto suffix=QUuid::createUuid().toString(QUuid::Id128).left(12);
        alice="demo_a_"+suffix;bob="demo_b_"+suffix;password=QUuid::createUuid().toString(QUuid::Id128);
        line("Starting a live run. No password or session token is displayed.");next();
    }
    ApiClient::Callback then(std::function<bool(const QJsonValue&)> verify={}) {
        return [this,verify](const QJsonValue& value,const QString& error){
            if(!error.isEmpty()) {finish(false,error);return;}
            if(verify && !verify(value)) {finish(false,"The server response did not match the expected result.");return;}
            ++step;QTimer::singleShot(0,this,[this]{next();});
        };
    }
    void next() {
        status->setText("Running live checks… please wait.");
        switch(step) {
        case 0: api->request("POST","api/auth/register",{{"username",alice},{"password",password}},this,then());break;
        case 1: api->request("POST","api/auth/register",{{"username",bob},{"password",password}},this,then());break;
        case 2: api->login(alice,password,this,then([this](const QJsonValue&){line("PASS  Signed in as test account A.");return true;}));break;
        case 3: api->createTransaction(draft,this,then([this](const QJsonValue& value){
            auto row=value.toObject();id=row["id"].toInteger();
            if(id<=0 || row["amount_cents"].toInteger()!=draft.amountCents || row["name"].toString()!=draft.name) return false;
            line(QString("PASS  createTransaction(): server saved '%1', $%2. Record ID: %3.").arg(draft.name).arg(-draft.amountCents/100.0,0,'f',2).arg(id));return true;
        }));break;
        case 4: api->getFinance(draft.date.toString("yyyy-MM"),this,then([this](const QJsonValue& value){
            if(value.toObject()["spent_cents"].toInteger()!=-draft.amountCents) return false;
            line("PASS  Dashboard's server summary includes the new expense.");return true;
        }));break;
        case 5: api->request("POST","api/auth/logout",{},this,then());break;
        case 6: api->logout();api->login(alice,password,this,then());break;
        case 7: api->listTransactions(100,0,this,then([this](const QJsonValue& value){
            for(const auto& entry:value.toArray()) if(entry.toObject()["id"].toInteger()==id && entry.toObject()["amount_cents"].toInteger()==draft.amountCents) {
                line("PASS  Signed out and back in: the saved expense is still there.");return true;
            }return false;
        }));break;
        case 8: api->logout();api->login(bob,password,this,then());break;
        case 9: api->request("GET",QString("api/transactions/%1").arg(id),{},this,[this](const QJsonValue&,const QString& error){
            if(!error.startsWith("Not found [request ")) {finish(false,"Expected account B to be denied this record. "+error);return;}
            line("PASS  Account B tried to read A's record: server refused. "+error);++step;next();
        });break;
        case 10: api->createTransaction({"Invalid date",QDate(),-100,std::nullopt},this,[this](const QJsonValue&,const QString& error){
            if(!error.startsWith("Invalid request [request ")) {finish(false,"Expected invalid data to be rejected. "+error);return;}
            line("PASS  Bypassed form checks and sent an invalid date: server refused.");
            line("RESULT  A frontend feature now uses our deployed backend through a named C++ call.");
            finish(true,"All live checks passed. This is the same client and backend used by the team's Qt app.");
        });break;
        }
    }
};
int main(int argc,char** argv) {
    QApplication app(argc,argv);
    bool automatic=app.arguments().contains("--auto");Demo demo(automatic);demo.show();
    if(automatic) QTimer::singleShot(120000,&app,[]{qCritical("Demo timed out");QCoreApplication::exit(2);});
    return app.exec();
}
