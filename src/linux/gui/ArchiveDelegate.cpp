#include "ArchiveDelegate.h"

#include <QDir>
#include <QFileInfo>
#include <QPainter>

ArchiveDelegate::ArchiveDelegate(const Theme &theme, QObject *parent)
	: QStyledItemDelegate(parent), m_theme(theme)
{
}

QSize ArchiveDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const
{
	return QSize(200, option.fontMetrics.height() * 2 + 30);
}

void ArchiveDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const
{
	const QString path = index.data(ArchiveRole::Path).toString();
	const auto state = static_cast<ArchiveState>(index.data(ArchiveRole::State).toInt());
	const QString detail = index.data(ArchiveRole::Detail).toString();

	QString badge;
	QColor badgeColor;
	switch (state)
	{
	case ArchiveState::Ready:
		badge = tr("Ready");
		badgeColor = m_theme.muted;
		break;
	case ArchiveState::Working:
		badge = tr("Working");
		badgeColor = m_theme.accent;
		break;
	case ArchiveState::Done:
		badge = index.data(ArchiveRole::Mode).toString();
		badgeColor = m_theme.success;
		break;
	case ArchiveState::Failed:
		badge = tr("Failed");
		badgeColor = m_theme.danger;
		break;
	case ArchiveState::Cancelled:
		badge = tr("Cancelled");
		badgeColor = m_theme.warning;
		break;
	}

	painter->save();
	painter->setRenderHint(QPainter::Antialiasing);

	const QRectF card = QRectF(option.rect).adjusted(1.5, 3.5, -1.5, -3.5);
	const bool selected = option.state & QStyle::State_Selected;
	const bool hovered = option.state & QStyle::State_MouseOver;

	painter->setPen(QPen(selected ? m_theme.accent : m_theme.border, 1));
	painter->setBrush(hovered && !selected ? m_theme.hover : m_theme.card);
	painter->drawRoundedRect(card, 10, 10);

	QFont badgeFont = option.font;
	badgeFont.setBold(true);
	badgeFont.setPointSizeF(option.font.pointSizeF() * 0.9);
	const QFontMetrics badgeMetrics(badgeFont);

	const qreal badgeWidth = badgeMetrics.horizontalAdvance(badge) + 22;
	const qreal badgeHeight = badgeMetrics.height() + 8;
	const QRectF badgeRect(card.right() - 14 - badgeWidth, card.center().y() - badgeHeight / 2,
						   badgeWidth, badgeHeight);

	QColor badgeBackground = badgeColor;
	badgeBackground.setAlpha(38);
	painter->setPen(Qt::NoPen);
	painter->setBrush(badgeBackground);
	painter->drawRoundedRect(badgeRect, badgeHeight / 2, badgeHeight / 2);
	painter->setPen(badgeColor);
	painter->setFont(badgeFont);
	painter->drawText(badgeRect, Qt::AlignCenter, badge);

	const int left = int(card.left()) + 16;
	const int width = int(badgeRect.left()) - left - 14;
	const int lineHeight = option.fontMetrics.height();
	const int top = int(card.center().y()) - lineHeight - 1;

	QFont nameFont = option.font;
	nameFont.setBold(true);
	painter->setFont(nameFont);
	painter->setPen(m_theme.text);
	painter->drawText(QRect(left, top, width, lineHeight), Qt::AlignLeft | Qt::AlignVCenter,
					  QFontMetrics(nameFont).elidedText(QFileInfo(path).fileName(), Qt::ElideMiddle, width));

	QString second = detail;
	if (second.isEmpty())
	{
		second = QFileInfo(path).absolutePath();
		const QString home = QDir::homePath();
		if (second == home || second.startsWith(home + '/')) second.replace(0, home.size(), "~");
	}

	painter->setFont(option.font);
	painter->setPen(state == ArchiveState::Failed ? m_theme.danger : m_theme.muted);
	painter->drawText(QRect(left, top + lineHeight + 3, width, lineHeight), Qt::AlignLeft | Qt::AlignVCenter,
					  option.fontMetrics.elidedText(second.simplified(), Qt::ElideMiddle, width));

	painter->restore();
}
