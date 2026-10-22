
#ifndef HEADER_H
#define HEADER_H

#include <QFrame>

class QLabel;

// Universal header shared across Budgy pages
class Header : public QFrame
{
    Q_OBJECT

public:
    explicit Header(const QString &title, QWidget *parent = nullptr);

    // Update the title when navigating between pages
    void setTitle(const QString &title);

private:
    QLabel *titleLabel;
};

#endif // HEADER_H
