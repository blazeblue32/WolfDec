// Colours and the style sheet, in a light and a dark variant.

#ifndef WOLFDEC_THEME_H
#define WOLFDEC_THEME_H

#include <QColor>
#include <QPalette>
#include <QString>

struct Theme
{
	QColor window, card, hover, border, text, muted, accent, accentHover, accentText, success, danger, warning;

	static Theme create(bool dark);

	QPalette palette() const;
	QString styleSheet() const;
};

#endif
