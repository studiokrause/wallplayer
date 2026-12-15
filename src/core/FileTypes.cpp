#include "core/FileTypes.h"

#include <QDir>
#include <QSettings>
#include <shlobj.h>
#include <shlwapi.h>

namespace {
// Before 1.5 one type stood for every video and picture; it stays for the people who chose it as the default.
const QString progId = QStringLiteral("WallPlayer.Video");
const QString listId = QStringLiteral("WallPlayer.Playlist");
// Each extension has a type of its own, so that it can show its own icon.
QString typeId(const QString& extension) { return QStringLiteral("WallPlayer.") + extension; }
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

QStringList FileTypes::allTypes() {
    return videoExtensions() + pictureExtensions() + QStringList{playlistExtensions().first()};
}

const QStringList& FileTypes::usualTypes() {
    static const QStringList list = videoExtensions() + QStringList{playlistExtensions().first()};
    return list;
}

int FileTypes::iconId(const QString& extension) {
    const QStringList order = videoExtensions() + pictureExtensions() + QStringList{playlistExtensions().first()};
    const int index = order.indexOf(extension.toLower());
    return index < 0 ? 0 : 101 + index;  // as in res/filetypes.rc
}

bool FileTypes::isDefault(const QString& extension) {
    wchar_t id[260] = {};
    DWORD size = 260;
    const std::wstring dotted = (QStringLiteral(".") + extension).toStdWString();
    if (AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_PROGID, dotted.c_str(), nullptr, id, &size) != S_OK) return false;
    const QString found = QString::fromWCharArray(id);
    // The second form is what Windows writes after "Open with, always".
    return found.startsWith(QStringLiteral("WallPlayer."), Qt::CaseInsensitive) ||
           found.compare(QStringLiteral("Applications\\WallPlayer.exe"), Qt::CaseInsensitive) == 0;
}

void FileTypes::registerPlayer(const QString& exe, const QStringList& types, const QString& root) {
    unregisterPlayer(root);  // types that are no longer ticked must go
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
        const QString own = playlistExtensions().first();
        const auto icon = [&program](const QString& e) { return program + ",-" + QString::number(iconId(e)); };
        for (const QString& e : videoExtensions() + pictureExtensions()) {
            if (!types.contains(e)) continue;
            const QString id = typeId(e);
            reg.setValue("Classes/" + id + "/.", videoExtensions().contains(e) ? "Video (WallPlayer)" : "Picture (WallPlayer)");
            reg.setValue("Classes/" + id + "/DefaultIcon/.", icon(e));
            reg.setValue("Classes/" + id + "/shell/open/command/.", open);
            reg.setValue(application + "/SupportedTypes/." + e, "");
            reg.setValue("Classes/." + e + "/OpenWithProgids/" + id, "");
            reg.setValue("WallPlayer/Capabilities/FileAssociations/." + e, id);
        }
        // The playlist format belongs to this program, so it is claimed outright.
        if (types.contains(own)) {
            reg.setValue("Classes/" + listId + "/.", "WallPlayer playlist");
            reg.setValue("Classes/" + listId + "/DefaultIcon/.", icon(own));
            reg.setValue("Classes/" + listId + "/shell/open/command/.", open);
            reg.setValue("Classes/." + own + "/.", listId);
            reg.setValue(application + "/SupportedTypes/." + own, "");
            reg.setValue("WallPlayer/Capabilities/FileAssociations/." + own, listId);
        }
        reg.setValue("RegisteredApplications/WallPlayer", "Software\\WallPlayer\\Capabilities");
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

bool FileTypes::registeredElsewhere(const QString& exe, const QString& root) {
    const QSettings reg(root, QSettings::NativeFormat);
    const QString command = reg.value(application + "/shell/open/command/.").toString();
    return !command.isEmpty() && !command.startsWith('"' + QDir::toNativeSeparators(exe) + '"', Qt::CaseInsensitive);
}

void FileTypes::unregisterPlayer(const QString& root) {
    {
        QSettings reg(root, QSettings::NativeFormat);
        reg.remove("Classes/" + progId);
        reg.remove(application);
        reg.remove("Classes/" + listId);
        reg.remove("Classes/." + playlistExtensions().first());
        // Only our own entry: the extension keys belong to everybody.
        for (const QString& e : videoExtensions() + pictureExtensions()) {
            reg.remove("Classes/" + typeId(e));
            reg.remove("Classes/." + e + "/OpenWithProgids/" + typeId(e));
            reg.remove("Classes/." + e + "/OpenWithProgids/" + progId);
        }
        reg.remove("WallPlayer/Capabilities");
        reg.remove("RegisteredApplications/WallPlayer");
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
