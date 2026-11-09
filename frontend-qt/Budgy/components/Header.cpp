
#include "Header.h"
#include "ProfileMenu.h"
#include "QtIncludes.h"

// Creates the universal header
Header::Header(const QString &title, QWidget *parent) : QFrame(parent){
    setObjectName("header");
    setFixedHeight(120);

    QHBoxLayout *layout = new QHBoxLayout(this);
    layout->setContentsMargins(40, 0, 40, 0);
    layout->setSpacing(0);

    titleLabel = new QLabel(title, this);
    titleLabel->setObjectName("headerTitle");
    layout->addWidget(titleLabel);

    layout->addStretch();

    profileButton = new QPushButton(this);
    profileButton->setObjectName("profileButton");
    profileButton->setFixedSize(55, 55);
    profileButton->setCursor(Qt::PointingHandCursor);
    profileButton->setText("👤");

    layout->addWidget(profileButton);

    profileMenu = new ProfileMenu(this);

    connect(profileButton, &QPushButton::clicked, this, &Header::toggleProfileMenu);

    connect(profileMenu, &ProfileMenu::profilePictureChanged, this, &Header::updateProfileButton);

    connect(profileMenu, &ProfileMenu::logoutRequested, this, &Header::logoutRequested);

    updateProfileButton(profileMenu->profilePicture());
}

void Header::setTitle(const QString &title){
    titleLabel->setText(title);
}

void Header::toggleProfileMenu(){
    if (profileMenu->isVisible()) {
        profileMenu->hide();
        return;
    }

    QPoint position = profileButton->mapToGlobal(
        QPoint(profileButton->width(), profileButton->height())
    );

    position.setX(
        position.x() - profileMenu->width()
    );

    profileMenu->move(position);
    profileMenu->show();
}


void Header::updateProfileButton(const QPixmap &picture){
    if (picture.isNull()) {
        // Default profile icon (outline comes from Header/ProfileMenu QSS)
        profileButton->setIcon(QIcon());
        profileButton->setText("👤");
        return;
    }

    QPixmap circular(55, 55);
    circular.fill(Qt::transparent);

    QPainter painter(&circular);
    painter.setRenderHint(QPainter::Antialiasing);

    // Circular clipping area
    QPainterPath path;
    path.addEllipse(QRectF(2, 2, 51, 51));
    painter.setClipPath(path);

    // Draw uploaded picture inside the circle
    QPixmap scaled = picture.scaled(
        51, 51,
        Qt::KeepAspectRatioByExpanding,
        Qt::SmoothTransformation
    );

    painter.drawPixmap(2, 2, scaled);

    // Remove clipping before drawing outline
    painter.setClipping(false);

    // Permanent circular outline
    QPen outline(QColor("#9b8acb"));
    outline.setWidthF(2.5);

    painter.setPen(outline);
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QRectF(2, 2, 51, 51));

    painter.end();

    profileButton->setText("");
    profileButton->setIcon(QIcon(circular));
    profileButton->setIconSize(QSize(55, 55));
}

