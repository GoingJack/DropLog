#include "window.h"

#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QNetworkProxyFactory>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("DropLog");
    app.setApplicationVersion(DROPLOG_VERSION);
    dl::styleApp();
    QNetworkProxyFactory::setUseSystemConfiguration(true);
    dl::Archive archive;
    const QDir folder(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    if (!archive.open(folder.filePath("history.sqlite"))) {
        QMessageBox::critical(nullptr, "DropLog", "无法打开本地档案。\n" + archive.error());
        return 1;
    }
    dl::Window window(archive, qgetenv("PUBG_API_KEY").trimmed());
    window.show();
    return app.exec();
}
