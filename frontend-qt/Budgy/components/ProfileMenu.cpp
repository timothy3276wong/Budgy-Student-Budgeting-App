#include "../network/ApiClient.h"

#include "ProfileMenu.h"

#include "QtIncludes.h"

namespace {

QPixmap circularPixmap(const QPixmap &source, int size){
    if (source.isNull())
        return QPixmap();

    QPixmap result(size, size);
    result.fill(Qt::transparent);

    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing);

    QPainterPath path;
    path.addEllipse(QRectF(2, 2, size - 4, size - 4));
    painter.setClipPath(path);

    painter.drawPixmap(
        2, 2,
        source.scaled(
            size - 4,
            size - 4,
            Qt::KeepAspectRatioByExpanding,
            Qt::SmoothTransformation
        )
    );

    painter.setClipping(false);

    QPen outline(QColor("#9b8acb"));
    outline.setWidthF(2.5);

    painter.setPen(outline);
    painter.setBrush(Qt::NoBrush);

    painter.drawEllipse(QRectF(2, 2, size - 4, size - 4));

    return result;
}

} // namespace


ProfileMenu::ProfileMenu(QWidget *parent) : QWidget(parent){
    setObjectName("profileMenu");
    setWindowFlags(Qt::Popup);
    setFixedWidth(350);

    // Light palette for the popup and its children
    QPalette lightPalette = palette();
    lightPalette.setColor(QPalette::Window, QColor("#ffffff"));
    lightPalette.setColor(QPalette::WindowText, QColor("#172554"));
    lightPalette.setColor(QPalette::Button, QColor("#f0efff"));
    lightPalette.setColor(QPalette::ButtonText, QColor("#172554"));
    lightPalette.setColor(QPalette::Text, QColor("#172554"));

    setPalette(lightPalette);

    setupUI();
    connect(ApiClient::instance(),&ApiClient::sessionChanged,this,[this] {
        setAccountInfo(ApiClient::instance()->username(),ApiClient::instance()->email());
        avatarPixmap=QPixmap();updateAvatar();
    });
    loadProfilePicture();
    updateAvatar();

    // Apply the profile styles directly to this popup.
    QFile styleFile(":/styles/ProfileMenu.qss");

    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStyleSheet(QString::fromUtf8(styleFile.readAll()));
    } else {
        qWarning() << "Could not load ProfileMenu.qss";
    }
}


void ProfileMenu::setupUI(){
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 22, 22, 22);
    layout->setSpacing(14);

    auto *accountRow = new QHBoxLayout;
    accountRow->setSpacing(12);

    avatarLabel = new QLabel;
    avatarLabel->setObjectName("profileMenuAvatar");
    avatarLabel->setFixedSize(58, 58);
    avatarLabel->setAlignment(Qt::AlignCenter);

    auto *accountText = new QVBoxLayout;
    accountText->setSpacing(3);

    usernameLabel = new QLabel(username);
    usernameLabel->setObjectName("profileMenuName");
    usernameLabel->setStyleSheet("QLabel { color: #172554; background-color: transparent; }");

    emailLabel = new QLabel(email);
    emailLabel->setObjectName("profileMenuEmail");
    emailLabel->setStyleSheet("QLabel { color: #70788f; background-color: transparent; font-size: 12px; }");
    emailLabel->setWordWrap(true);

    accountText->addWidget(usernameLabel);
    accountText->addWidget(emailLabel);

    accountRow->addWidget(avatarLabel);
    accountRow->addLayout(accountText, 1);

    layout->addLayout(accountRow);

    auto *divider = new QFrame;
    divider->setFrameShape(QFrame::HLine);
    divider->setObjectName("profileMenuDivider");

    layout->addWidget(divider);

    auto addAction = [this, layout](
        const QString &text,
        const char *objectName,
        void (ProfileMenu::*handler)()
    ) {
        auto *button = new QPushButton(text, this);
        button->setObjectName(objectName);
        button->setStyleSheet(
        "QPushButton {"
        "background-color: #f0efff;"
        "color: #172554;"
        "border: 1px solid #d7d5f8;"
        "border-radius: 8px;"
        "padding: 12px;"
        "}"
        );
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumHeight(46);

        connect(button, &QPushButton::clicked,
                this, handler);

        layout->addWidget(button);
    };

    addAction("Account Details","profileMenuAction", &ProfileMenu::showAccountDetails);

    addAction("Upload Profile Picture", "profileMenuAction", &ProfileMenu::uploadProfilePicture);

    auto *logoutButton = new QPushButton("Log Out", this);
    logoutButton->setObjectName("profileLogoutButton");
    logoutButton->setStyleSheet(
        "QPushButton {"
        "background-color: #fff0f1;"
        "color: #dc2626;"
        "border: 1px solid #ffc7ce;"
        "border-radius: 8px;"
        "padding: 12px;"
        "font-size: 14px;"
        "}"
        "QPushButton:hover {"
        "background-color: #ffe1e5;"
        "border-color: #f4a6b0;"
        "}"
    );
    logoutButton->setCursor(Qt::PointingHandCursor);
    logoutButton->setMinimumHeight(46);

    connect(logoutButton, &QPushButton::clicked,
            this, [this]() {
        hide();
        emit logoutRequested();
    });

    layout->addWidget(logoutButton);
}

void ProfileMenu::setAccountInfo(const QString &newUsername, const QString &newEmail){
    username = newUsername;
    email = newEmail;

    usernameLabel->setText(username);
    emailLabel->setText(email);
}

QPixmap ProfileMenu::profilePicture() const{
    return avatarPixmap;
}

void ProfileMenu::updateAvatar(){
    if (!avatarPixmap.isNull()) {
        avatarLabel->setPixmap(
            circularPixmap(avatarPixmap, 58)
        );
        avatarLabel->setText("");
    } else {
        avatarLabel->setPixmap(QPixmap());
        avatarLabel->setText("👤");
    }

    emit profilePictureChanged(avatarPixmap);

    QFile styleFile(":/styles/ProfileMenu.qss");

    if (styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        setStyleSheet(QString::fromUtf8(styleFile.readAll()));
    } else {
        qWarning() << "Could not load ProfileMenu.qss";
    }
}



void ProfileMenu::uploadProfilePicture(){
    hide();

    const QString filePath = QFileDialog::getOpenFileName(
        nullptr,
        "Choose Profile Picture",
        QString(),
        "Images (*.png *.jpg *.jpeg)"
    );

    if (filePath.isEmpty())
        return;

    QPixmap picture(filePath);

    if (picture.isNull())
        return;

    avatarPixmap = picture;

    saveProfilePicture();
    updateAvatar();
}

void ProfileMenu::saveProfilePicture(){
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    QDir().mkpath(directory);

    const QString savedPath = directory + "/profile_picture.png";

    avatarPixmap.save(savedPath, "PNG");

    QSettings settings("Budgy", "Budgy");
    settings.setValue("profile/picture", savedPath);
}

void ProfileMenu::loadProfilePicture(){
    QSettings settings("Budgy", "Budgy");

    const QString savedPath = settings.value("profile/picture").toString();

    if (!savedPath.isEmpty())
        avatarPixmap.load(savedPath);
}


void ProfileMenu::showAccountDetails()
{
    hide();

    QDialog dialog;
    dialog.setObjectName("profileDetailsDialog");
    dialog.setWindowTitle("Account Details");
    dialog.setFixedWidth(390);

    // Apply a light theme directly to this dialog.
    dialog.setStyleSheet(R"(
        QDialog#profileDetailsDialog {
            background-color: #ffffff;
        }

        QLabel#profileDetailsTitle {
            background: transparent;
            color: #172554;
            font-size: 20px;
            font-weight: bold;
        }

        QLabel#profileDetailsAvatar {
            background-color: #eee4ff;
            color: #172554;
            border: 2px solid #a99bd8;
            border-radius: 36px;
            font-size: 30px;
        }

        QLabel#profileDetailsText {
            background: transparent;
            color: #172554;
            font-size: 14px;
        }

        QLabel#profileDetailsNote {
            background: transparent;
            color: #70788f;
            font-size: 12px;
        }

        QPushButton#profileCloseButton {
            background-color: #172554;
            color: white;
            border: none;
            border-radius: 7px;
            padding: 12px;
            font-size: 14px;
            font-weight: bold;
        }

        QPushButton#profileCloseButton:hover {
            background-color: #283c85;
        }
    )");

    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(26, 26, 26, 26);
    layout->setSpacing(16);

    // Dialog heading
    auto *title = new QLabel("Account Details");
    title->setObjectName("profileDetailsTitle");
    layout->addWidget(title);

    // Profile picture
    auto *avatar = new QLabel;
    avatar->setObjectName("profileDetailsAvatar");
    avatar->setFixedSize(72, 72);
    avatar->setAlignment(Qt::AlignCenter);

    if (!avatarPixmap.isNull()) {
        avatar->setPixmap(circularPixmap(avatarPixmap, 72));
    } else {
        avatar->setText("👤");
    }

    layout->addWidget(avatar, 0, Qt::AlignHCenter);

    // Account information
    auto *name = new QLabel("Username: " + username);
    name->setObjectName("profileDetailsText");

    auto *mail = new QLabel("Email: " + email);
    mail->setObjectName("profileDetailsText");
    mail->setWordWrap(true);

    layout->addWidget(name);
    layout->addWidget(mail);

    // Backend placeholder
    auto *note = new QLabel(
        "Account information will be connected "
        "to the backend later."
    );
    note->setObjectName("profileDetailsNote");
    note->setWordWrap(true);

    layout->addWidget(note);

    // Close button
    auto *closeButton = new QPushButton("Close");
    closeButton->setObjectName("profileCloseButton");
    closeButton->setCursor(Qt::PointingHandCursor);

    connect(closeButton, &QPushButton::clicked,
            &dialog, &QDialog::accept);

    layout->addWidget(closeButton);

    dialog.exec();
}
