// English singular/plural counts. (Qt's "%n" only handles these with a translation file.)

#ifndef WOLFDEC_PLURAL_H
#define WOLFDEC_PLURAL_H

#include <QString>

inline QString counted(qsizetype count, const char *singular, const char *plural)
{
	return QString::number(count) + QLatin1Char(' ') + QLatin1String(count == 1 ? singular : plural);
}

#endif
