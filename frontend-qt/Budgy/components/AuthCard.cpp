#include "AuthCard.h"
#include "ProfileMenu.h"
#include "QtIncludes.h"

//Creates the shared authentication card
AuthCard::AuthCard(QWidget *parent)
    : QFrame(parent)
{
    setObjectName("authCard");

    //Same card width as the original React design
    setFixedWidth(440);

    //Layout for the card's contents
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(40, 40, 40, 40);
    m_layout->setSpacing(10);
}

//Returns the layout so Login and CreateAccount can add widgets
QVBoxLayout *AuthCard::contentLayout() const
{
    return m_layout;
}
