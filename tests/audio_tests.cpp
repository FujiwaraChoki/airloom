#include "audio.h"
#include <QtTest>

namespace {
const QString address = "AA:BB:CC:DD:EE:FF";
const QString output = "bluez_output.AA_BB_CC_DD_EE_FF.1";
} // namespace

class AudioTests : public QObject {
    Q_OBJECT
    QTemporaryDir dir;
    QByteArray originalPath = qgetenv("PATH");
    bool write(const QString &name, const QByteArray &data) {
        QFile file(dir.filePath(name));
        return file.open(QIODevice::WriteOnly) && file.write(data) == data.size();
    }
    QByteArray read(const QString &name) {
        QFile file(dir.filePath(name));
        if (!file.open(QIODevice::ReadOnly))
            return {};
        return file.readAll().trimmed();
    }
  private slots:
    void initTestCase() {
        QVERIFY(dir.isValid());
        // Never allow a test invocation to reach the desktop's pactl.
        QVERIFY(write("pactl", R"SH(#!/bin/bash
cd "$AIRLOOM_AUDIO_FIXTURE"
echo "$@" >> calls
case "$1" in
subscribe)
  while read -r event; do echo "Event 'new' on sink #10"; done <events ;;
get-default-sink) /usr/bin/cat default ;;
-f)
  if [[ $4 == sinks ]]; then /usr/bin/cat sinks; else
    echo '[{"index":19,"sink":1},{"index":21,"sink":2}]'
  fi ;;
set-default-sink) echo "$2" >default ;;
move-sink-input) ;;
*) exit 2 ;;
esac
)SH"));
        QVERIFY(QFile::setPermissions(dir.filePath("pactl"),
                                      QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        QCOMPARE(QProcess::execute("mkfifo", {dir.filePath("events")}), 0);
        qputenv("AIRLOOM_AUDIO_FIXTURE", dir.path().toUtf8());
        qputenv("PATH", dir.path().toUtf8());
    }
    void cleanupTestCase() { qputenv("PATH", originalPath); }
    void matchByAddress() {
        auto sinks =
            QJsonDocument::fromJson(
                R"([{"name":"bluez_output.AA_BB_CC_DD_EE_FF.0"},{"name":"headphones","properties":{"api.bluez5.address":"aa:bb:cc:dd:ee:ff","api.bluez5.profile":"a2dp-sink"}}])")
                .array();
        QCOMPARE(Audio::match(sinks, address), "headphones");
        QVERIFY(Audio::match(sinks, "11:22:33:44:55:66").isEmpty());
        QVERIFY(Audio::match(sinks, "").isEmpty());
    }
    void delayedOutputAndRestore() {
        QVERIFY(write("sinks", R"([{"index":1,"name":"speakers"},{"index":2,"name":"other"}])"));
        QVERIFY(write("default", "speakers"));
        QFile events(dir.filePath("events"));
        QVERIFY(events.open(QIODevice::ReadWrite | QIODevice::Unbuffered));
        Audio audio;
        QSignalSpy failures(&audio, &Audio::failure);
        audio.start();
        audio.select(address);
        QTRY_VERIFY(read("calls").contains("get-default-sink"));
        QCOMPARE(read("default"), "speakers");
        QVERIFY(write(
            "sinks",
            R"([{"index":1,"name":"speakers"},{"index":2,"name":"other"},{"index":10,"name":"bluez_output.AA_BB_CC_DD_EE_FF.1"}])"));
        events.write("ready\n");
        QTRY_COMPARE(audio.selected(), address);
        QCOMPARE(read("default"), output.toUtf8());
        QTRY_VERIFY(read("calls").contains("move-sink-input 19 bluez_output."));
        QVERIFY(!read("calls").contains("move-sink-input 21 "));
        audio.release(address);
        QTRY_COMPARE(read("default"), "speakers");
        QTRY_VERIFY(audio.selected().isEmpty());
        audio.select(address);
        QTRY_COMPARE(audio.selected(), address);
        QVERIFY(write("default", "other"));
        events.write("manual\n");
        QTRY_VERIFY(audio.selected().isEmpty());
        audio.release(address);
        QTest::qWait(200);
        QCOMPARE(read("default"), "other");
        QVERIFY(failures.isEmpty());
    }
};
QTEST_GUILESS_MAIN(AudioTests)
#include "audio_tests.moc"
