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
QStringList allTypes();           // everything that can be ticked
const QStringList& usualTypes();  // videos and the own playlist: ticked until the person changes it
void registerPlayer(const QString& exe, const QStringList& types = usualTypes(), const QString& root = userSoftware);
int iconId(const QString& extension);    // the icon of a file type in the program, 0 for none
bool isDefault(const QString& extension);  // Windows opens such files with WallPlayer
void unregisterPlayer(const QString& root = userSoftware);
// The registration points to another copy of the program, which must keep it.
bool registeredElsewhere(const QString& exe, const QString& root = userSoftware);
}  // namespace FileTypes
