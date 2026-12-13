#include <QDir>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include "core/FileTypes.h"
#include "core/Settings.h"

class PathsTest : public QObject {
    Q_OBJECT
private slots:
    void playlistKeepsNetworkAndLongPaths() {
        QTemporaryDir dir;
        const QString list = dir.filePath("list.vwplaylist");
        const QStringList files{"//server/share/films/Zażółć gęślą.mp4",
                                "C:/" + QString("very long folder name/").repeated(20) + "film.mp4"};
        QVERIFY(files[1].size() > 260);
        QVERIFY(Settings::writePlaylist(list, files));
        QCOMPARE(Settings::readPlaylist(list), files);
    }

    // Writes under a key of its own, never into the real associations.
    void registrationComesAndGoes() {
        const QString root = "HKEY_CURRENT_USER\\Software\\WallPlayer-selftest";
        FileTypes::registerPlayer("C:/Program Files/WallPlayer/WallPlayer.exe", {"mp4", "mkv", "png", "vwplaylist"}, root);
        {
            QSettings reg(root, QSettings::NativeFormat);
            QCOMPARE(reg.value("Classes/WallPlayer.Video/shell/open/command/.").toString(),
                     QString("\"C:\\Program Files\\WallPlayer\\WallPlayer.exe\" \"%1\""));
            QCOMPARE(reg.value("WallPlayer/Capabilities/FileAssociations/.mp4").toString(), QString("WallPlayer.Video"));
            QVERIFY(reg.contains("Classes/.mkv/OpenWithProgids/WallPlayer.Video"));
            QCOMPARE(reg.value("Classes/.vwplaylist/.").toString(), QString("WallPlayer.Playlist"));
            QVERIFY(reg.contains("Classes/.png/OpenWithProgids/WallPlayer.Video"));
            QVERIFY(!reg.contains("Classes/.avi/OpenWithProgids/WallPlayer.Video"));  // not ticked
        }
        QVERIFY(!FileTypes::isDefault("wallplayer-selftest"));
        // Ticking fewer types takes the others away.
        FileTypes::registerPlayer("C:/WallPlayer.exe", {"mp4"}, root);
        {
            QSettings reg(root, QSettings::NativeFormat);
            QVERIFY(!reg.contains("Classes/.mkv/OpenWithProgids/WallPlayer.Video"));
            QVERIFY(!reg.contains("Classes/.vwplaylist/."));
        }
        QVERIFY(!FileTypes::registeredElsewhere("C:/WallPlayer.exe", root));
        QVERIFY(FileTypes::registeredElsewhere("C:/Program Files/WallPlayer/WallPlayer.exe", root));
        FileTypes::unregisterPlayer(root);
        QVERIFY(!FileTypes::registeredElsewhere("C:/WallPlayer.exe", root));
        QSettings reg(root, QSettings::NativeFormat);
        QVERIFY(!reg.contains("RegisteredApplications/WallPlayer"));
        QVERIFY(!reg.contains("Classes/WallPlayer.Video/."));
        QVERIFY(!reg.contains("Classes/.vwplaylist/."));
        reg.clear();
        QSettings("HKEY_CURRENT_USER\\Software", QSettings::NativeFormat).remove("WallPlayer-selftest");
    }
};

QTEST_APPLESS_MAIN(PathsTest)
#include "paths_test.moc"
