#include <QApplication>
#include "transactionspage.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    TransactionsPage page;
    page.setWindowTitle("Budgy - Transactions");
    page.resize(1100, 800);
    page.show();

    return app.exec();
}
