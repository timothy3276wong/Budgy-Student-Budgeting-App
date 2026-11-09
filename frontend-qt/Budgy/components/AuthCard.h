
#ifndef AUTHCARD_H
#define AUTHCARD_H

#include <QFrame>
#include <QVBoxLayout>

//Shared card container for Login and Create Account
class AuthCard : public QFrame
{
public:
    explicit AuthCard(QWidget *parent = nullptr);

    //Allows pages to add their own form fields to the card
    QVBoxLayout *contentLayout() const;

private:
    QVBoxLayout *m_layout;
};

#endif // AUTHCARD_H
