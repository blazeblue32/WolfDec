#include "MainWindow.h"

#include "ArchiveDelegate.h"
#include "Plural.h"
#include "../core/extractor.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

namespace
{
enum SaveTo
{
	NextToArchive,
	ChosenFolder,
};

QLabel *mutedLabel(const QString &text)
{
	auto *label = new QLabel(text);
	label->setObjectName("muted");
	return label;
}

QString lastBrowsedFolder()
{
	return QSettings().value("lastFolder", QDir::homePath()).toString();
}

ArchiveState stateOf(const QListWidgetItem *item)
{
	return static_cast<ArchiveState>(item->data(ArchiveRole::State).toInt());
}

void setState(QListWidgetItem *item, ArchiveState state, const QString &detail = QString())
{
	item->setData(ArchiveRole::State, static_cast<int>(state));
	item->setData(ArchiveRole::Detail, detail);
	item->setToolTip(detail.isEmpty() ? item->data(ArchiveRole::Path).toString()
									  : item->data(ArchiveRole::Path).toString() + "\n" + detail);
}
} // namespace

MainWindow::MainWindow(const Theme &theme, QWidget *parent) : QWidget(parent), m_theme(theme)
{
	setWindowTitle("WolfDec");
	setAcceptDrops(true);
	resize(720, 640);
	setMinimumSize(560, 500);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(22, 20, 22, 20);
	layout->setSpacing(14);

	// Header
	auto *header = new QHBoxLayout;
	header->setSpacing(14);
	auto *logo = new QLabel;
	logo->setPixmap(QIcon(":/wolfdec.svg").pixmap(QSize(52, 52), devicePixelRatioF()));
	header->addWidget(logo);

	auto *titles = new QVBoxLayout;
	titles->setSpacing(0);
	auto *title = new QLabel("WolfDec");
	title->setObjectName("title");
	titles->addWidget(title);
	titles->addWidget(mutedLabel(tr("Decrypt and unpack Wolf RPG archives")));
	header->addLayout(titles);
	header->addStretch();
	layout->addLayout(header);

	m_stack = new QStackedWidget;
	m_stack->addWidget(createDropZone());
	m_stack->addWidget(createArchiveList());
	layout->addWidget(m_stack, 1);

	layout->addWidget(createOptions());

	m_progress = new QProgressBar;
	m_progress->setTextVisible(false);
	layout->addWidget(m_progress);

	// Footer
	auto *footer = new QHBoxLayout;
	m_status = mutedLabel(QString());
	m_status->setWordWrap(true);
	footer->addWidget(m_status, 1);

	m_openFolder = new QPushButton(tr("Open output folder"));
	connect(m_openFolder, &QPushButton::clicked, this,
			[this] { QDesktopServices::openUrl(QUrl::fromLocalFile(m_lastOutput)); });
	footer->addWidget(m_openFolder);

	m_extract = new QPushButton;
	m_extract->setObjectName("primary");
	m_extract->setDefault(true);
	connect(m_extract, &QPushButton::clicked, this, &MainWindow::startOrCancel);
	footer->addWidget(m_extract);
	layout->addLayout(footer);

	connect(&m_runner, &BatchRunner::jobProgress, this, [this](int id, const QString &message) {
		if (QListWidgetItem *item = itemForId(id)) setState(item, ArchiveState::Working, message);
	});
	connect(&m_runner, &BatchRunner::jobSucceeded, this, [this](int id, int mode) {
		m_progress->setValue(++m_batchDone);
		QListWidgetItem *item = itemForId(id);
		if (!item) return;
		m_lastOutput = item->data(ArchiveRole::Output).toString();
		item->setData(ArchiveRole::Mode, QString::fromUtf8(wolfdec::modeName(mode)));
		setState(item, ArchiveState::Done, tr("Extracted to %1").arg(m_lastOutput));
		m_list->scrollToItem(item);
	});
	connect(&m_runner, &BatchRunner::jobFailed, this, [this](int id, const QString &reason) {
		m_progress->setValue(++m_batchDone);
		if (QListWidgetItem *item = itemForId(id))
		{
			setState(item, ArchiveState::Failed, reason);
			m_list->scrollToItem(item);
		}
	});
	connect(&m_runner, &BatchRunner::jobCancelled, this, [this](int id) {
		if (QListWidgetItem *item = itemForId(id)) setState(item, ArchiveState::Cancelled);
	});
	connect(&m_runner, &BatchRunner::finished, this, [this](int succeeded, int failed, bool cancelled) {
		QString summary = tr("%1 extracted").arg(counted(succeeded, "archive", "archives"));
		if (failed > 0) summary += tr(", %1 failed").arg(failed);
		m_status->setText((cancelled ? tr("Cancelled — %1") : tr("Finished — %1")).arg(summary));
		updateControls();
	});

	updateControls();
	m_status->setText(tr("Add some archives to get started."));
}

QWidget *MainWindow::createDropZone()
{
	m_dropZone = new QFrame;
	m_dropZone->setObjectName("dropZone");

	auto *layout = new QVBoxLayout(m_dropZone);
	layout->setSpacing(10);
	layout->addStretch();

	auto *icon = new QLabel;
	icon->setPixmap(QIcon(":/drop.svg").pixmap(QSize(72, 72), devicePixelRatioF()));
	layout->addWidget(icon, 0, Qt::AlignCenter);

	auto *title = new QLabel(tr("Drop .wolf files or a game folder here"));
	title->setObjectName("dropTitle");
	title->setAlignment(Qt::AlignCenter);
	title->setWordWrap(true);
	layout->addWidget(title);
	layout->addWidget(mutedLabel(tr("or pick them yourself")), 0, Qt::AlignCenter);

	auto *buttons = new QHBoxLayout;
	buttons->addStretch();
	auto *files = new QPushButton(tr("Choose files…"));
	connect(files, &QPushButton::clicked, this, &MainWindow::browseFiles);
	buttons->addWidget(files);
	auto *folder = new QPushButton(tr("Choose game folder…"));
	connect(folder, &QPushButton::clicked, this, &MainWindow::browseFolder);
	buttons->addWidget(folder);
	buttons->addStretch();
	layout->addSpacing(4);
	layout->addLayout(buttons);
	layout->addStretch();

	return m_dropZone;
}

QWidget *MainWindow::createArchiveList()
{
	auto *page = new QWidget;
	auto *layout = new QVBoxLayout(page);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(8);

	auto *toolbar = new QHBoxLayout;
	m_count = mutedLabel(QString());
	toolbar->addWidget(m_count);
	toolbar->addStretch();

	const auto addButton = [&](const QString &text, void (MainWindow::*slot)()) {
		auto *button = new QPushButton(text);
		button->setAutoDefault(false);
		connect(button, &QPushButton::clicked, this, slot);
		toolbar->addWidget(button);
		return button;
	};
	m_addFiles = addButton(tr("Add files…"), &MainWindow::browseFiles);
	m_addFolder = addButton(tr("Add folder…"), &MainWindow::browseFolder);
	m_remove = addButton(tr("Remove"), &MainWindow::removeSelected);
	m_clear = addButton(tr("Clear"), &MainWindow::clearArchives);
	layout->addLayout(toolbar);

	m_list = new QListWidget;
	m_list->setItemDelegate(new ArchiveDelegate(m_theme, m_list));
	m_list->setSelectionMode(QAbstractItemView::ExtendedSelection);
	m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
	m_list->setUniformItemSizes(true);
	m_list->setMouseTracking(true);
	m_list->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(m_list, &QListWidget::customContextMenuRequested, this, &MainWindow::showContextMenu);
	connect(m_list, &QListWidget::itemDoubleClicked, this, &MainWindow::openOutput);
	connect(m_list, &QListWidget::itemSelectionChanged, this, &MainWindow::updateControls);
	auto *remove = new QShortcut(QKeySequence::Delete, m_list);
	connect(remove, &QShortcut::activated, this, &MainWindow::removeSelected);
	layout->addWidget(m_list, 1);

	return page;
}

QWidget *MainWindow::createOptions()
{
	auto *frame = new QFrame;
	frame->setObjectName("options");

	auto *grid = new QGridLayout(frame);
	grid->setContentsMargins(16, 14, 16, 14);
	grid->setHorizontalSpacing(12);
	grid->setVerticalSpacing(10);
	grid->setColumnStretch(2, 1);

	QSettings settings;

	grid->addWidget(new QLabel(tr("Save to")), 0, 0);
	m_saveTo = new QComboBox;
	m_saveTo->addItem(tr("Next to each archive"), NextToArchive);
	m_saveTo->addItem(tr("A folder I choose"), ChosenFolder);
	m_saveTo->setCurrentIndex(settings.value("saveTo", NextToArchive).toInt() == ChosenFolder ? 1 : 0);
	grid->addWidget(m_saveTo, 0, 1);

	m_outputPath = new QLineEdit(settings.value("outputFolder").toString());
	m_outputPath->setPlaceholderText(tr("Choose a folder…"));
	grid->addWidget(m_outputPath, 0, 2);

	m_browseOutput = new QPushButton(tr("Browse…"));
	m_browseOutput->setAutoDefault(false);
	connect(m_browseOutput, &QPushButton::clicked, this, &MainWindow::browseOutput);
	grid->addWidget(m_browseOutput, 0, 3);

	grid->addWidget(new QLabel(tr("Game version")), 1, 0);
	m_version = new QComboBox;
	m_version->addItem(tr("Detect automatically"), -1);
	for (int mode = 0; mode < wolfdec::modeCount(); mode++)
		m_version->addItem(QString::fromUtf8(wolfdec::modeName(mode)), mode);
	grid->addWidget(m_version, 1, 1);

	connect(m_saveTo, &QComboBox::currentIndexChanged, this, [this] {
		QSettings().setValue("saveTo", m_saveTo->currentData());
		updateControls();
	});
	connect(m_outputPath, &QLineEdit::textChanged, this, [this](const QString &text) {
		QSettings().setValue("outputFolder", text);
		updateControls();
	});

	return frame;
}

void MainWindow::addPaths(const QStringList &paths)
{
	if (m_runner.isRunning()) return;

	QStringList archives;
	int ignored = 0;

	for (const QString &path : paths)
	{
		const QFileInfo info(path);
		if (info.isDir())
		{
			QStringList found;
			QDirIterator it(info.absoluteFilePath(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
			while (it.hasNext())
			{
				const QString file = it.next();
				if (file.endsWith(".wolf", Qt::CaseInsensitive)) found.append(file);
			}
			found.sort(Qt::CaseInsensitive);
			archives.append(found);
		}
		else if (info.isFile())
			archives.append(info.absoluteFilePath()); // some games rename their archives
		else
			ignored++;
	}

	int added = 0;
	for (const QString &archive : std::as_const(archives))
	{
		bool known = false;
		for (int i = 0; i < m_list->count() && !known; i++)
			known = m_list->item(i)->data(ArchiveRole::Path).toString() == archive;
		if (known) continue;

		auto *item = new QListWidgetItem(m_list);
		item->setData(ArchiveRole::Path, archive);
		item->setData(ArchiveRole::Id, m_nextId++);
		item->setData(Qt::AccessibleTextRole, QFileInfo(archive).fileName());
		setState(item, ArchiveState::Ready);
		added++;
	}

	updateControls();

	if (added > 0)
		m_status->setText(tr("%1 added").arg(counted(added, "archive", "archives")));
	else if (!archives.isEmpty())
		m_status->setText(tr("Already in the list."));
	else if (!paths.isEmpty())
		m_status->setText(ignored == paths.size() ? tr("Those files could not be opened.")
												  : tr("No .wolf files found there."));
}

void MainWindow::browseFiles()
{
	const QStringList files = QFileDialog::getOpenFileNames(
		this, tr("Choose Wolf RPG archives"), lastBrowsedFolder(),
		tr("Wolf RPG archives (*.wolf *.WOLF);;All files (*)"));
	if (files.isEmpty()) return;

	QSettings().setValue("lastFolder", QFileInfo(files.first()).absolutePath());
	addPaths(files);
}

void MainWindow::browseFolder()
{
	const QString folder = QFileDialog::getExistingDirectory(this, tr("Choose a game folder"), lastBrowsedFolder());
	if (folder.isEmpty()) return;

	QSettings().setValue("lastFolder", folder);
	addPaths({ folder });
}

void MainWindow::browseOutput()
{
	const QString folder = QFileDialog::getExistingDirectory(
		this, tr("Choose where to save the files"),
		m_outputPath->text().isEmpty() ? lastBrowsedFolder() : m_outputPath->text());
	if (!folder.isEmpty()) m_outputPath->setText(folder);
}

void MainWindow::removeSelected()
{
	if (m_runner.isRunning()) return;
	qDeleteAll(m_list->selectedItems());
	updateControls();
}

void MainWindow::clearArchives()
{
	if (m_runner.isRunning()) return;
	m_list->clear();
	m_lastOutput.clear();
	updateControls();
	m_status->setText(tr("Add some archives to get started."));
}

QString MainWindow::destinationFor(const QString &archive) const
{
	const QFileInfo info(archive);
	const bool chosen = m_saveTo->currentData().toInt() == ChosenFolder;
	const QDir base(chosen ? QDir(m_outputPath->text()).absolutePath() : info.absolutePath());

	const auto name = wolfdec::outputFolderName(QFile::encodeName(info.fileName()).toStdString());
	return base.filePath(QFile::decodeName(name.c_str()));
}

void MainWindow::startOrCancel()
{
	if (m_runner.isRunning())
	{
		m_runner.cancel();
		return;
	}

	if (m_saveTo->currentData().toInt() == ChosenFolder && !QDir::isAbsolutePath(m_outputPath->text()))
	{
		browseOutput();
		if (!QDir::isAbsolutePath(m_outputPath->text())) return;
	}

	// Everything that has not been extracted yet; if all of it has, do it all again.
	QList<QListWidgetItem *> pending;
	for (int i = 0; i < m_list->count(); i++)
		if (stateOf(m_list->item(i)) != ArchiveState::Done) pending.append(m_list->item(i));
	if (pending.isEmpty())
		for (int i = 0; i < m_list->count(); i++) pending.append(m_list->item(i));

	QList<BatchRunner::Job> jobs;
	QStringList existing;
	for (QListWidgetItem *item : std::as_const(pending))
	{
		const QString archive = item->data(ArchiveRole::Path).toString();
		const QString destination = destinationFor(archive);
		item->setData(ArchiveRole::Output, destination);
		jobs.append({ item->data(ArchiveRole::Id).toInt(), archive, destination });

		const QDir folder(destination);
		if (folder.exists() && !folder.isEmpty(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot))
			existing.append(destination);
	}
	if (jobs.isEmpty()) return;

	if (!existing.isEmpty())
	{
		const QString folders = existing.size() == 1
									? tr("An output folder already contains files.")
									: tr("%1 output folders already contain files.").arg(existing.size());
		QMessageBox box(QMessageBox::Warning, tr("Replace existing files?"),
						folders + ' ' + tr("Files with the same names will be replaced; other files are kept."),
						QMessageBox::Cancel, this);
		box.setDetailedText(existing.join('\n'));
		QPushButton *replace = box.addButton(tr("Extract and replace"), QMessageBox::AcceptRole);
		box.setDefaultButton(QMessageBox::Cancel);
		box.exec();
		if (box.clickedButton() != replace) return;
	}

	for (QListWidgetItem *item : std::as_const(pending)) setState(item, ArchiveState::Ready);

	m_batchSize = static_cast<int>(jobs.size());
	m_batchDone = 0;
	m_progress->setRange(0, m_batchSize);
	m_progress->setValue(0);
	m_status->setText(tr("Extracting %1…").arg(counted(m_batchSize, "archive", "archives")));
	m_lastOutput.clear();

	m_runner.start(jobs, m_version->currentData().toInt());
	updateControls();
}

void MainWindow::openOutput(QListWidgetItem *item)
{
	if (stateOf(item) != ArchiveState::Done) return;
	QDesktopServices::openUrl(QUrl::fromLocalFile(item->data(ArchiveRole::Output).toString()));
}

void MainWindow::showContextMenu(const QPoint &position)
{
	QListWidgetItem *item = m_list->itemAt(position);
	if (!item) return;

	QMenu menu(this);
	if (stateOf(item) == ArchiveState::Done)
		menu.addAction(tr("Open output folder"), this, [this, item] { openOutput(item); });
	menu.addAction(tr("Show archive in file manager"), this, [item] {
		const QFileInfo info(item->data(ArchiveRole::Path).toString());
		QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
	});
	if (!m_runner.isRunning()) menu.addAction(tr("Remove from list"), this, &MainWindow::removeSelected);
	menu.exec(m_list->viewport()->mapToGlobal(position));
}

QListWidgetItem *MainWindow::itemForId(int id) const
{
	for (int i = 0; i < m_list->count(); i++)
		if (m_list->item(i)->data(ArchiveRole::Id).toInt() == id) return m_list->item(i);
	return nullptr;
}

void MainWindow::updateControls()
{
	// Called while the window is still being built.
	if (!m_extract || !m_list) return;

	const bool running = m_runner.isRunning();
	const int count = m_list->count();
	const bool chosen = m_saveTo->currentData().toInt() == ChosenFolder;

	m_stack->setCurrentIndex(count == 0 ? 0 : 1);
	m_count->setText(counted(count, "archive", "archives"));

	m_addFiles->setEnabled(!running);
	m_addFolder->setEnabled(!running);
	m_remove->setEnabled(!running && !m_list->selectedItems().isEmpty());
	m_clear->setEnabled(!running);

	m_saveTo->setEnabled(!running);
	m_version->setEnabled(!running);
	m_outputPath->setVisible(chosen);
	m_browseOutput->setVisible(chosen);
	m_outputPath->setEnabled(!running);
	m_browseOutput->setEnabled(!running);

	m_progress->setVisible(running);
	m_openFolder->setVisible(!running && !m_lastOutput.isEmpty() && count > 0);
	m_extract->setText(running ? tr("Cancel") : tr("Extract"));
	m_extract->setEnabled(running || count > 0);
}

void MainWindow::setDragging(bool dragging)
{
	for (QWidget *widget : { static_cast<QWidget *>(m_dropZone), static_cast<QWidget *>(m_list) })
	{
		widget->setProperty("dragging", dragging);
		widget->style()->unpolish(widget);
		widget->style()->polish(widget);
	}
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
	if (m_runner.isRunning() || !event->mimeData()->hasUrls()) return;
	event->acceptProposedAction();
	setDragging(true);
}

void MainWindow::dragLeaveEvent(QDragLeaveEvent *)
{
	setDragging(false);
}

void MainWindow::dropEvent(QDropEvent *event)
{
	setDragging(false);

	QStringList paths;
	for (const QUrl &url : event->mimeData()->urls())
		if (url.isLocalFile()) paths.append(url.toLocalFile());
	if (paths.isEmpty()) return;

	// Copy, never move: the file manager must leave the originals alone.
	event->setDropAction(Qt::CopyAction);
	event->accept();
	addPaths(paths);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
	if (m_runner.isRunning())
	{
		const auto answer = QMessageBox::question(this, tr("Stop extracting?"),
												  tr("An extraction is still running. Stop it and close WolfDec?"),
												  QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
		if (answer != QMessageBox::Yes)
		{
			event->ignore();
			return;
		}
		m_runner.cancel();
	}
	event->accept();
}
