
#ifndef BUDGY_H
#define BUDGY_H

#include <QWidget>

class QStackedWidget;
class Login;
class CreateAccount;
class Layout;

class Budgy : public QWidget
{
    Q_OBJECT

public:
    explicit Budgy(QWidget *parent = nullptr);

private:
    QStackedWidget *pages;
    Login *loginPage;
    CreateAccount *createAccountPage;
    Layout *appLayout;
};

#endif // BUDGY_H
