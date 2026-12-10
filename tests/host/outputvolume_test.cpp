// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The output volume binding against a real PipeWire and WirePlumber, started
// by outputvolume-real.sh in a private runtime folder, with a two-channel
// null sink (tt-test-sink) as the default output.
#include "bindings/outputvolume.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTest>

#include <cmath>

namespace
{
const QString sink = QStringLiteral("tt-test-sink");

/// The sink's channel volumes as PipeWire holds them (linear).
QList<double> channels()
{
    QProcess dump;
    dump.start(QStringLiteral("pw-dump"), {});
    if (!dump.waitForFinished(5000)) {
        return {};
    }
    const QJsonArray objects = QJsonDocument::fromJson(dump.readAllStandardOutput()).array();
    for (const QJsonValue &o : objects) {
        const QJsonObject info = o.toObject().value(QLatin1String("info")).toObject();
        if (info.value(QLatin1String("props")).toObject().value(QLatin1String("node.name")).toString() != sink) {
            continue;
        }
        const QJsonArray props = info.value(QLatin1String("params")).toObject().value(QLatin1String("Props")).toArray();
        for (const QJsonValue &p : props) {
            const QJsonArray volumes = p.toObject().value(QLatin1String("channelVolumes")).toArray();
            if (!volumes.isEmpty()) {
                QList<double> out;
                for (const QJsonValue &v : volumes) {
                    out.append(v.toDouble());
                }
                return out;
            }
        }
    }
    return {};
}

bool setChannels(double left, double right)
{
    const QString props = QStringLiteral("{ channelVolumes: [ %1, %2 ] }").arg(left).arg(right);
    return QProcess::execute(QStringLiteral("pw-cli"), {QStringLiteral("set-param"), sink, QStringLiteral("Props"), props}) == 0;
}
} // namespace

class OutputVolumeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aTurnKeepsTheBalance()
    {
        // Audit CT-29: mixer-api's "volume" sets every channel alike, which
        // would flatten a balance set in Plasma on the first tick.
        OutputVolumeBinding volume;
        QTRY_VERIFY_WITH_TIMEOUT(volume.available(), 10000);
        // Left at 60%, right at 40% (cubic, as Plasma shows them).
        QVERIFY(setChannels(std::pow(0.6, 3), std::pow(0.4, 3)));
        // Some PipeWire versions (1.4.2 on Debian 13) take the parameter from
        // pw-cli without the node holding it: then the balance this test
        // needs cannot be set up here, and the binding is not what failed.
        const auto held = [] {
            const QList<double> c = channels();
            return c.size() == 2 && std::abs(c.at(0) - std::pow(0.6, 3)) < 1e-3 && std::abs(c.at(1) - std::pow(0.4, 3)) < 1e-3;
        };
        for (int i = 0; i < 50 && !held(); ++i) {
            QTest::qWait(100);
        }
        if (!held()) {
            const QList<double> c = channels();
            QSKIP(qPrintable(QStringLiteral("the sink did not take a balance from pw-cli (it holds %1 channel(s): %2)")
                                 .arg(c.size())
                                 .arg(c.isEmpty() ? QStringLiteral("none") : QStringLiteral("%1, %2").arg(c.value(0)).arg(c.value(1)))));
        }
        // The node holds it: the binding must show the loudest channel.
        QTRY_VERIFY2_WITH_TIMEOUT(std::abs(volume.value() - 0.6) < 0.005, qPrintable(QStringLiteral("the binding reads %1").arg(volume.value())), 5000);
        volume.requestValue(0.62);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(volume.value() - 0.62) < 0.005, 5000);
        const QList<double> after = channels();
        QCOMPARE(after.size(), 2);
        // Scaled alike: right stays two thirds of left (0.4 / 0.6, cubic).
        QVERIFY2(std::abs(std::cbrt(after.at(1) / after.at(0)) - 0.4 / 0.6) < 0.01, qPrintable(QStringLiteral("%1 %2").arg(after.at(0)).arg(after.at(1))));
        // With both alike, a request sets both.
        QVERIFY(setChannels(0.125, 0.125));
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(volume.value() - 0.5) < 0.005, 5000);
        volume.requestValue(0.52);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(volume.value() - 0.52) < 0.005, 5000);
        const QList<double> even = channels();
        QCOMPARE(even.size(), 2);
        QVERIFY(std::abs(even.at(0) - even.at(1)) < 1e-4);
    }
};

QTEST_GUILESS_MAIN(OutputVolumeTest)
#include "outputvolume_test.moc"
