
#ifndef SIDEBAR_H
#define SIDEBAR_H

#include <QFrame>
#include <QMap>
#include <QString>

class QPushButton;
class QVBoxLayout;

// Universal sidebar for all authenticated pages
class Sidebar : public QFrame
{
    Q_OBJECT

public:
    explicit Sidebar(QWidget *parent = nullptr);

    // Highlights the currently selected page
    void setActivePage(const QString &page);

signals:
    // Requests navigation to a page
    void pageRequested(const QString &page);

private:
    QMap<QString, QPushButton *> navButtons;

    void addNavButton(const QString &title,
                      const QString &page,
                      QVBoxLayout *layout);
};

#endif // SIDEBAR_H
