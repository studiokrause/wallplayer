#include "core/FileTypes.h"

#include <QDir>
#include <QSettings>
#include <shlobj.h>

namespace {
const QString progId = QStringLiteral("WallPlayer.Video");
const QString listId = QStringLiteral("WallPlayer.Playlist");
const QString application = QStringLiteral("Classes/Applications/WallPlayer.exe");
}  // namespace

const QStringList& FileTypes::videoExtensions() {
    static const QStringList list{"mp4", "mov", "mkv", "avi", "webm", "m4v", "mpg",  "mpeg", "ts",
                                  "m2ts", "mts", "wmv", "flv", "mxf",  "ogv", "3gp", "m2v",  "vob"};
    return list;
}

const QStringList& FileTypes::pictureExtensions() {
    static const QStringList list{"jpg", "jpeg", "png", "bmp", "webp", "tif", "tiff"};
    return list;
}

const QStringList& FileTypes::playlistExtensions() {
    static const QStringList list{"vwplaylist", "m3u8", "m3u"};
    return list;
}

void FileTypes::registerPlayer(const QString& exe, const QString& root) {
    {
        QSettings reg(root, QSettings::NativeFormat);
        const QString program = '"' + QDir::toNativeSeparators(exe) + '"';
        const QString open = program + " \"%1\"";
        reg.setValue("Classes/" + progId + "/.", "Video (WallPlayer)");
        reg.setValue("Classes/" + progId + "/DefaultIcon/.", program + ",0");
        reg.setValue("Classes/" + progId + "/shell/open/command/.", open);
        reg.setValue(application + "/shell/open/command/.", open);
        reg.setValue("WallPlayer/Capabilities/ApplicationName", "WallPlayer");
        reg.setValue("WallPlayer/Capabilities/ApplicationDescription", "Video player for projectors");
        for (const QString& e : videoExtensions()) {
            reg.setValue(application + "/SupportedTypes/." + e, "");
            reg.setValue("Classes/." + e + "/OpenWithProgids/" + progId, "");
            reg.setValue("WallPlayer/Capabilities/FileAssociations/." + e, progId);
        }
        // The playlist format belongs to this program, so it is claimed outright.
        const QString list = playlistExtensions().first();
        reg.setValue("Classes/" + listId + "/.", "WallPlayer playlist");
        reg.setValue("Classes/" + listId + "/DefaultIcon/.", program + ",0");
        reg.setValue("Classes/" + listId + "/shell/open/command/.", open);
        reg.setValue("Classes/." + list + "/.", listId);
        reg.setValue(application + "/SupportedTypes/." + list, "");
        reg.setValue("WallPlayer/Capabilities/FileAssociations/." + list, listId);
        reg.setValue("RegisteredApplications/WallPlayer", "Software\\WallPlayer\\Capabilities");
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

void FileTypes::unregisterPlayer(const QString& root) {
    {
        QSettings reg(root, QSettings::NativeFormat);
        reg.remove("Classes/" + progId);
        reg.remove(application);
        reg.remove("Classes/" + listId);
        reg.remove("Classes/." + playlistExtensions().first());
        // Only our own entry: the extension keys belong to everybody.
        for (const QString& e : videoExtensions()) reg.remove("Classes/." + e + "/OpenWithProgids/" + progId);
        reg.remove("WallPlayer/Capabilities");
        reg.remove("RegisteredApplications/WallPlayer");
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
