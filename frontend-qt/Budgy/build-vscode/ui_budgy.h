/********************************************************************************
** Form generated from reading UI file 'budgy.ui'
**
** Created by: Qt User Interface Compiler version 6.12.0
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_BUDGY_H
#define UI_BUDGY_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>

QT_BEGIN_NAMESPACE

class Ui_Budgy
{
public:

    void setupUi(QWidget *Budgy)
    {
        if (Budgy->objectName().isEmpty())
            Budgy->setObjectName("Budgy");
        Budgy->resize(800, 600);

        retranslateUi(Budgy);

        QMetaObject::connectSlotsByName(Budgy);
    } // setupUi

    void retranslateUi(QWidget *Budgy)
    {
        Budgy->setWindowTitle(QCoreApplication::translate("Budgy", "Budgy", nullptr));
    } // retranslateUi

};

namespace Ui {
    class Budgy: public Ui_Budgy {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_BUDGY_H
