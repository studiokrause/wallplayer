#pragma once
#include <QHash>
#include <QKeySequence>
#include <QList>
#include <QStringList>

#include "core/AppCore.h"

class QKeyEvent;

// The keys of the program. Letters follow Winamp (Z, V, B, R, L), except Space, which plays and pauses.
// Every action has up to two keys; the person can change them in the settings.
namespace Shortcuts {
struct Entry {
    Action action;
    const char* id;       // in settings.json
    const char* caption;  // for T()
    QList<QKeySequence> defaults;
};
struct Section {
    const char* title;
    QList<Entry> entries;
};
constexpr int perAction = 2;

const QList<Section>& sections();

// Only what differs from the defaults: id -> keys. An empty list means no key at all.
using Changes = QHash<QString, QStringList>;
void load(const Changes& changes);
Changes changes();

QList<QKeySequence> keys(Action action);
// Takes the key away from the action that had it. index: which of the two keys; an empty key removes it.
void set(Action action, int index, const QKeySequence& key);
void reset();

const Entry* find(const QKeySequence& key);  // null: nobody has this key
bool reserved(const QKeySequence& key);      // Esc, Ins, Shift+Ins and Delete have a fixed meaning
QKeySequence pressed(const QKeyEvent& e);  // Enter on the number pad counts as Enter

QString text(const QKeySequence& key);
QString label(Action action);                           // the first key, for the button of the action
QString withKey(const QString& text, Action action);    // "Colour  (C)"
}  // namespace Shortcuts
