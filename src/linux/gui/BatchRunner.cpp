#include "BatchRunner.h"

#include "../core/extractor.h"
#include "Plural.h"

#include <QCoreApplication>
#include <QFile>
#include <QLocale>

#include <string.h>

namespace fs = std::filesystem;

namespace
{
fs::path toPath(const QString &text)
{
	return fs::path(QFile::encodeName(text).toStdString());
}
} // namespace

BatchRunner::BatchRunner(QObject *parent) : QObject(parent)
{
	m_process.setStandardOutputFile(QProcess::nullDevice());

	connect(&m_process, &QProcess::finished, this, &BatchRunner::attemptEnded);
	connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
		// Every other error is followed by finished().
		if (error == QProcess::FailedToStart && m_running)
		{
			discardStaging();
			failCurrentJob(tr("Could not start the extraction process"));
		}
	});

	m_progressTimer.setInterval(400);
	connect(&m_progressTimer, &QTimer::timeout, this, &BatchRunner::reportProgress);
}

BatchRunner::~BatchRunner()
{
	m_running = false;
	m_process.disconnect(this);
	if (m_process.state() != QProcess::NotRunning)
	{
		m_process.kill();
		m_process.waitForFinished();
	}
	discardStaging();
}

void BatchRunner::start(const QList<Job> &jobs, int forcedMode)
{
	if (m_running || jobs.isEmpty()) return;

	m_jobs = jobs;
	m_forcedMode = forcedMode;
	m_lastGoodMode = -1;
	m_jobIndex = -1;
	m_succeeded = 0;
	m_failed = 0;
	m_running = true;
	startNextJob();
}

void BatchRunner::cancel()
{
	if (!m_running) return;
	m_running = false; // makes attemptEnded() ignore the killed process
	m_progressTimer.stop();

	if (m_process.state() != QProcess::NotRunning)
	{
		m_process.kill();
		m_process.waitForFinished();
	}
	discardStaging();

	for (int i = m_jobIndex; i < m_jobs.size(); i++) emit jobCancelled(m_jobs[i].id);
	emit finished(m_succeeded, m_failed, true);
}

void BatchRunner::startNextJob()
{
	if (++m_jobIndex >= m_jobs.size())
	{
		m_running = false;
		m_progressTimer.stop();
		emit finished(m_succeeded, m_failed, false);
		return;
	}

	// Try what the archive's header asks for first, then the key that worked last
	// time, which is the most likely one for the next archive.
	m_modesToTry.clear();
	if (m_forcedMode >= 0)
		m_modesToTry.append(m_forcedMode);
	else
	{
		const int suggested = wolfdec::suggestedMode(QFile::encodeName(m_jobs[m_jobIndex].archive).toStdString());
		if (suggested >= 0) m_modesToTry.append(suggested);
		if (m_lastGoodMode >= 0 && m_lastGoodMode != suggested) m_modesToTry.append(m_lastGoodMode);
		for (int mode = 0; mode < wolfdec::modeCount(); mode++)
			if (mode != suggested && mode != m_lastGoodMode) m_modesToTry.append(mode);
	}

	m_attempt = -1;
	startNextAttempt();
}

void BatchRunner::startNextAttempt()
{
	const Job &job = m_jobs[m_jobIndex];

	if (++m_attempt >= m_modesToTry.size())
	{
		failCurrentJob(m_forcedMode >= 0
						   ? tr("Could not decrypt with %1").arg(QString::fromUtf8(wolfdec::modeName(m_forcedMode)))
						   : tr("No known key works. The game may use Wolf Pro or a newer version."));
		return;
	}

	if (!QFile::exists(job.archive))
	{
		failCurrentJob(tr("The file no longer exists"));
		return;
	}

	std::string error;
	m_staging = wolfdec::createStagingDirectory(toPath(job.destination), error);
	if (m_staging.empty())
	{
		failCurrentJob(QString::fromStdString(error));
		return;
	}

	const int mode = m_modesToTry[m_attempt];
	emit jobProgress(job.id, tr("Trying %1…").arg(QString::fromUtf8(wolfdec::modeName(mode))));

	m_process.start(QCoreApplication::applicationFilePath(),
					{ QStringLiteral("--worker"), QString::number(mode), job.archive,
					  QFile::decodeName(m_staging.c_str()) });
	m_progressTimer.start();
}

void BatchRunner::attemptEnded(int exitCode, QProcess::ExitStatus status)
{
	m_progressTimer.stop();
	const QByteArray errors = m_process.readAllStandardError();
	if (!m_running) return;

	// A full disk fails every key, so say so instead of blaming the key.
	if (errors.contains(strerror(ENOSPC)))
	{
		discardStaging();
		failCurrentJob(tr("The disk is full"));
		return;
	}

	std::error_code code;
	const bool decrypted = status == QProcess::NormalExit && exitCode == 0 &&
						   !fs::is_empty(m_staging, code) && !code;

	if (!decrypted)
	{
		discardStaging();

		if (status == QProcess::NormalExit && exitCode == 2)
			failCurrentJob(QString::fromLocal8Bit(errors).trimmed());
		else
			startNextAttempt();
		return;
	}

	std::string error;
	if (!wolfdec::commitStagingDirectory(m_staging, toPath(m_jobs[m_jobIndex].destination), error))
	{
		discardStaging();
		failCurrentJob(QString::fromStdString(error));
		return;
	}

	m_staging.clear();
	completeCurrentJob();
}

void BatchRunner::completeCurrentJob()
{
	m_lastGoodMode = m_modesToTry[m_attempt];
	m_succeeded++;
	emit jobSucceeded(m_jobs[m_jobIndex].id, m_lastGoodMode);
	startNextJob();
}

void BatchRunner::failCurrentJob(const QString &reason)
{
	m_failed++;
	emit jobFailed(m_jobs[m_jobIndex].id, reason);

	// Queued, so a long run of immediate failures cannot recurse.
	QMetaObject::invokeMethod(
		this, [this] { if (m_running) startNextJob(); }, Qt::QueuedConnection);
}

void BatchRunner::discardStaging()
{
	if (m_staging.empty()) return;
	std::error_code code;
	fs::remove_all(m_staging, code);
	m_staging.clear();
}

void BatchRunner::reportProgress()
{
	if (!m_running || m_staging.empty()) return;

	std::error_code code;
	qint64 files = 0;
	qint64 bytes = 0;

	for (fs::recursive_directory_iterator it(m_staging, code), end; !code && it != end; it.increment(code))
	{
		std::error_code entryError;
		if (!it->is_regular_file(entryError)) continue;
		const auto size = it->file_size(entryError);
		if (!entryError) bytes += static_cast<qint64>(size);
		files++;
	}

	if (files == 0) return;

	emit jobProgress(m_jobs[m_jobIndex].id,
					 tr("Extracting with %1 — %2, %3")
						 .arg(QString::fromUtf8(wolfdec::modeName(m_modesToTry[m_attempt])),
							  counted(files, "file", "files"), QLocale().formattedDataSize(bytes)));
}
