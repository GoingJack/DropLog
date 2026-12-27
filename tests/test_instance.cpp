#include "instance.h"

#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>
using namespace dl;

class InstanceTests : public QObject
{
    Q_OBJECT
  private slots:
    void launchers()
    {
        QTemporaryDir profile;
        QVERIFY(profile.isValid());
        {
            Instance owner(profile.path());
            QCOMPARE(owner.start(), Instance::Result::Owner);
            QSignalSpy requests(&owner, &Instance::activateRequested);
            Instance independent(profile.filePath("other"));
            QCOMPARE(independent.start(), Instance::Result::Owner);
            QSignalSpy others(&independent, &Instance::activateRequested);
            QProcess a, b;
            for (auto *child : {&a, &b})
                child->start(QCoreApplication::applicationFilePath(), {"--launch", profile.path()});
            QTRY_COMPARE_WITH_TIMEOUT(requests.count(), 2, 9000);
            for (auto *child : {&a, &b}) {
                QTRY_COMPARE(child->state(), QProcess::NotRunning);
                QCOMPARE(child->exitStatus(), QProcess::NormalExit);
                QCOMPARE(child->exitCode(), 0);
            }
            QCOMPARE(others.count(), 0);
        }
        Instance replacement(profile.path());
        QCOMPARE(replacement.start(), Instance::Result::Owner);
    }

    void staleOwner()
    {
        QTemporaryDir profile;
        QVERIFY(profile.isValid());
        QProcess child;
        child.start(QCoreApplication::applicationFilePath(), {"--owner", profile.path()});
        QVERIFY(child.waitForReadyRead(8000));
        QCOMPARE(child.readLine().trimmed(), QByteArray("ready"));
        child.kill();
        QVERIFY(child.waitForFinished());
        Instance next(profile.path());
        QCOMPARE(next.start(), Instance::Result::Owner);
    }
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const auto args = app.arguments();
    if (args.size() == 3 && (args[1] == "--launch" || args[1] == "--owner")) {
        Instance instance(args[2]);
        const auto result = instance.start();
        if (args[1] == "--launch")
            return result == Instance::Result::Forwarded ? 0 : 1;
        if (result != Instance::Result::Owner)
            return 2;
        QTextStream(stdout) << "ready" << Qt::endl;
        QTimer::singleShot(15000, &app, &QCoreApplication::quit);
        return app.exec();
    }
    InstanceTests suite;
    return QTest::qExec(&suite, argc, argv);
}
#include "test_instance.moc"
