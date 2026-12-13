#pragma once
#include <QString>
#include <QStringList>

// Registers the program with Windows as a video player for the current user. Windows lets only
// the person choose the default, in Settings; this makes WallPlayer one of the choices.
namespace FileTypes {
const QStringList& videoExtensions();
const QStringList& pictureExtensions();
const QStringList& playlistExtensions();  // the first one is the program's own
inline const QString userSoftware = QStringLiteral("HKEY_CURRENT_USER\\Software");
void registerPlayer(const QString& exe, const QString& root = userSoftware);
void unregisterPlayer(const QString& root = userSoftware);
}  // namespace FileTypes
