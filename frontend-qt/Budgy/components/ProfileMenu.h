
#ifndef PROFILEMENU_H
#define PROFILEMENU_H

#include <QWidget>
#include <QString>
#include <QPixmap>
#include <QImage>
#include <QJsonValue>

class QLabel;
class QPushButton;

class ProfileMenu : public QWidget{
    Q_OBJECT

public:
    explicit ProfileMenu(QWidget *parent = nullptr);

    void setAccountInfo(const QString &username,
                        const QString &email);

    QPixmap profilePicture() const;
    // Same upload path as the file chooser; useful to Qt callers and tests.
    void setProfilePicture(const QImage& picture);

signals:
    void profilePictureChanged(const QPixmap &picture);
    void logoutRequested();

private slots:
    void showAccountDetails();
    void uploadProfilePicture();
    void removeProfilePicture();

private:
    void setupUI();
    void updateAvatar();
    void loadProfilePicture();
    void applyAvatar(const QJsonValue& value);
    void setBusy(bool value);
    void showEvent(QShowEvent* event) override;
    unsigned epoch = 0;
    unsigned requestSequence = 0;
    bool busy = false;
    bool skipNextLoad = false;
    QLabel* backendStatus = nullptr;
    QPushButton* uploadButton = nullptr;
    QPushButton* removeButton = nullptr;

    QString username;
    QString email;

    QPixmap avatarPixmap;

    QLabel *avatarLabel = nullptr;
    QLabel *usernameLabel = nullptr;
    QLabel *emailLabel = nullptr;
};

#endif
