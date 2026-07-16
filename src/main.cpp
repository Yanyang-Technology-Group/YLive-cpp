#include <QApplication>
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Y Live");
    app.setApplicationVersion("1.0.1");
    app.setOrganizationName("晏阳技术组");

    MainWindow w;
    w.show();

    return app.exec();
}
