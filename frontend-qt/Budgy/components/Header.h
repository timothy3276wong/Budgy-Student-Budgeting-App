
#ifndef HEADER_H
#define HEADER_H

#include <QFrame>
#include <QPixmap>

class QLabel;
class QPushButton;
class ProfileMenu;

// Universal header shared across Budgy pages
class Header : public QFrame{
    Q_OBJECT

public:
    explicit Header(const QString &title, QWidget *parent = nullptr);
    void setTitle(const QString &title);

signals:
    void logoutRequested();

private:
    void toggleProfileMenu();
    void updateProfileButton(const QPixmap &picture);

    QLabel *titleLabel = nullptr;
    QPushButton *profileButton = nullptr;
    ProfileMenu *profileMenu = nullptr;
};

#endif // HEADER_H
