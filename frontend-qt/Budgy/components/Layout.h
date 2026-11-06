
#ifndef LAYOUT_H
#define LAYOUT_H

#include <QWidget>
#include <QString>

class Header;
class Sidebar;
class QStackedWidget;

class Layout : public QWidget{
    Q_OBJECT

public:
    explicit Layout(QWidget *parent = nullptr);

    // Registers a page in the shared layout
    void addPage(const QString &pageId,
                 const QString &title,
                 QWidget *content);

    // Switches the visible page
    void showPage(const QString &pageId);

private:
    Sidebar *sidebar;
    Header *header;
    QStackedWidget *contentStack;
    QMap<QString, QString> pageTitles;
    QMap<QString, QWidget *> pageWidgets;

signals:
    void logoutRequested();
};

#endif // LAYOUT_H
