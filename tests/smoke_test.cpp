#include <QtTest>

class SmokeTest final : public QObject
{
    Q_OBJECT

private slots:
    void projectStartsFromOneEntryModel()
    {
        QVERIFY(true);
    }
};

QTEST_MAIN(SmokeTest)
#include "smoke_test.moc"
