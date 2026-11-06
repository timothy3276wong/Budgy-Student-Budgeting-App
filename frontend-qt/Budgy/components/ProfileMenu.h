
#ifndef PROFILEMENU_H
#define PROFILEMENU_H

#include <QWidget>
#include <QString>
#include <QPixmap>

class QLabel;
class QPushButton;

class ProfileMenu : public QWidget{
    Q_OBJECT

public:
    explicit ProfileMenu(QWidget *parent = nullptr);

    void setAccountInfo(const QString &username,
                        const QString &email);

    QPixmap profilePicture() const;

signals:
    void profilePictureChanged(const QPixmap &picture);
    void logoutRequested();

private slots:
    void showAccountDetails();
    void uploadProfilePicture();

private:
    void setupUI();
    void updateAvatar();
    void saveProfilePicture();
    void loadProfilePicture();

    QString username = "Student Account";
    QString email = "Not connected yet";

    QPixmap avatarPixmap;

    QLabel *avatarLabel = nullptr;
    QLabel *usernameLabel = nullptr;
    QLabel *emailLabel = nullptr;
};

#endif
