#pragma once
#include <QList>
#include <QString>

// Interface language. The English text is the key; a missing translation shows English.
namespace Lang {
struct Info {
    const char* code;
    const char* name;
};
const QList<Info>& available();  // en, pl, de, es, it, fr
void set(const QString& code);
QString current();
QString tr(const char* english);
}  // namespace Lang

inline QString T(const char* english) { return Lang::tr(english); }
