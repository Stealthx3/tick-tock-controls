// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The output volume binding against a real PipeWire and WirePlumber, started
// by outputvolume-real.sh in a private runtime folder, with a two-channel
// null sink (tt-test-sink) as the default output.
#include "bindings/outputvolume.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDeadlineTimer>
#include <QProcess>
#include <QRegularExpression>
#include <QTest>
#include <QThread>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <vector>

namespace ticktock::controls::testing
{
extern std::chrono::steady_clock::time_point volumeMissedUntil;
extern int volumeBlindConnections;
} // namespace ticktock::controls::testing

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
/// The test microphone, as outputvolume-real.sh makes it.
bool createMicrophone()
{
    const QString props = qEnvironmentVariable("TT_TEST_SOURCE");
    return !props.isEmpty() && QProcess::execute(QStringLiteral("pw-cli"), {QStringLiteral("create-node"), QStringLiteral("adapter"), props}) == 0;
}

/// pw-cli commands run one after another without blocking the event loop
/// (the binding must see each change as it comes): a device coming and going
/// as a waking monitor's or a USB device's does.
class Churn
{
public:
    ~Churn()
    {
        settle(10000);
    }
    void send(const QStringList &args)
    {
        m_queue.append(args);
        startNext();
    }
    /// The output gone, and back after `gapMs` (by a shell: the gap is
    /// kept while this process is busy).
    void replaceSink(int gapMs)
    {
        m_queue.append({QStringLiteral("sh"),
                        QStringLiteral("-c"),
                        QStringLiteral("pw-cli destroy %1 && sleep %2 && pw-cli create-node adapter \"$TT_TEST_SINK\"").arg(sink).arg(gapMs / 1000.0)});
        startNext();
    }
    /// Waits for every queued command to have run.
    bool settle(int ms)
    {
        QDeadlineTimer deadline(ms);
        while ((m_cli || !m_queue.isEmpty()) && !deadline.hasExpired()) {
            QTest::qWait(10);
        }
        return !m_cli && m_queue.isEmpty();
    }
    int done() const
    {
        return m_done;
    }

private:
    void startNext()
    {
        if (m_cli || m_queue.isEmpty()) {
            return;
        }
        m_cli = std::make_unique<QProcess>();
        m_cli->setProcessChannelMode(QProcess::ForwardedErrorChannel);
        m_cli->setStandardOutputFile(QProcess::nullDevice());
        QObject::connect(m_cli.get(), &QProcess::finished, m_cli.get(), [this](int code) {
            m_done += code == 0;
            m_cli.release()->deleteLater();
            startNext();
        });
        QStringList args = m_queue.takeFirst();
        const QString program = args.first() == QLatin1String("sh") ? args.takeFirst() : QStringLiteral("pw-cli");
        m_cli->start(program, args);
    }

    QList<QStringList> m_queue;
    std::unique_ptr<QProcess> m_cli;
    int m_done = 0;
};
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

    void anExactRequestKeepsItsValue()
    {
        // The Timepiece scrolls in Plasma's 5% steps (timepiece#155): an
        // exact request is kept, where the 2% grid made 55% into 56%. A
        // control's own request still takes the grid (rule 2.10).
        OutputVolumeBinding volume;
        QTRY_VERIFY_WITH_TIMEOUT(volume.available(), 10000);
        volume.requestValue(0.5);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(volume.value() - 0.5) < 0.001, 5000);
        volume.requestExact(0.55);
        QTRY_VERIFY2_WITH_TIMEOUT(std::abs(volume.value() - 0.55) < 0.001, qPrintable(QString::number(volume.value())), 5000);
        volume.requestValue(0.55);
        QTRY_VERIFY2_WITH_TIMEOUT(std::abs(volume.value() - 0.56) < 0.001, qPrintable(QString::number(volume.value())), 5000);
        // Still kept to the range.
        volume.requestExact(1.3);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(volume.value() - 1.0) < 0.001, 5000);
        volume.requestExact(0.5);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(volume.value() - 0.5) < 0.001, 5000);
    }

    void plasmasRaisedMaximumReaches150()
    {
        // Plasma's "Raise maximum volume" (plasmaparc [General]
        // RaiseMaximumVolume): up to 150%, as plasma-pa's sliders; off, 100%.
        OutputVolumeBinding volume;
        QTRY_VERIFY_WITH_TIMEOUT(volume.available(), 10000);
        volume.requestExact(0.5);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(volume.value() - 0.5) < 0.001, 5000);
        QCOMPARE(volume.maximum(), 1.0);
        KSharedConfig::Ptr pa = KSharedConfig::openConfig(QStringLiteral("plasmaparc"), KConfig::NoGlobals);
        pa->group(QStringLiteral("General")).writeEntry("RaiseMaximumVolume", true, KConfig::Notify);
        pa->sync();
        QTRY_COMPARE_WITH_TIMEOUT(volume.maximum(), 1.5, 5000);
        QCOMPARE(volume.ceiling(), 1.5);
        volume.requestExact(1.4);
        QTRY_VERIFY2_WITH_TIMEOUT(std::abs(volume.value() - 1.4) < 0.001, qPrintable(QString::number(volume.value())), 5000);
        volume.requestExact(2.0);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(volume.value() - 1.5) < 0.001, 5000);
        // Off again, at 50%: back to 100%.
        volume.requestExact(0.5);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(volume.value() - 0.5) < 0.001, 5000);
        pa->group(QStringLiteral("General")).writeEntry("RaiseMaximumVolume", false, KConfig::Notify);
        pa->sync();
        QTRY_COMPARE_WITH_TIMEOUT(volume.maximum(), 1.0, 5000);
    }

    void theInputVolumeIsTheDefaultSource()
    {
        // The microphone glyph scrolls too: "input-volume", the default
        // source's volume, and "input-mute".
        InputVolumeBinding mic;
        QCOMPARE(QString::fromStdString(mic.description().id), QStringLiteral("input-volume"));
        QCOMPARE(mic.toggleBindingId(), QStringLiteral("input-mute"));
        QTRY_VERIFY_WITH_TIMEOUT(mic.available(), 10000);
        QCOMPARE(mic.labelText(), QStringLiteral("Test microphone"));
        mic.requestExact(0.35);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(mic.value() - 0.35) < 0.001, 5000);
        QProcess wpctl;
        wpctl.start(QStringLiteral("wpctl"), {QStringLiteral("get-volume"), QStringLiteral("@DEFAULT_AUDIO_SOURCE@")});
        QVERIFY(wpctl.waitForFinished(5000));
        QVERIFY2(QString::fromUtf8(wpctl.readAllStandardOutput()).contains(QLatin1String("0.35")), "wpctl does not read 0.35 on the default source");
        mic.requestToggled(true);
        QTRY_VERIFY_WITH_TIMEOUT(mic.toggled(), 5000);
        mic.requestToggled(false);
        QTRY_VERIFY_WITH_TIMEOUT(!mic.toggled(), 5000);
        // The output is untouched.
        OutputVolumeBinding out;
        QTRY_VERIFY_WITH_TIMEOUT(out.available(), 10000);
        QVERIFY(out.labelText() != mic.labelText());
    }

    void withoutAMicrophoneTheSpeakersStayAlone()
    {
        // With no microphone, WirePlumber's default source is the speakers'
        // monitor: the input binding must be unavailable, not turn them up
        // and down (found on WirePlumber 0.5.8, 2026-12-15).
        InputVolumeBinding mic;
        OutputVolumeBinding out;
        QTRY_VERIFY_WITH_TIMEOUT(mic.available(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(out.available(), 10000);
        out.requestExact(0.5);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(out.value() - 0.5) < 0.001, 5000);
        QCOMPARE(QProcess::execute(QStringLiteral("pw-cli"), {QStringLiteral("destroy"), QStringLiteral("tt-test-source")}), 0);
        QTRY_VERIFY_WITH_TIMEOUT(!mic.available(), 10000);
        mic.requestExact(0.9);
        mic.requestToggled(true);
        QTest::qWait(500);
        QVERIFY2(std::abs(out.value() - 0.5) < 0.001, qPrintable(QString::number(out.value())));
        QVERIFY(!out.toggled());
        // One plugged in later is picked up.
        QVERIFY(createMicrophone());
        QTRY_VERIFY_WITH_TIMEOUT(mic.available(), 10000);
        QCOMPARE(mic.labelText(), QStringLiteral("Test microphone"));
    }

    void aMissedReadIsReadAgain()
    {
        // The mixer has no volume for the default output yet, and nothing
        // announces when it has (its object manager lagging behind the
        // default-nodes API's): the binding reads again until it can, and
        // says so once.
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("mixer has no volume for the default output .* trying again")));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("default output is readable again")));
        ticktock::controls::testing::volumeMissedUntil = std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
        OutputVolumeBinding volume;
        QTRY_VERIFY_WITH_TIMEOUT(volume.available(), 10000);
        QVERIFY(std::chrono::steady_clock::now() >= ticktock::controls::testing::volumeMissedUntil);
        QCOMPARE(volume.labelText(), QStringLiteral("Test speakers"));
    }

    void aMixerThatNeverReadsIsReplaced()
    {
        // The mixer never gets the default output (its object manager's
        // activation of the node aborted): after a few tries the binding
        // connects afresh, with a mixer of its own again.
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("mixer has no volume for the default output .* trying again")));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("still not readable after 6 tries; connecting to PipeWire afresh")));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("default output is readable again")));
        ticktock::controls::testing::volumeBlindConnections = 1;
        OutputVolumeBinding volume;
        QTRY_VERIFY_WITH_TIMEOUT(volume.available(), 20000);
        QCOMPARE(ticktock::controls::testing::volumeBlindConnections, 0);
        volume.requestExact(0.45);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(volume.value() - 0.45) < 0.001, 5000);
    }

    void survivesDeviceChurn_data()
    {
        QTest::addColumn<bool>("another");
        QTest::addColumn<bool>("playing");
        QTest::addColumn<bool>("busy");
        QTest::newRow("alone") << false << false << false;
        QTest::newRow("beside another output") << true << false << false;
        QTest::newRow("playing") << true << true << false;
        QTest::newRow("while busy") << true << true << true;
    }
    void survivesDeviceChurn()
    {
        // A waking monitor or a USB device: the default output destroyed and
        // made again under the same name, quickly and repeatedly, sometimes
        // with no output at all for a moment, also while a binding starts.
        // Each binding must end available on it, however the WirePlumber
        // APIs' own object managers lagged (fault of 2026-12-20).
        QFETCH(bool, another);
        QFETCH(bool, playing);
        QFETCH(bool, busy);
        const int rounds = qEnvironmentVariableIntValue("TT_CHURN_ROUNDS") ? qEnvironmentVariableIntValue("TT_CHURN_ROUNDS") : 40;
        Churn churn;
        if (another) {
            churn.send({QStringLiteral("create-node"), QStringLiteral("adapter"),
                        QStringLiteral("{ factory.name=support.null-audio-sink node.name=tt-test-other node.description=\"Other speakers\" "
                                       "media.class=Audio/Sink audio.position=[ FL FR ] object.linger=true node.always-process=true priority.session=500 }")});
        }
        if (playing) {
            // Something playing, linked to the output and linked again
            // whenever it comes back.
            churn.send({QStringLiteral("create-node"), QStringLiteral("adapter"),
                        QStringLiteral("{ factory.name=audiotestsrc node.name=tt-test-player media.class=Stream/Output/Audio "
                                       "node.autoconnect=true object.linger=true audio.position=[ FL FR ] }")});
        }
        std::vector<std::unique_ptr<OutputVolumeBinding>> bindings;
        bindings.push_back(std::make_unique<OutputVolumeBinding>());
        QTRY_VERIFY_WITH_TIMEOUT(bindings.front()->available(), 10000);
        quint32 seed = 1;
        const auto next = [&seed](int n) {
            seed = seed * 1103515245 + 12345;
            return int((seed >> 16) % n);
        };
        for (int r = 0; r < rounds; ++r) {
            churn.replaceSink(next(4) == 0 ? 0 : next(60)); // sometimes back at once, else after a gap
            if (r % 8 == 3) {
                bindings.push_back(std::make_unique<OutputVolumeBinding>()); // one starting meanwhile
            }
            if (busy) {
                QThread::msleep(next(300)); // as at login: the event loop held up while it all happens
            }
            QVERIFY(churn.settle(10000));
            QTest::qWait(next(80));
        }
        QVERIFY(churn.settle(30000));
        QCOMPARE(churn.done(), rounds + (another ? 1 : 0) + (playing ? 1 : 0));
        // Quiet again, the output there: every binding follows it.
        QTRY_VERIFY_WITH_TIMEOUT(QProcess::execute(QStringLiteral("wpctl"), {QStringLiteral("inspect"), QStringLiteral("@DEFAULT_AUDIO_SINK@")}) == 0, 10000);
        const auto stuck = [&bindings] {
            return std::count_if(bindings.begin(), bindings.end(), [](const auto &b) {
                return !b->available() || b->labelText() != QLatin1String("Test speakers");
            });
        };
        QTRY_COMPARE_WITH_TIMEOUT(stuck(), 0, 10000);
        qInfo() << "after" << rounds << "rounds, all" << bindings.size() << "bindings on the output";
        // And it is the live node: a request reaches it.
        bindings.front()->requestExact(0.4);
        QTRY_VERIFY_WITH_TIMEOUT(std::abs(bindings.front()->value() - 0.4) < 0.001, 5000);
        if (playing) {
            churn.send({QStringLiteral("destroy"), QStringLiteral("tt-test-player")});
        }
        if (another) {
            churn.send({QStringLiteral("destroy"), QStringLiteral("tt-test-other")});
        }
        QVERIFY(churn.settle(10000));
    }
};

QTEST_GUILESS_MAIN(OutputVolumeTest)
#include "outputvolume_test.moc"
