// Draws one archive in the list: name, folder or message, and a status badge.

#ifndef WOLFDEC_ARCHIVEDELEGATE_H
#define WOLFDEC_ARCHIVEDELEGATE_H

#include "Theme.h"

#include <QStyledItemDelegate>

namespace ArchiveRole
{
enum
{
	Path = Qt::UserRole, // absolute archive path
	State,               // ArchiveState
	Detail,              // message shown instead of the folder
	Mode,                // short status text for a finished archive
	Output,              // folder the archive was extracted to
	Id,
};
}

enum class ArchiveState
{
	Ready,
	Working,
	Done,
	Failed,
	Cancelled,
};

class ArchiveDelegate : public QStyledItemDelegate
{
	Q_OBJECT

public:
	ArchiveDelegate(const Theme &theme, QObject *parent = nullptr);

	void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
	QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
	const Theme &m_theme;
};

#endif
