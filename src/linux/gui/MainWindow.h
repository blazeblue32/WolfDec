#ifndef WOLFDEC_MAINWINDOW_H
#define WOLFDEC_MAINWINDOW_H

#include "BatchRunner.h"
#include "Theme.h"

#include <QStringList>
#include <QWidget>

class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QProgressBar;
class QPushButton;
class QStackedWidget;

class MainWindow : public QWidget
{
	Q_OBJECT

public:
	explicit MainWindow(const Theme &theme, QWidget *parent = nullptr);

	// Adds archives; folders are searched for *.wolf files.
	void addPaths(const QStringList &paths);

protected:
	void dragEnterEvent(QDragEnterEvent *event) override;
	void dragLeaveEvent(QDragLeaveEvent *event) override;
	void dropEvent(QDropEvent *event) override;
	void closeEvent(QCloseEvent *event) override;

private:
	QWidget *createDropZone();
	QWidget *createArchiveList();
	QWidget *createOptions();

	void browseFiles();
	void browseFolder();
	void browseOutput();
	void removeSelected();
	void clearArchives();
	void startOrCancel();
	void openOutput(QListWidgetItem *item);
	void showContextMenu(const QPoint &position);

	QListWidgetItem *itemForId(int id) const;
	QString destinationFor(const QString &archive) const;
	void setDragging(bool dragging);
	void updateControls();

	BatchRunner m_runner;
	const Theme m_theme;
	int m_nextId = 0;
	int m_batchSize = 0;
	int m_batchDone = 0;
	QString m_lastOutput;

	QStackedWidget *m_stack = nullptr;
	QFrame *m_dropZone = nullptr;
	QListWidget *m_list = nullptr;
	QLabel *m_count = nullptr;
	QPushButton *m_addFiles = nullptr;
	QPushButton *m_addFolder = nullptr;
	QPushButton *m_remove = nullptr;
	QPushButton *m_clear = nullptr;
	QComboBox *m_saveTo = nullptr;
	QLineEdit *m_outputPath = nullptr;
	QPushButton *m_browseOutput = nullptr;
	QComboBox *m_version = nullptr;
	QLabel *m_status = nullptr;
	QProgressBar *m_progress = nullptr;
	QPushButton *m_openFolder = nullptr;
	QPushButton *m_extract = nullptr;
};

#endif
