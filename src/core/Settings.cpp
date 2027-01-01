#include "core/Settings.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFileInfo>
#include <QSaveFile>
#include <algorithm>

namespace {
QJsonObject toJson(const Picture& p) {
    const geom::Geometry& g = p.geometry;
    QJsonArray corners;
    for (const QPointF& c : g.corners) corners << c.x() << c.y();
    return {
        {"crop", QJsonArray{g.cropLeft, g.cropTop, g.cropRight, g.cropBottom}},
        {"rotation", g.rotation},
        {"flipH", g.flipH},
        {"flipV", g.flipV},
        {"fit", static_cast<int>(g.fit)},
        {"scale", QJsonArray{g.scaleX, g.scaleY}},
        {"shift", QJsonArray{g.shiftX, g.shiftY}},
        {"corners", corners},
        {"black", p.color.black},
        {"white", p.color.white},
        {"gamma", p.color.gamma},
        {"contrast", p.color.contrast},
        {"saturation", p.color.saturation},
        {"filter", static_cast<int>(p.filter)},
        {"supersample", p.supersample},
    };
}

// The file can be edited by hand, so every value is limited to what the program can show.
Picture fromJson(const QJsonObject& o) {
    Picture p;
    geom::Geometry& g = p.geometry;
    const auto number = [&o](const char* name, double fallback, double low, double high) {
        return std::clamp(o.value(QLatin1String(name)).toDouble(fallback), low, high);
    };
    const QJsonArray crop = o.value("crop").toArray();
    if (crop.size() == 4) {
        double* values[] = {&g.cropLeft, &g.cropTop, &g.cropRight, &g.cropBottom};
        for (int i = 0; i < 4; ++i) *values[i] = std::clamp(crop[i].toDouble(), 0.0, 0.45);
    }
    g.rotation = static_cast<int>(number("rotation", 0, 0, 270)) / 90 * 90;
    g.flipH = o.value("flipH").toBool();
    g.flipV = o.value("flipV").toBool();
    g.fit = static_cast<geom::Geometry::Fit>(static_cast<int>(number("fit", 0, 0, 2)));
    const QJsonArray scale = o.value("scale").toArray();
    if (scale.size() == 2) {
        g.scaleX = std::clamp(scale[0].toDouble(1), 0.5, 1.5);
        g.scaleY = std::clamp(scale[1].toDouble(1), 0.5, 1.5);
    }
    if (const QJsonArray shift = o.value("shift").toArray(); shift.size() == 2) {
        g.shiftX = std::clamp(shift[0].toDouble(), -1.0, 1.0);
        g.shiftY = std::clamp(shift[1].toDouble(), -1.0, 1.0);
    }
    const QJsonArray corners = o.value("corners").toArray();
    if (corners.size() == 8)
        for (int i = 0; i < 4; ++i) g.corners[i] = {corners[i * 2].toDouble(), corners[i * 2 + 1].toDouble()};
    p.color.black = float(number("black", 0, 0, 0.5));
    p.color.white = float(number("white", 1, 0.5, 1));
    p.color.gamma = float(number("gamma", 1, 0.3, 3));
    p.color.contrast = float(number("contrast", 1, 0, 2));
    p.color.saturation = float(number("saturation", 1, 0, 2));
    p.filter = static_cast<render::Filter>(static_cast<int>(number("filter", 1, 0, 4)));
    p.supersample = o.value("supersample").toBool();
    return p;
}
}  // namespace

QString Settings::profileDir() {
    QString dir = qEnvironmentVariable("WALLPLAYER_PROFILE");
    if (dir.isEmpty()) dir = qEnvironmentVariable("APPDATA") + "/WallPlayer";
    QDir().mkpath(dir);
    return dir;
}

QString Settings::ownPlaylist() { return profileDir() + "/playlist.vwplaylist"; }

QString Settings::currentPlaylist() {
    const QString older = profileDir() + "/playlist.m3u8";
    return !QFile::exists(ownPlaylist()) && QFile::exists(older) ? older : ownPlaylist();
}

void Settings::load() {
    QFile file(profileDir() + "/settings.json");
    if (!file.open(QIODevice::ReadOnly)) return;
    const QJsonObject o = QJsonDocument::fromJson(file.readAll()).object();
    language = o.value("language").toString(language);
    defaultFolder = o.value("defaultFolder").toString();
    lastFolder = o.value("lastFolder").toString();
    const QJsonObject keys = o.value("shortcuts").toObject();
    for (auto it = keys.begin(); it != keys.end(); ++it) {
        QStringList names;
        for (const QJsonValue& v : it.value().toArray()) names << v.toString();
        shortcuts.insert(it.key(), names);
    }
    seeThroughBar = o.value("seeThroughBar").toBool(seeThroughBar);
    seeThroughWindows = o.value("seeThroughWindows").toBool(seeThroughWindows);
    askOnClose = o.value("askBeforeClosing").toBool(askOnClose);  // "askOnClose" was off for everyone before 2.0
    checkDefault = o.value("checkDefault").toBool(checkDefault);
    endWarning = std::clamp(o.value("endWarning").toInt(endWarning), 0, 600);
    pictureSeconds = std::clamp(o.value("pictureSeconds").toInt(pictureSeconds), 1, 3600);
    crosshairWidth = std::clamp(o.value("crosshairWidth").toInt(crosshairWidth), 1, 10);
    const auto colour = [&o](const char* name, QColor& value) {
        const QColor read(o.value(QLatin1String(name)).toString());
        if (read.isValid()) value = read;
    };
    colour("crosshairColor", crosshairColor);
    colour("pictureColor", pictureColor);
    if (o.contains("associate")) {
        associate.clear();
        for (const QJsonValue& v : o.value("associate").toArray()) associate << v.toString();
    }
    volume = std::clamp(o.value("volume").toInt(volume), 0, 100);
    muted = o.value("muted").toBool(muted);
    loop = static_cast<Engine::Loop>(std::clamp(o.value("loop").toInt(static_cast<int>(loop)), 0, 2));
    crosshair = o.value("crosshair").toBool(crosshair);
    linkScale = o.value("linkScale").toBool(linkScale);
    linkCropSides = o.value("linkCropSides").toBool(linkCropSides);
    linkCropEnds = o.value("linkCropEnds").toBool(linkCropEnds);
    const auto presets = [&o](const char* name, QList<Preset>& list) {
        for (const QJsonValue& v : o.value(QLatin1String(name)).toArray())
            if (const QString title = v.toObject().value("name").toString(); !title.isEmpty()) {
                Preset p{title, fromJson(v.toObject()), {}};
                if (const QJsonArray a = v.toObject().value("links").toArray(); a.size() == 3)
                    p.links = Preset::Links{a[0].toBool(), a[1].toBool(), a[2].toBool()};
                list << p;
            }
    };
    presets("colourPresets", colourPresets);
    presets("geometryPresets", geometryPresets);
    secondScreen = static_cast<SecondScreen>(std::clamp(o.value("secondScreen").toInt(), 0, 2));
    outputScreen = o.value("outputScreen").toString();
    const QJsonObject marks = o.value("trims").toObject();
    for (auto it = marks.begin(); it != marks.end(); ++it) {
        const QJsonArray a = it.value().toArray();
        const Trim t{std::max(0.0, a.at(0).toDouble()), std::max(0.0, a.at(1).toDouble())};
        if (t.out == 0 || t.out > t.in) trims.insert(it.key(), t);
    }
    const QJsonObject moved = o.value("windows").toObject();
    for (auto it = moved.begin(); it != moved.end(); ++it) {
        const QJsonArray a = it.value().toArray();
        windows.insert(it.key(), QPoint(a.at(0).toInt(), a.at(1).toInt()));
    }
    const QJsonObject screens = o.value("screens").toObject();
    for (auto it = screens.begin(); it != screens.end(); ++it) pictures.insert(it.key(), fromJson(it.value().toObject()));
    const QJsonObject masked = o.value("masks").toObject();
    for (auto it = masked.begin(); it != masked.end(); ++it) masks.insert(it.key(), mask::fromJson(it.value().toObject()));
    for (const QJsonValue& v : o.value("maskPresets").toArray())
        if (const QString title = v.toObject().value("name").toString(); !title.isEmpty())
            maskPresets << mask::Preset{title, mask::fromJson(v.toObject())};
    maskDisplay = static_cast<mask::Display>(std::clamp(o.value("maskDisplay").toInt(static_cast<int>(maskDisplay)), 0, 3));
    maskOpacity = std::clamp(o.value("maskOpacity").toInt(maskOpacity), 0, 100);
    const int width = o.value("maskOutlineWidth").toInt(maskOutlineWidth);
    maskOutlineWidth = width >= 10 ? 10 : width >= 5 ? 5 : 2;
    colour("maskOutlineColor", maskOutlineColor);
    maskSnap = o.value("maskSnap").toBool(maskSnap);
}

void Settings::save() const {
    QJsonObject screens;
    for (auto it = pictures.begin(); it != pictures.end(); ++it) screens.insert(it.key(), toJson(it.value()));
    QJsonObject masked;
    for (auto it = masks.begin(); it != masks.end(); ++it) masked.insert(it.key(), mask::toJson(it.value()));
    QJsonArray maskSets;
    for (const mask::Preset& p : maskPresets) {
        QJsonObject one = mask::toJson(p.set);
        one.insert("name", p.name);
        maskSets << one;
    }
    QJsonObject marks;
    for (auto it = trims.begin(); it != trims.end(); ++it) marks.insert(it.key(), QJsonArray{it->in, it->out});
    QJsonObject moved;
    for (auto it = windows.begin(); it != windows.end(); ++it) moved.insert(it.key(), QJsonArray{it->x(), it->y()});
    const auto presets = [](const QList<Preset>& list) {
        QJsonArray a;
        for (const Preset& p : list) {
            QJsonObject one = toJson(p.picture);
            one.insert("name", p.name);
            if (p.links) one.insert("links", QJsonArray{p.links->scale, p.links->cropSides, p.links->cropEnds});
            a << one;
        }
        return a;
    };
    QJsonObject keys;
    for (auto it = shortcuts.begin(); it != shortcuts.end(); ++it) keys.insert(it.key(), QJsonArray::fromStringList(*it));
    const QJsonObject o{
        {"shortcuts", keys},
        {"colourPresets", presets(colourPresets)},
        {"geometryPresets", presets(geometryPresets)},
        {"windows", moved},
        {"trims", marks},
        {"language", language},
        {"defaultFolder", defaultFolder},
        {"lastFolder", lastFolder},
        {"seeThroughBar", seeThroughBar},
        {"seeThroughWindows", seeThroughWindows},
        {"askBeforeClosing", askOnClose},
        {"checkDefault", checkDefault},
        {"pictureSeconds", pictureSeconds},
        {"endWarning", endWarning},
        {"crosshairWidth", crosshairWidth},
        {"crosshairColor", crosshairColor.name()},
        {"pictureColor", pictureColor.name()},
        {"associate", QJsonArray::fromStringList(associate)},
        {"volume", volume},
        {"muted", muted},
        {"loop", static_cast<int>(loop)},
        {"crosshair", crosshair},
        {"linkScale", linkScale},
        {"linkCropSides", linkCropSides},
        {"linkCropEnds", linkCropEnds},
        {"secondScreen", static_cast<int>(secondScreen)},
        {"outputScreen", outputScreen},
        {"screens", screens},
        {"masks", masked},
        {"maskPresets", maskSets},
        {"maskDisplay", static_cast<int>(maskDisplay)},
        {"maskOpacity", maskOpacity},
        {"maskOutlineWidth", maskOutlineWidth},
        {"maskOutlineColor", maskOutlineColor.name()},
        {"maskSnap", maskSnap},
    };
    QSaveFile file(profileDir() + "/settings.json");  // an interrupted write keeps the old file
    if (!file.open(QIODevice::WriteOnly)) return;
    file.write(QJsonDocument(o).toJson());
    file.commit();
}

QStringList Settings::readPlaylist(const QString& path, QHash<QString, Trim>* trims) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    const QDir base = QFileInfo(path).absoluteDir();
    QStringList files;
    Trim trim;
    for (const QByteArray& raw : file.readAll().split('\n')) {
        QString line = QString::fromUtf8(raw).trimmed();
        if (line.startsWith(QChar(0xFEFF))) line.remove(0, 1);
        if (line.startsWith("#EXTVLCOPT:start-time=")) {
            trim.in = std::max(0.0, line.section('=', 1).toDouble());
        } else if (line.startsWith("#EXTVLCOPT:stop-time=")) {
            trim.out = std::max(0.0, line.section('=', 1).toDouble());
        } else if (!line.isEmpty() && !line.startsWith('#')) {
            files << QDir::cleanPath(base.absoluteFilePath(QDir::fromNativeSeparators(line)));
            if (trims && (trim.in > 0 || trim.out > 0) && (trim.out == 0 || trim.out > trim.in))
                trims->insert(files.last(), trim);
            trim = {};
        }
    }
    return files;
}

bool Settings::writePlaylist(const QString& path, const QStringList& files, const QHash<QString, Trim>& trims) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write("#EXTM3U\n");
    for (const QString& f : files) {
        const Trim t = trims.value(f);
        if (t.in > 0) file.write("#EXTVLCOPT:start-time=" + QByteArray::number(t.in, 'f', 3) + '\n');
        if (t.out > 0) file.write("#EXTVLCOPT:stop-time=" + QByteArray::number(t.out, 'f', 3) + '\n');
        file.write(QDir::toNativeSeparators(f).toUtf8() + '\n');
    }
    return file.commit();
}
