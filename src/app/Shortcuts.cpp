#include "app/Shortcuts.h"

#include <QKeyEvent>

namespace Shortcuts {
namespace {
QHash<Action, QList<QKeySequence>>& table() {
    static QHash<Action, QList<QKeySequence>> keys = [] {
        QHash<Action, QList<QKeySequence>> all;
        for (const Section& s : sections())
            for (const Entry& e : s.entries) all.insert(e.action, e.defaults);
        return all;
    }();
    return keys;
}
}  // namespace

const QList<Section>& sections() {
    static const QList<Section> all{
        {"Playback",
         {{Action::PlayPause, "playPause", "Play / pause", {Qt::Key_Space}},
          {Action::Stop, "stop", "Stop", {Qt::Key_V}},
          {Action::Previous, "previous", "Previous file on the list", {Qt::Key_Z, Qt::Key_PageUp}},
          {Action::Next, "next", "Next file on the list", {Qt::Key_B, Qt::Key_PageDown}},
          {Action::PlaySelected, "playSelected", "Play the highlighted file", {Qt::Key_Return}},
          {Action::Back, "back", "Back 5 s", {Qt::Key_Left}},
          {Action::Forward, "forward", "Fwd 5 s", {Qt::Key_Right}},
          {Action::Loop, "loop", "Loop", {Qt::Key_R}},
          {Action::VolumeUp, "louder", "Louder", {Qt::Key_Up}},
          {Action::VolumeDown, "quieter", "Quieter", {Qt::Key_Down}},
          {Action::Mute, "mute", "Mute", {Qt::Key_M}}}},
        {"Files",
         {{Action::OpenFiles, "open", "Open a file or a playlist", {Qt::Key_L, Qt::CTRL | Qt::Key_O}},
          {Action::AddFolder, "addFolder", "Add folder", {Qt::SHIFT | Qt::Key_L}},
          {Action::MarkIn, "markIn", "In point", {Qt::Key_I}},
          {Action::MarkOut, "markOut", "Out point", {Qt::Key_O}},
          {Action::ClearMarks, "clearMarks", "Clear In/Out", {Qt::Key_X}}}},
        {"Picture settings",
         {{Action::Colour, "colour", "Colour", {Qt::Key_C}},
          {Action::Geometry, "geometry", "Geometry", {Qt::Key_G}},
          {Action::Masks, "masks", "Masks", {Qt::Key_K}},
          {Action::DuplicateMask, "duplicateMask", "Duplicate the selected mask", {Qt::CTRL | Qt::Key_D}},
          {Action::GroupMasks, "groupMasks", "Group the selected masks", {Qt::CTRL | Qt::Key_G}},
          {Action::UngroupMasks, "ungroupMasks", "Ungroup the selected masks", {Qt::CTRL | Qt::SHIFT | Qt::Key_G}},
          {Action::RenameMask, "renameMask", "Rename the selected mask", {Qt::Key_F2}},
          {Action::TestCard, "testCard", "Test card", {Qt::Key_T}},
          {Action::Blackout, "blackout", "Blackout", {Qt::Key_D}},
          {Action::Undo, "undo", "Undo", {Qt::CTRL | Qt::Key_Z}},
          {Action::Redo, "redo", "Redo", {Qt::CTRL | Qt::Key_Y, Qt::CTRL | Qt::SHIFT | Qt::Key_Z}}}},
        {"Windows and screens",
         {{Action::ToggleUi, "toggleUi", "Show or hide the controls", {Qt::Key_Tab}},
          {Action::Playlist, "playlist", "Playlist", {Qt::Key_P}},
          {Action::AppSettings, "settings", "Settings", {Qt::CTRL | Qt::Key_P, Qt::CTRL | Qt::Key_Comma}},
          {Action::FullScreen, "fullScreen", "Full screen or a window", {Qt::Key_F, Qt::Key_F11}},
          {Action::Monitor1, "monitor1", "Picture on monitor 1", {Qt::CTRL | Qt::Key_1}},
          {Action::Monitor2, "monitor2", "Picture on monitor 2", {Qt::CTRL | Qt::Key_2}},
          {Action::Monitor3, "monitor3", "Picture on monitor 3", {Qt::CTRL | Qt::Key_3}},
          {Action::Monitor4, "monitor4", "Picture on monitor 4", {Qt::CTRL | Qt::Key_4}},
          {Action::Quit, "quit", "Close the program", {Qt::ALT | Qt::Key_F4, Qt::CTRL | Qt::Key_Q}}}},
    };
    return all;
}

void load(const Changes& changes) {
    reset();
    for (const Section& s : sections())
        for (const Entry& e : s.entries) {
            const auto it = changes.constFind(QString::fromLatin1(e.id));
            if (it == changes.constEnd()) continue;
            QList<QKeySequence> keys;
            for (const QString& name : *it) {
                const QKeySequence key = QKeySequence::fromString(name, QKeySequence::PortableText);
                if (key.count() == 1 && key[0].key() != Qt::Key_unknown && !reserved(key) && keys.size() < perAction) keys << key;
            }
            table().insert(e.action, keys);
        }
}

Changes changes() {
    Changes out;
    for (const Section& s : sections())
        for (const Entry& e : s.entries) {
            if (table().value(e.action) == e.defaults) continue;
            QStringList names;
            for (const QKeySequence& key : table().value(e.action)) names << key.toString(QKeySequence::PortableText);
            out.insert(QString::fromLatin1(e.id), names);
        }
    return out;
}

QList<QKeySequence> keys(Action action) { return table().value(action); }

void set(Action action, int index, const QKeySequence& key) {
    if (!key.isEmpty())
        for (QList<QKeySequence>& other : table()) other.removeAll(key);
    QList<QKeySequence>& mine = table()[action];
    if (key.isEmpty()) {
        if (index < mine.size()) mine.removeAt(index);
    } else if (index < mine.size()) {
        mine[index] = key;
    } else {
        mine << key;
    }
}

void reset() {
    for (const Section& s : sections())
        for (const Entry& e : s.entries) table().insert(e.action, e.defaults);
}

const Entry* find(const QKeySequence& key) {
    if (key.isEmpty()) return nullptr;
    for (const Section& s : sections())
        for (const Entry& e : s.entries)
            if (table().value(e.action).contains(key)) return &e;
    return nullptr;
}

bool reserved(const QKeySequence& key) {
    for (const QKeySequence& fixed : {QKeySequence(Qt::Key_Escape), QKeySequence(Qt::Key_Insert),
                                      QKeySequence(Qt::SHIFT | Qt::Key_Insert), QKeySequence(Qt::Key_Delete)})
        if (key == fixed) return true;
    return false;
}

QKeySequence pressed(const QKeyEvent& e) {
    const int key = e.key() == Qt::Key_Enter ? int(Qt::Key_Return) : e.key();
    return QKeySequence(int(e.modifiers() & ~Qt::KeypadModifier) | key);
}

QString text(const QKeySequence& key) {
    QString name = key.toString(QKeySequence::NativeText);
    static const std::pair<const char*, const char*> shorter[] = {
        {"Left", "←"}, {"Right", "→"}, {"Up", "↑"}, {"Down", "↓"}, {"Return", "Enter"}, {"PgUp", "PgUp"}, {"PgDown", "PgDn"}};
    const qsizetype plus = name.size() > 1 ? name.lastIndexOf('+', -2) : -1;
    for (const auto& [from, to] : shorter)
        if (name.mid(plus + 1) == QLatin1String(from)) return name.left(plus + 1) + QString::fromUtf8(to);
    return name;
}

QString label(Action action) {
    const QList<QKeySequence> mine = keys(action);
    return mine.isEmpty() ? QString() : text(mine.first());
}

QString withKey(const QString& text, Action action) {
    const QString key = label(action);
    return key.isEmpty() ? text : text + QStringLiteral("  (") + key + ')';
}
}  // namespace Shortcuts
