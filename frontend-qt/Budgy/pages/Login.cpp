
#include "Login.h"
#include "../components/AuthCard.h"

#include <QVBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

// Creates the login page
Login::Login(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("authPage");

    // Center the authentication card
    QVBoxLayout *pageLayout = new QVBoxLayout(this);
    pageLayout->setAlignment(Qt::AlignCenter);
    pageLayout->setContentsMargins(24, 24, 24, 24);

    AuthCard *card = new AuthCard(this);
    QVBoxLayout *cardLayout = card->contentLayout();

    // Budgy branding
    QLabel *title = new QLabel("Budgy");
    title->setObjectName("authTitle");
    cardLayout->addWidget(title);

    QLabel *subtitle = new QLabel("Budgeting for students");
    cardLayout->addWidget(subtitle);

    cardLayout->addSpacing(16);

    // Login heading
    QLabel *heading = new QLabel("Login");
    heading->setObjectName("authHeading");
    cardLayout->addWidget(heading);

    cardLayout->addSpacing(12);

    // Username field
    QLabel *usernameLabel = new QLabel("Username");
    usernameLabel->setObjectName("fieldLabel");
    cardLayout->addWidget(usernameLabel);

    usernameInput = new QLineEdit();
    usernameInput->setPlaceholderText("Enter your username");
    usernameInput->setFocusPolicy(Qt::StrongFocus);
    cardLayout->addWidget(usernameInput);

    // Password field
    QLabel *passwordLabel = new QLabel("Password");
    passwordLabel->setObjectName("fieldLabel");
    cardLayout->addWidget(passwordLabel);

    passwordInput = new QLineEdit();
    passwordInput->setPlaceholderText("Enter your password");
    passwordInput->setEchoMode(QLineEdit::Password);
    passwordInput->setFocusPolicy(Qt::StrongFocus);
    cardLayout->addWidget(passwordInput);

    // Validation and backend messages
    errorLabel = new QLabel();
    errorLabel->setObjectName("authError");
    errorLabel->setWordWrap(true);
    errorLabel->hide();
    cardLayout->addWidget(errorLabel);

    // Login button
    loginButton = new QPushButton("Login");
    loginButton->setObjectName("primaryButton");
    loginButton->setCursor(Qt::PointingHandCursor);
    cardLayout->addWidget(loginButton);

    // Create Account navigation
    QPushButton *createAccountLink =
        new QPushButton("Don't have an account? Create one");

    createAccountLink->setObjectName("authLink");
    createAccountLink->setCursor(Qt::PointingHandCursor);
    cardLayout->addWidget(createAccountLink);

    pageLayout->addWidget(card);

    // Button connections
    connect(loginButton, &QPushButton::clicked,
            this, &Login::handleLogin);

    connect(createAccountLink, &QPushButton::clicked,
            this, &Login::createAccountRequested);

    connect(passwordInput, &QLineEdit::returnPressed,
            this, &Login::handleLogin);
}

// Handles login validation
void Login::handleLogin()
{
    QString username = usernameInput->text().trimmed();
    QString password = passwordInput->text();

    if (username.isEmpty() || password.isEmpty()) {
        errorLabel->setText("Please enter your username and password");
        errorLabel->show();
        return;
    }

    // TODO: BACKEND INTEGRATION
    // Authenticate username and password using the C++ backend.
    // On success, emit loginSuccessful().

    errorLabel->setText("Login is not available yet.");
    errorLabel->show();
}
