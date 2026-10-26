#include <QApplication>
#include <QMainWindow>
#include "transactionspage.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    QMainWindow window;
    window.setWindowTitle("Transactions");
    window.resize(1024, 720);


    TransactionsPage *txPage = new TransactionsPage(&window);
    window.setCentralWidget(txPage);

    window.show();
    return QApplication::exec();
}