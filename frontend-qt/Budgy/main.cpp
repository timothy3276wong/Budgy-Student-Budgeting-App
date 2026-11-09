#include "budgy.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    Budgy w;
    w.show();

    return QApplication::exec();
}
