#pragma once
#include <QFileDialog>
#include <QFileInfo>

#include "core/FileTypes.h"
#include "core/Lang.h"

// File windows that offer only what the program can read.
namespace Dialogs {
inline QString filter(const char* name, const QStringList& extensions) {
    QStringList patterns;
    for (const QString& e : extensions) patterns << "*." + e;
    return T(name) + " (" + patterns.join(' ') + ")";
}

// Videos, pictures and playlists.
inline QStringList mediaFiles(QWidget* parent) {
    const QStringList all = FileTypes::videoExtensions() + FileTypes::pictureExtensions() + QStringList{"gif"} +
                            FileTypes::playlistExtensions();
    return QFileDialog::getOpenFileNames(parent, {}, {}, filter("Supported files", all));
}

inline QString openPlaylist(QWidget* parent) {
    return QFileDialog::getOpenFileName(parent, {}, {}, filter("Playlists", FileTypes::playlistExtensions()));
}

inline QString savePlaylist(QWidget* parent) {
    const QString own = FileTypes::playlistExtensions().first();
    QString file = QFileDialog::getSaveFileName(parent, {}, "playlist." + own, filter("Playlists", {own}));
    if (!file.isEmpty() && QFileInfo(file).suffix().compare(own, Qt::CaseInsensitive) != 0) file += "." + own;
    return file;
}
}  // namespace Dialogs
