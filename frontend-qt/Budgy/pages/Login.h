
#ifndef LOGIN_H
#define LOGIN_H

#include <QWidget>

class QLineEdit;
class QLabel;
class QPushButton;

class Login : public QWidget
{
    Q_OBJECT

public:
    explicit Login(QWidget *parent = nullptr);

signals:
    // Requests navigation to the Create Account page
    void createAccountRequested();

    // Will be used when backend login succeeds
    void loginSuccessful();

private slots:
    void handleLogin();

private:
    QLineEdit *usernameInput;
    QLineEdit *passwordInput;
    QLabel *errorLabel;
    QPushButton *loginButton;
};

#endif // LOGIN_H
