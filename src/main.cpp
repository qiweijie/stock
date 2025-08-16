#include "include/mainwindow.h"
#include <QApplication>
#include <QMessageBox>
#include <QDebug>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 设置应用程序样式
    a.setStyle("Fusion");

    // 设置应用程序信息
    a.setApplicationName("股票交易记录软件");
    a.setApplicationVersion("1.0.0");
    a.setOrganizationName("个人开发");
    a.setOrganizationDomain("example.com");
    
    // 设置应用程序图标
    a.setWindowIcon(QIcon(":/app_icon.ico"));

    try {
        MainWindow w;
        w.show();
        return a.exec();
    } catch (const std::exception &e) {
        QMessageBox::critical(nullptr, "错误", QString("程序异常: %1").arg(e.what()));
        qCritical() << "程序异常:" << e.what();
        return 1;
    } catch (...) {
        QMessageBox::critical(nullptr, "错误", "发生未知异常");
        qCritical() << "发生未知异常";
        return 1;
    }
}

