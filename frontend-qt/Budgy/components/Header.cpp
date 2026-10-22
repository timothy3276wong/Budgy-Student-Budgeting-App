
#include "Header.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QWidget>

// Creates the universal header
Header::Header(const QString &title, QWidget *parent)
    : QFrame(parent)
{
    setObjectName("header");
    setFixedHeight(120);

    // Horizontal layout: title on left, profile on right
    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setContentsMargins(40, 0, 40, 0);
    layout->setSpacing(0);

    // Page title
    titleLabel = new QLabel(title, this);
    titleLabel->setObjectName("headerTitle");
    layout->addWidget(titleLabel);

    // Push profile icon to the right
    layout->addStretch();

    // Temporary profile placeholder
    QWidget *profile = new QWidget(this);
    profile->setObjectName("profilePlaceholder");
    profile->setFixedSize(55, 55);

    layout->addWidget(profile);
}

// Updates the header title
void Header::setTitle(const QString &title)
{
    titleLabel->setText(title);
}
