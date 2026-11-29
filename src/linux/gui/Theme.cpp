#include "Theme.h"

Theme Theme::create(bool dark)
{
	if (dark)
	{
		return { "#15171d", "#1e212a", "#252935", "#333846", "#e8eaf0", "#949bad",
				 "#7c8cff", "#919fff", "#10121a", "#4fd08a", "#ff7272", "#f0b85a" };
	}

	return { "#f4f5f8", "#ffffff", "#eef0f7", "#d9dce5", "#1c1f28", "#646b7d",
			 "#4a5ae0", "#3b49c4", "#ffffff", "#157f4a", "#c93636", "#9a6400" };
}

QPalette Theme::palette() const
{
	QPalette result;
	result.setColor(QPalette::Window, window);
	result.setColor(QPalette::WindowText, text);
	result.setColor(QPalette::Base, card);
	result.setColor(QPalette::AlternateBase, hover);
	result.setColor(QPalette::Text, text);
	result.setColor(QPalette::Button, card);
	result.setColor(QPalette::ButtonText, text);
	result.setColor(QPalette::ToolTipBase, card);
	result.setColor(QPalette::ToolTipText, text);
	result.setColor(QPalette::PlaceholderText, muted);
	result.setColor(QPalette::Highlight, accent);
	result.setColor(QPalette::HighlightedText, accentText);
	result.setColor(QPalette::Disabled, QPalette::Text, muted);
	result.setColor(QPalette::Disabled, QPalette::ButtonText, muted);
	result.setColor(QPalette::Disabled, QPalette::WindowText, muted);
	return result;
}

QString Theme::styleSheet() const
{
	QString sheet = QStringLiteral(R"(
QLabel#title { font-size: 22pt; font-weight: 700; }
QLabel#muted { color: @muted; }
QLabel#dropTitle { font-size: 14pt; font-weight: 600; }

QFrame#dropZone { background: @card; border: 2px dashed @border; border-radius: 14px; }
QFrame#dropZone[dragging="true"] { border-color: @accent; background: @hover; }
QFrame#options { background: @card; border: 1px solid @border; border-radius: 12px; }

QListWidget { background: transparent; border: none; outline: none; }
QListWidget[dragging="true"] { border: 2px dashed @accent; border-radius: 12px; }

QPushButton { background: @card; border: 1px solid @border; border-radius: 8px; padding: 7px 16px; }
QPushButton:hover { background: @hover; border-color: @accent; }
QPushButton:focus { border-color: @accent; }
QPushButton:disabled { color: @muted; background: @window; border-color: @border; }
QPushButton#primary { background: @accent; color: @accentText; border-color: @accent;
                      font-weight: 700; padding: 9px 30px; }
QPushButton#primary:hover { background: @accentHover; border-color: @accentHover; }
QPushButton#primary:focus { border: 1px solid @text; }
QPushButton#primary:disabled { background: @border; color: @muted; border-color: @border; }

QComboBox, QLineEdit { background: @window; border: 1px solid @border; border-radius: 8px;
                       padding: 6px 10px; min-height: 20px; }
QComboBox:focus, QLineEdit:focus { border-color: @accent; }
QComboBox:disabled, QLineEdit:disabled { color: @muted; }
QComboBox::drop-down { border: none; width: 28px; }
QComboBox::down-arrow { image: url(:/arrow.svg); width: 12px; height: 12px; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: @border; border-radius: 4px; min-height: 36px; margin: 1px; }
QScrollBar::handle:vertical:hover { background: @muted; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QComboBox QAbstractItemView { background: @card; border: 1px solid @border;
                              selection-background-color: @accent; selection-color: @accentText; }

QProgressBar { background: @border; border: none; border-radius: 3px; max-height: 6px; min-height: 6px; }
QProgressBar::chunk { background: @accent; border-radius: 3px; }
)");

	// Longest names first, so "@accent" does not eat the start of "@accentHover".
	const std::pair<const char *, QColor> colors[] = {
		{ "@accentHover", accentHover }, { "@accentText", accentText }, { "@accent", accent },
		{ "@window", window }, { "@card", card }, { "@hover", hover },
		{ "@border", border }, { "@text", text }, { "@muted", muted },
	};
	for (const auto &[name, color] : colors) sheet.replace(QLatin1String(name), color.name());

	return sheet;
}
