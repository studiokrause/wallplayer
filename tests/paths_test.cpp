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

    // Colour and geometry presets keep their order and values.
    void presetsComeBack() {
        QTemporaryDir dir;
        qputenv("WALLPLAYER_PROFILE", dir.path().toUtf8());
        Settings s;
        Preset hall{"Ratusz & wieża", {}, {}}, dusk{"Zmierzch", {}, {}};
        hall.picture.geometry.corners[1] = {0.9, 0.1};
        hall.picture.geometry.shiftX = -0.75;
        hall.picture.geometry.shiftY = 0.5;
        hall.picture.geometry.scaleX = 0.71;
        hall.picture.geometry.scaleY = 1.2;
        hall.picture.geometry.cropLeft = 0.1;
        hall.picture.geometry.cropBottom = 0.2;
        hall.picture.geometry.rotation = 270;
        hall.picture.geometry.flipV = true;
        hall.picture.geometry.fit = geom::Geometry::Fit::Cover;
        hall.picture.filter = render::Filter::Mitchell;
        hall.picture.supersample = true;
        hall.links = Preset::Links{false, true, false};
        dusk.picture.color.gamma = 1.5f;
        s.geometryPresets << hall << Preset{"A", {}, {}};
        s.colourPresets << dusk;
        s.save();
        Settings read;
        read.load();
        qunsetenv("WALLPLAYER_PROFILE");
        QCOMPARE(read.geometryPresets.size(), 2);
        QCOMPARE(read.geometryPresets[0].name, hall.name);
        QVERIFY(read.geometryPresets[0].picture == hall.picture);
        QVERIFY(read.geometryPresets[0].links == hall.links);
        QVERIFY(!read.geometryPresets[1].links);  // as in a file of an older version
        QCOMPARE(read.colourPresets.size(), 1);
        QVERIFY(read.colourPresets[0].picture == dusk.picture);
    }

    // Writes under a key of its own, never into the real associations.
    void registrationComesAndGoes() {
        const QString root = "HKEY_CURRENT_USER\\Software\\WallPlayer-selftest";
        FileTypes::registerPlayer("C:/Program Files/WallPlayer/WallPlayer.exe", {"mp4", "mkv", "png", "vwplaylist"}, root);
        {
            QSettings reg(root, QSettings::NativeFormat);
            QCOMPARE(reg.value("Classes/WallPlayer.Video/shell/open/command/.").toString(),
                     QString("\"C:\\Program Files\\WallPlayer\\WallPlayer.exe\" \"%1\""));
            QCOMPARE(reg.value("WallPlayer/Capabilities/FileAssociations/.mp4").toString(), QString("WallPlayer.mp4"));
            QVERIFY(reg.contains("Classes/.mkv/OpenWithProgids/WallPlayer.mkv"));
            QCOMPARE(reg.value("Classes/WallPlayer.mkv/shell/open/command/.").toString(),
                     QString("\"C:\\Program Files\\WallPlayer\\WallPlayer.exe\" \"%1\""));
            // Every type points to its own icon in the program.
            QCOMPARE(reg.value("Classes/WallPlayer.mkv/DefaultIcon/.").toString(),
                     QString("\"C:\\Program Files\\WallPlayer\\WallPlayer.exe\",-%1").arg(FileTypes::iconId("mkv")));
            QCOMPARE(reg.value("Classes/WallPlayer.png/.").toString(), QString("Picture (WallPlayer)"));
            QCOMPARE(reg.value("Classes/.vwplaylist/.").toString(), QString("WallPlayer.Playlist"));
            QVERIFY(reg.contains("Classes/.png/OpenWithProgids/WallPlayer.png"));
            QVERIFY(!reg.contains("Classes/.avi/OpenWithProgids/WallPlayer.avi"));  // not ticked
        }
        QVERIFY(!FileTypes::isDefault("wallplayer-selftest"));
        // Ticking fewer types takes the others away.
        FileTypes::registerPlayer("C:/WallPlayer.exe", {"mp4"}, root);
        {
            QSettings reg(root, QSettings::NativeFormat);
            QVERIFY(!reg.contains("Classes/.mkv/OpenWithProgids/WallPlayer.mkv"));
            QVERIFY(!reg.contains("Classes/WallPlayer.mkv/."));
            QVERIFY(!reg.contains("Classes/.vwplaylist/."));
        }
        QVERIFY(!FileTypes::registeredElsewhere("C:/WallPlayer.exe", root));
        QVERIFY(FileTypes::registeredElsewhere("C:/Program Files/WallPlayer/WallPlayer.exe", root));
        FileTypes::unregisterPlayer(root);
        QVERIFY(!FileTypes::registeredElsewhere("C:/WallPlayer.exe", root));
        QSettings reg(root, QSettings::NativeFormat);
        QVERIFY(!reg.contains("RegisteredApplications/WallPlayer"));
        QVERIFY(!reg.contains("Classes/WallPlayer.Video/."));
        QVERIFY(!reg.contains("Classes/WallPlayer.mp4/."));
        QVERIFY(!reg.contains("Classes/.vwplaylist/."));
        reg.clear();
        QSettings("HKEY_CURRENT_USER\\Software", QSettings::NativeFormat).remove("WallPlayer-selftest");
    }
};

QTEST_APPLESS_MAIN(PathsTest)
#include "paths_test.moc"
