// Extracts a list of archives one after another, each attempt in a worker process.

#ifndef WOLFDEC_BATCHRUNNER_H
#define WOLFDEC_BATCHRUNNER_H

#include <QList>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

#include <filesystem>

class BatchRunner : public QObject
{
	Q_OBJECT

public:
	struct Job
	{
		int id;              // caller's handle, passed back in the signals
		QString archive;     // absolute path
		QString destination; // folder to extract to
	};

	explicit BatchRunner(QObject *parent = nullptr);
	~BatchRunner() override;

	// `forcedMode` selects a single decryption mode; -1 detects it automatically.
	void start(const QList<Job> &jobs, int forcedMode);
	void cancel();
	bool isRunning() const { return m_running; }

signals:
	void jobProgress(int id, const QString &message);
	void jobSucceeded(int id, int mode);
	void jobFailed(int id, const QString &reason);
	void jobCancelled(int id);
	void finished(int succeeded, int failed, bool cancelled);

private:
	void startNextJob();
	void startNextAttempt();
	void attemptEnded(int exitCode, QProcess::ExitStatus status);
	void failCurrentJob(const QString &reason);
	void completeCurrentJob();
	void discardStaging();
	void reportProgress();

	QList<Job> m_jobs;
	QList<int> m_modesToTry;
	QProcess m_process;
	QTimer m_progressTimer;
	std::filesystem::path m_staging;

	bool m_running = false;
	int m_forcedMode = -1;
	int m_lastGoodMode = -1;
	int m_jobIndex = -1;
	int m_attempt = -1;
	int m_succeeded = 0;
	int m_failed = 0;
};

#endif
