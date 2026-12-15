#pragma once
#include <QKeyCombination>
#include <QKeySequence>
#include <QList>

#include "core/AppCore.h"

// Default keys. The shortcut editor will change this table.
namespace Shortcuts {
struct Entry {
    Action action;
    QKeySequence key;
};

inline const QList<Entry>& all() {
    static const QList<Entry> table{
        {Action::PlayStop, Qt::Key_Return},   {Action::PlayStop, Qt::Key_Enter},  {Action::PlayStop, Qt::Key_S},
        {Action::Pause, Qt::Key_Space},       {Action::Back, Qt::Key_Left},       {Action::Forward, Qt::Key_Right},
        {Action::Previous, Qt::Key_PageUp},   {Action::Next, Qt::Key_PageDown},   {Action::Loop, Qt::Key_L},
        {Action::VolumeUp, Qt::Key_Up},       {Action::VolumeDown, Qt::Key_Down}, {Action::Mute, Qt::Key_M},
        {Action::Playlist, Qt::Key_P},        {Action::Colour, Qt::Key_C},        {Action::Geometry, Qt::Key_G},
        {Action::FullScreen, Qt::Key_F},      {Action::ToggleUi, Qt::Key_Tab},    {Action::Quit, Qt::ALT | Qt::Key_F4},      {Action::Quit, Qt::CTRL | Qt::Key_Q},
        {Action::OpenFiles, Qt::CTRL | Qt::Key_O},
        {Action::AppSettings, Qt::CTRL | Qt::Key_Comma},
        {Action::MarkIn, Qt::Key_I},          {Action::MarkOut, Qt::Key_O},     {Action::ClearMarks, Qt::Key_X},
        {Action::TestCard, Qt::Key_T},        {Action::Blackout, Qt::Key_B},
        {Action::Undo, Qt::CTRL | Qt::Key_Z}, {Action::Redo, Qt::CTRL | Qt::Key_Y},
        {Action::Redo, Qt::CTRL | Qt::SHIFT | Qt::Key_Z},
        {Action::Monitor1, Qt::CTRL | Qt::Key_1}, {Action::Monitor2, Qt::CTRL | Qt::Key_2},
        {Action::Monitor3, Qt::CTRL | Qt::Key_3}, {Action::Monitor4, Qt::CTRL | Qt::Key_4},
    };
    return table;
}

// Text shown on the button of an action.
inline QString label(Action action) {
    switch (action) {
    case Action::PlayStop: return "Enter / S";
    case Action::Pause: return "Space";
    case Action::Back: return "←";
    case Action::Forward: return "→";
    case Action::Picture: return "C / G";
    case Action::Previous: return "PgUp";
    case Action::Next: return "PgDn";
    case Action::VolumeUp: return "↑";
    case Action::VolumeDown: return "↓";
    default: break;
    }
    for (const Entry& e : all())
        if (e.action == action) return e.key.toString(QKeySequence::NativeText);
    return {};
}
}  // namespace Shortcuts
