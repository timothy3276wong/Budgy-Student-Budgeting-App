
#ifndef CREATEACCOUNT_H
#define CREATEACCOUNT_H

#include <QWidget>

class QLineEdit;
class QLabel;
class QPushButton;

class CreateAccount : public QWidget
{
    Q_OBJECT

public:
    explicit CreateAccount(QWidget *parent = nullptr);

signals:
    // Requests navigation back to Login
    void loginRequested();

private slots:
    void handleCreateAccount();

private:
    QLineEdit *emailInput;
    QLineEdit *usernameInput;
    QLineEdit *passwordInput;
    QLineEdit *confirmPasswordInput;
    QLabel *errorLabel;
    QPushButton *registerButton;
};

#endif // CREATEACCOUNT_H
