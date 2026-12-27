#include "instance.h"
#include "window.h"

#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QNetworkProxyFactory>
#include <QSettings>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    dl::configureDesktop();
    QApplication app(argc, argv);
    app.setApplicationName("DropLog");
    app.setApplicationVersion(DROPLOG_VERSION);
    const QDir folder(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    dl::Instance instance(folder.absolutePath());
    const auto result = instance.start();
    if (result == dl::Instance::Result::Forwarded)
        return 0;
    dl::styleApp();
    const auto fail = [](const QString &reason) {
        QMessageBox box(QMessageBox::Critical, "DropLog", reason, QMessageBox::Ok);
        box.setTextFormat(Qt::PlainText);
        dl::darkTitleBar(&box);
        box.exec();
        return 1;
    };
    if (result == dl::Instance::Result::Error)
        return fail("无法连接到已有窗口或锁定本地档案目录。请稍后重试。");
    QNetworkProxyFactory::setUseSystemConfiguration(true);
    dl::Archive archive;
    if (!archive.open(folder.filePath("history.sqlite")))
        return fail("无法打开本地档案。\n" + archive.error());
    QSettings settings(folder.filePath("window.ini"), QSettings::IniFormat);
    dl::Window window(archive, qgetenv("PUBG_API_KEY").trimmed());
    QObject::connect(&instance, &dl::Instance::activateRequested, &window,
                     &dl::DesktopWindow::activateExisting);
    window.restorePlacement(settings.value("geometry").toByteArray());
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &window,
                     [&] { settings.setValue("geometry", window.saveGeometry()); });
    window.show();
    return app.exec();
}
