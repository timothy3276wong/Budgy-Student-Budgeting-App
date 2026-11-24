#include "../network/ApiClient.h"

#include "ProfileMenu.h"

#include "QtIncludes.h"
#include <QImageReader>
#include <QShowEvent>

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
        ++epoch;++requestSequence;hide();busy=false;
        for(auto* dialog:findChildren<QDialog*>())dialog->reject();
        setAccountInfo(ApiClient::instance()->username(),ApiClient::instance()->email());
        avatarPixmap=QPixmap();updateAvatar();setBusy(false);
        backendStatus->setText("Signed out");
        if(ApiClient::instance()->authenticated())loadProfilePicture();
    });
    setAccountInfo(ApiClient::instance()->username(),ApiClient::instance()->email());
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
    usernameLabel->setObjectName("profileMenuName");usernameLabel->setTextFormat(Qt::PlainText);
    usernameLabel->setStyleSheet("QLabel { color: #172554; background-color: transparent; }");

    emailLabel = new QLabel(email);
    emailLabel->setObjectName("profileMenuEmail");emailLabel->setTextFormat(Qt::PlainText);
    emailLabel->setStyleSheet("QLabel { color: #70788f; background-color: transparent; font-size: 12px; }");
    emailLabel->setWordWrap(true);

    accountText->addWidget(usernameLabel);
    accountText->addWidget(emailLabel);

    accountRow->addWidget(avatarLabel);
    accountRow->addLayout(accountText, 1);

    layout->addLayout(accountRow);
    backendStatus=new QLabel("Sign in to load your profile",this);backendStatus->setObjectName("profileBackendStatus");backendStatus->setTextFormat(Qt::PlainText);backendStatus->setWordWrap(true);layout->addWidget(backendStatus);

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
        return button;
    };

    addAction("Account Details","profileMenuAction", &ProfileMenu::showAccountDetails);

    uploadButton=addAction("Upload Profile Picture", "profileUploadButton", &ProfileMenu::uploadProfilePicture);
    removeButton=addAction("Remove Profile Picture", "profileRemoveButton", &ProfileMenu::removeProfilePicture);
    setBusy(false);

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



void ProfileMenu::setBusy(bool value){
    busy=value;
    uploadButton->setEnabled(!busy && ApiClient::instance()->authenticated());
    removeButton->setEnabled(!busy && ApiClient::instance()->authenticated() && !avatarPixmap.isNull());
}
void ProfileMenu::showEvent(QShowEvent* event){
    QWidget::showEvent(event);
    if(skipNextLoad){skipNextLoad=false;return;}
    if(!busy && ApiClient::instance()->authenticated())loadProfilePicture();
}
void ProfileMenu::uploadProfilePicture(){
    if(busy || !ApiClient::instance()->authenticated())return;
    const auto actionEpoch=epoch;
    hide();
    const auto path=QFileDialog::getOpenFileName(parentWidget()?parentWidget()->window():nullptr,"Choose Profile Picture",QString(),"Images (*.png *.jpg *.jpeg)");
    if(path.isEmpty() || actionEpoch!=epoch || !ApiClient::instance()->authenticated())return;
    auto showUploadState=[this]{skipNextLoad=true;show();};
    QImageReader reader(path);
    const auto size=reader.size();
    if(QFileInfo(path).size()>8*1024*1024 || !size.isValid() || size.width()>4096 || size.height()>4096){
        backendStatus->setText("Choose an image up to 8 MB and 4096 pixels per side.");showUploadState();return;
    }
    reader.setAutoTransform(true);
    const auto image=reader.read();
    if(image.isNull()){backendStatus->setText("Cannot read this image.");showUploadState();return;}
    setProfilePicture(image);showUploadState();
}
void ProfileMenu::setProfilePicture(const QImage& source){
    if(busy || !ApiClient::instance()->authenticated())return;
    if(source.isNull()){backendStatus->setText("Choose a valid image.");return;}
    const auto image=source.scaled(96,96,Qt::KeepAspectRatio,Qt::SmoothTransformation).convertToFormat(QImage::Format_RGBA8888);
    QByteArray rgba;rgba.reserve(image.width()*image.height()*4);
    for(int y=0;y<image.height();++y)rgba.append(reinterpret_cast<const char*>(image.constScanLine(y)),image.width()*4);
    const auto request=++requestSequence;setBusy(true);backendStatus->setText("Saving profile picture...");
    ApiClient::instance()->setAvatar({image.width(),image.height(),rgba},this,[this,request](const QJsonValue& value,const QString& error){
        if(request!=requestSequence)return;
        if(!error.isEmpty()){avatarPixmap=QPixmap();updateAvatar();setBusy(false);backendStatus->setText(error+" Reopen your profile to reload before retrying.");return;}
        applyAvatar(value);setBusy(false);backendStatus->setText("Profile picture saved on server");
    });
}
void ProfileMenu::applyAvatar(const QJsonValue& value){
    avatarPixmap=QPixmap();
    const auto avatar=value.toObject()["avatar"];
    if(avatar.isObject()){
        const auto row=avatar.toObject();const int width=row["width"].toInt(),height=row["height"].toInt();
        const auto bytes=QByteArray::fromBase64(row["rgba_base64"].toString().toLatin1());
        if(width>=1 && width<=96 && height>=1 && height<=96 && bytes.size()==width*height*4)
            avatarPixmap=QPixmap::fromImage(QImage(reinterpret_cast<const uchar*>(bytes.constData()),width,height,width*4,QImage::Format_RGBA8888).copy());
    }
    updateAvatar();
}
void ProfileMenu::loadProfilePicture(){
    if(!ApiClient::instance()->authenticated() || busy)return;
    const auto request=++requestSequence;setBusy(true);backendStatus->setText("Loading profile...");
    ApiClient::instance()->getAvatar(this,[this,request](const QJsonValue& value,const QString& error){
        if(request!=requestSequence)return;
        if(!error.isEmpty()){avatarPixmap=QPixmap();updateAvatar();setBusy(false);backendStatus->setText(error);return;}
        applyAvatar(value);setBusy(false);backendStatus->setText("Profile loaded from server");
    });
}
void ProfileMenu::removeProfilePicture(){
    if(busy || !ApiClient::instance()->authenticated())return;
    const auto request=++requestSequence;setBusy(true);backendStatus->setText("Removing profile picture...");
    ApiClient::instance()->deleteAvatar(this,[this,request](const QJsonValue&,const QString& error){
        if(request!=requestSequence)return;
        if(!error.isEmpty()){setBusy(false);backendStatus->setText(error+" Reopen your profile to reload before retrying.");return;}
        avatarPixmap=QPixmap();updateAvatar();setBusy(false);backendStatus->setText("Profile picture removed on server");
    });
}

void ProfileMenu::showAccountDetails()
{
    hide();

    if(!ApiClient::instance()->authenticated())return;
    QDialog dialog(this);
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

        QPushButton#profileChangeEmailButton {
            background-color: #f0efff;
            color: #172554;
            border: 1px solid #d7d5f8;
            border-radius: 7px;
            padding: 12px;
            font-size: 14px;
        }

        QPushButton#profileChangeEmailButton:hover {
            background-color: #e2dfff;
        }

        QPushButton#profileDeleteAccountButton {
            background-color: #fff0f1;
            color: #dc2626;
            border: 1px solid #ffc7ce;
            border-radius: 7px;
            padding: 12px;
            font-size: 14px;
        }

        QPushButton#profileDeleteAccountButton:hover {
            background-color: #ffe1e5;
            border-color: #f4a6b0;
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
    name->setObjectName("profileDetailsText");name->setTextFormat(Qt::PlainText);

    auto *mail = new QLabel(
        "Email: " + (email.isEmpty() ? "Not provided" : email)
    );
    mail->setObjectName("profileDetailsText");mail->setTextFormat(Qt::PlainText);
    mail->setWordWrap(true);

    layout->addWidget(name);
    layout->addWidget(mail);

    // Change email button
    auto *changeEmailButton = new QPushButton("Change Email");
    changeEmailButton->setObjectName("profileChangeEmailButton");
    changeEmailButton->setCursor(Qt::PointingHandCursor);

    layout->addWidget(changeEmailButton);

    connect(changeEmailButton, &QPushButton::clicked,
            &dialog, [this, &dialog, mail]() {

        bool accepted = false;

        QString newEmail = QInputDialog::getText(
            &dialog,
            "Change Email",
            "Enter your new email address:",
            QLineEdit::Normal,
            email,
            &accepted
        ).trimmed();

        if (!accepted)
            return;

        if (newEmail.isEmpty() ||
            !newEmail.contains("@")) {

            QMessageBox::warning(
                &dialog,
                "Invalid Email",
                "Please enter a valid email address."
            );
            return;
        }

        //for now update email locally
        setAccountInfo(username, newEmail);
        mail->setText("Email: " + newEmail);

    });

    // Backend placeholder
    auto *note = new QLabel(
        "Account details and profile picture are stored on the server."
    );
    note->setObjectName("profileDetailsNote");
    note->setWordWrap(true);

    layout->addWidget(note);

    // Delete account button
    auto *deleteAccountButton = new QPushButton("Delete Account");
    deleteAccountButton->setObjectName("profileDeleteAccountButton");
    deleteAccountButton->setCursor(Qt::PointingHandCursor);

    layout->addWidget(deleteAccountButton);

    connect(deleteAccountButton, &QPushButton::clicked,
            &dialog, [&dialog]() {

        auto response = QMessageBox::warning(
            &dialog,
            "Delete Account",
            "Are you sure you want to delete your account?\n\n"
            "This action cannot be undone.",
            QMessageBox::Yes | QMessageBox::Cancel,
            QMessageBox::Cancel
        );

        if (response != QMessageBox::Yes)
            return;

    });

    // Close button
    auto *closeButton = new QPushButton("Close");
    closeButton->setObjectName("profileCloseButton");
    closeButton->setCursor(Qt::PointingHandCursor);

    connect(closeButton, &QPushButton::clicked,
            &dialog, &QDialog::accept);

    layout->addWidget(closeButton);

    dialog.exec();
}
