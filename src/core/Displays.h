#pragma once
#include <QList>
#include <QStringList>

// What Windows does with the desktop. Qt sees duplicated monitors as one screen, so this asks Windows.
namespace Displays {
// The monitors that show the same picture, one list per duplicated group; empty when nothing is duplicated.
QList<QStringList> duplicated();
// Extends the desktop over all monitors (as Win+P, "Extend"). Only on the person's own click.
bool extend();
}  // namespace Displays
