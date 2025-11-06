#include <QFileDialog>
#include <QTextStream>
#include <QScrollBar>
#include <QMessageBox>
#include "hexwidget.h"
#include "ui_hexwidget.h"
#include "hextextedit.h"

HexWidget::HexWidget(QWidget* parent) : QWidget(parent), ui(new Ui::HexWidget)
{
	ui->setupUi(this);

	ui->displayArea->setWordWrapMode(QTextOption::NoWrap);
	ui->displayArea->setLineNumHighlightEnabled(true);
	ui->displayArea->setFont(QFont("JetBrains Mono", 12));
	ui->displayArea->setThumbnail(true);
	ui->displayArea->setReadOnly(true);
	connect(ui->searchButton, SIGNAL(clicked()), this, SLOT(onSearch()));
	connect(ui->prevButton, SIGNAL(clicked()), this, SLOT(onPreviousMatch()));
	connect(ui->nextButton, SIGNAL(clicked()), this, SLOT(onNextMatch()));
	connect(ui->resetButton, SIGNAL(clicked()), this, SLOT(onResetMatch()));
}
HexWidget::~HexWidget()
{
	disconnect(ui->searchButton, 0, 0, 0);
	disconnect(ui->prevButton, 0, 0, 0);
	disconnect(ui->nextButton, 0, 0, 0);
	fileData.squeeze();
}
void HexWidget::onOpenFile(QString filePath)
{
	if (!filePath.isEmpty())
	{
		curFileName = filePath;
	}
	//free last allocated memory
	if (fileData.size())
		fileData.squeeze();
	//alloc image memory
	QFileInfo info(filePath);
	fileData.reserve(info.size());
	QFile file(filePath);
	if (file.open(QIODevice::ReadOnly))
	{
		//read all somtimes corrupted,QByteArray need allocate memory previously
		fileData = file.readAll();
		emit freshImageSize(fileData.size());
		displayFileContents();
		file.close();
	}
	else
	{
		QMessageBox::warning(this, "Error", "Cannot open file.");
	}
}
void HexWidget::onSearch()
{
	QString searchTerm = ui->searchInput->text();
	if (!searchTerm.isEmpty())
	{
		searchAndHighlight(searchTerm);
	}
}
void HexWidget::onNextMatch()
{
	if (matchOffsets.isEmpty() || currentMatchIndex == -1)
		return;
	nextMatchIndex = (currentMatchIndex + 1) % matchOffsets.size();
	updateDisplayArea(matchOffsets[nextMatchIndex]);
	currentMatchIndex = nextMatchIndex;
}
void HexWidget::onResetMatch()
{
	QTextCursor cursor(ui->displayArea->document());
	cursor.movePosition(QTextCursor::Start);
#if 0
	// cursor.movePosition(QTextCursor::End, QTextCursor::KeepAnchor); 
	QTextCharFormat format;
	// format.setForeground(Qt::blue); 
	format.setBackground(Qt::white);
	// format.setFontWeight(QFont::Bold); 
	cursor.mergeCharFormat(format);
	for (int i = 0; i < matchOffsets.count(); i++)
	{
		int offset = matchOffsets[i];
		cursor.setPosition(offset);
		// cursor.movePosition(QTextCursor::Start);
		// cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::MoveAnchor, offset + 2);
		cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, 2);
		cursor.setCharFormat(format);
	}
#endif
	ui->displayArea->setTextCursor(cursor);
	matchesList.clear();
	matchOffsets.clear();
	privMatchIndex = -1;
	nextMatchIndex = -1;
	currentMatchIndex = -1;
	ui->searchInput->clear();
}
void HexWidget::onPreviousMatch()
{
	if (matchOffsets.isEmpty() || currentMatchIndex == -1)
		return;
	privMatchIndex = (currentMatchIndex - 1 + matchOffsets.size()) % matchOffsets.size();
	updateDisplayArea(matchOffsets[privMatchIndex]);
	currentMatchIndex = privMatchIndex;
}
void HexWidget::displayFileContents()
{
	ui->displayArea->clear();
	// QTextCursor cursor(ui->displayArea->document());
	// for (int i = 0; i < fileData.size(); ++i)
	// {
	//     cursor.insertText(QString("%1 ").arg(fileData[i], 2, 16, QLatin1Char('0')));
	// }
	ui->displayArea->setData(fileData);
}
void HexWidget::searchAndHighlight(const QString& searchTerm)
{
	matchOffsets.clear();
	QTextCursor cursor(ui->displayArea->document());
	QString content = ui->displayArea->toPlainText();
	int index = 0;
#if 1
	while ((index = content.indexOf(searchTerm, index)) != -1)
	{
		matchOffsets.append(index);
		index += searchTerm.length();
	}
	if (!matchOffsets.isEmpty())
	{
		currentMatchIndex = 0;
		updateDisplayArea(matchOffsets[0]);
		ui->nextButton->setEnabled(true);
		ui->prevButton->setEnabled(true);
	}
	else
	{
		currentMatchIndex = -1;
		ui->nextButton->setEnabled(false);
		ui->prevButton->setEnabled(false);
	}
#endif
}
void HexWidget::updateDisplayArea(int offset)
{
	QTextCursor cursor(ui->displayArea->document());
	// cursor.movePosition(QTextCursor::End, QTextCursor::KeepAnchor); 
	QTextCharFormat format;
	// format.setForeground(Qt::blue); 
	format.setBackground(Qt::blue);
	// format.setFontWeight(QFont::Bold);
	cursor.mergeCharFormat(format);
	cursor.setPosition(offset);
	// cursor.movePosition(QTextCursor::Start);
	// cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::MoveAnchor, offset + 2);
	cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor, 2);
	// cursor.setCharFormat(format); // 应用格式到选择区域
	ui->displayArea->setTextCursor(cursor);
	ui->displayArea->ensureCursorVisible();
}
