////////////////////////
// WolfDec for Linux
////////////////////////

#include "core/extractor.h"
#include "gui/MainWindow.h"
#include "gui/Theme.h"

#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QStyleFactory>
#include <QStyleHints>
#include <QUrl>

#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[])
{
	// "--worker <mode> <archive> <directory>" is how the window runs one extraction
	// attempt. It must stay free of any GUI setup.
	if (argc == 5 && strcmp(argv[1], "--worker") == 0)
		return wolfdec::runWorker(atoi(argv[2]), argv[3], argv[4]);

	QApplication app(argc, argv);
	QApplication::setApplicationName("WolfDec");
	QApplication::setApplicationDisplayName("WolfDec");
	QApplication::setApplicationVersion(WOLFDEC_VERSION);
	QApplication::setOrganizationName("WolfDec");
	QApplication::setDesktopFileName("wolfdec");
	QApplication::setWindowIcon(QIcon(":/wolfdec.svg"));

	// Follow the desktop's light or dark preference.
	bool dark = app.palette().color(QPalette::Window).lightness() < 128;
	const Qt::ColorScheme scheme = QApplication::styleHints()->colorScheme();
	if (scheme != Qt::ColorScheme::Unknown) dark = scheme == Qt::ColorScheme::Dark;

	const Theme theme = Theme::create(dark);
	QApplication::setStyle(QStyleFactory::create("Fusion"));
	QApplication::setPalette(theme.palette());
	app.setStyleSheet(theme.styleSheet());

	MainWindow window(theme);
	window.show();

	// Files given on the command line, e.g. through "Open with" in a file manager.
	QStringList paths;
	const QStringList arguments = app.arguments();
	for (const QString &argument : arguments.mid(1))
	{
		const QUrl url(argument);
		paths.append(url.isLocalFile() ? url.toLocalFile() : QDir().absoluteFilePath(argument));
	}
	if (!paths.isEmpty()) window.addPaths(paths);

	return app.exec();
}
