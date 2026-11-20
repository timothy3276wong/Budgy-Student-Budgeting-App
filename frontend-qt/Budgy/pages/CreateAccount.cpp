#include "../network/ApiClient.h"

#include "CreateAccount.h"
#include "../components/AuthCard.h"

#include "../components/QtIncludes.h"

// Creates the account registration page
CreateAccount::CreateAccount(QWidget *parent)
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

    // Account creation heading
    QLabel *heading = new QLabel("Create an account");
    heading->setObjectName("authHeading");
    cardLayout->addWidget(heading);

    QLabel *description =
        new QLabel("Start managing your finances with Budgy.");
    description->setWordWrap(true);
    cardLayout->addWidget(description);

    cardLayout->addSpacing(12);

    // Email field
    QLabel *emailLabel = new QLabel("Email (optional)");
    emailLabel->setObjectName("fieldLabel");
    cardLayout->addWidget(emailLabel);

    emailInput = new QLineEdit();
    emailInput->setPlaceholderText("Email address");

    cardLayout->addWidget(emailInput);

    // Username field
    QLabel *usernameLabel = new QLabel("Username");
    usernameLabel->setObjectName("fieldLabel");
    cardLayout->addWidget(usernameLabel);

    usernameInput = new QLineEdit();
    usernameInput->setPlaceholderText("Choose a username");
    cardLayout->addWidget(usernameInput);

    // Password field
    QLabel *passwordLabel = new QLabel("Password");
    passwordLabel->setObjectName("fieldLabel");
    cardLayout->addWidget(passwordLabel);

    passwordInput = new QLineEdit();
    passwordInput->setPlaceholderText("Use at least 12 characters");
    passwordInput->setEchoMode(QLineEdit::Password);
    cardLayout->addWidget(passwordInput);

    // Confirm password field
    QLabel *confirmLabel = new QLabel("Confirm Password");
    confirmLabel->setObjectName("fieldLabel");
    cardLayout->addWidget(confirmLabel);

    confirmPasswordInput = new QLineEdit();
    confirmPasswordInput->setPlaceholderText("Confirm your password");
    confirmPasswordInput->setEchoMode(QLineEdit::Password);
    cardLayout->addWidget(confirmPasswordInput);

    // Validation and backend messages
    errorLabel = new QLabel();
    errorLabel->setObjectName("authError");
    errorLabel->setWordWrap(true);
    errorLabel->setTextFormat(Qt::PlainText);
    errorLabel->hide();
    cardLayout->addWidget(errorLabel);

    // Create Account button
    registerButton = new QPushButton("Create Account");
    registerButton->setObjectName("primaryButton");
    registerButton->setCursor(Qt::PointingHandCursor);
    cardLayout->addWidget(registerButton);

    // Back to Login navigation
    QPushButton *backButton = new QPushButton("Back to Login");
    backButton->setObjectName("authLink");
    backButton->setCursor(Qt::PointingHandCursor);
    cardLayout->addWidget(backButton);

    pageLayout->addWidget(card);

    // Button connections
    connect(registerButton, &QPushButton::clicked,
            this, &CreateAccount::handleCreateAccount);

    connect(backButton, &QPushButton::clicked,
            this, &CreateAccount::loginRequested);

    connect(confirmPasswordInput, &QLineEdit::returnPressed,
            this, &CreateAccount::handleCreateAccount);
}

// Handles account creation validation
void CreateAccount::handleCreateAccount()
{
    if (usernameInput->text().trimmed().isEmpty() ||
        passwordInput->text().isEmpty() ||
        confirmPasswordInput->text().isEmpty()) {

        errorLabel->setText("Please fill in all required fields.");
        errorLabel->show();
        return;
    }
    
    // Validate password length before contacting the backend
    int passwordLength = passwordInput->text().toUtf8().size();

    if (passwordLength < 12) {
        errorLabel->setText(
            "Password must be at least 12 characters long."
        );
        errorLabel->show();
        return;
    }

    if (passwordLength > 512) {
        errorLabel->setText(
            "Password is too long."
        );
        errorLabel->show();
        return;
    }

    if (passwordInput->text() != confirmPasswordInput->text()) {
        errorLabel->setText("Passwords don't match, try again.");
        errorLabel->show();
        return;
    }

    registerButton->setEnabled(false);
    ApiClient::instance()->registerAccount(usernameInput->text().trimmed(),passwordInput->text(),emailInput->text().trimmed(),this,
        [this](const QJsonValue&,const QString& error) {
            registerButton->setEnabled(true);
            if (!error.isEmpty()) {
                // Keep the original error for debugging
                qWarning() << "Registration error:" << error;

                // Remove technical request ID from displayed message
                QString message = error.section(" [request ", 0, 0);

                errorLabel->setText(message);
                errorLabel->show();
                return;
            }
            passwordInput->clear();
            confirmPasswordInput->clear();
            errorLabel->hide();
            emit loginRequested();
        });
}
