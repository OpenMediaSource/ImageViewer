#include "hextextedit.h"
#include <QPainter>
#include <QTextBlock>
#include <QByteArray>
#include <QScrollBar>

HexTextEdit::HexTextEdit(QWidget* parent) : QPlainTextEdit(parent)
{
	m_loadThread = new LoadThread(this);
	m_lineNumberArea = new LineNumberArea(this);
	m_lineNumberArea->setCursor(Qt::ArrowCursor);
	m_hasThumbnail = true;
	m_thumbnailArea = new ThumbnailArea(this);
	m_thumbnailArea->setCursor(Qt::OpenHandCursor);

	viewport()->setCursor(Qt::PointingHandCursor);
	setCursorWidth(2);

	updateAreaWidth();
	connect(this, &HexTextEdit::blockCountChanged, this, &HexTextEdit::updateAreaWidth);
	connect(this, &HexTextEdit::updateRequest, this, &HexTextEdit::updateLineNumberArea);
	connect(this, &HexTextEdit::cursorPositionChanged, this, &HexTextEdit::highlightCurrentLine);
}

HexTextEdit::~HexTextEdit()
{
}

void HexTextEdit::updateAreaWidth(int newBlockCount)
{
	int vScrollBarWidth = verticalScrollBar()->isVisible() ? verticalScrollBar()->rect().width() : 0;
	int rightMargin = thumbnailAreaWidth() + vScrollBarWidth;
	setViewportMargins(lineNumberAreaWidth(), 0, rightMargin, 0);
	QRect cr = contentsRect();
	if (m_hasThumbnail)
		viewport()->setMaximumWidth(cr.width() - thumbnailAreaWidth() - vScrollBarWidth);
}

int HexTextEdit::lineNumberAreaWidth()
{
	return m_lineAreaPaddingLeft + m_lineAreaPaddingRight +
		fontMetrics().horizontalAdvance(QLatin1Char('9')) * 8;
}
int HexTextEdit::thumbnailAreaWidth()
{
	QString strMaxLine(16, QChar('F'));
	QRect minRect = fontMetrics().boundingRect(strMaxLine);
	int minWidth = minRect.width();
	QRect cr = contentsRect();
	int thumbNailWidth = cr.width() - lineNumberAreaWidth() - hexStringAreaWidth();
	if (thumbNailWidth < minWidth)
		m_hasThumbnail = false;
	else
		m_hasThumbnail = true;
	return (m_hasThumbnail ? qMin(minWidth, thumbNailWidth) : 0);
}
int HexTextEdit::hexStringAreaWidth()
{
	QString strMaxLine(16 * 3, QChar('F'));
	QRect lineRect = fontMetrics().boundingRect(strMaxLine);
	return lineRect.width();
}
void HexTextEdit::updateLineNumberArea(const QRect& rect, int dy)
{
	if (dy) // scrolled vertically
	{
		m_lineNumberArea->scroll(0, dy);
		if (m_hasThumbnail)
			m_thumbnailArea->scroll(0, dy);
	}
	else
	{
		qDebug() << "update number and thumbnail area ";
		m_lineNumberArea->update(0, rect.y(), lineNumberAreaWidth(), rect.height());
		if (m_hasThumbnail)
			m_thumbnailArea->update(0, rect.y(), thumbnailAreaWidth(), rect.height());
	}

	if (rect.contains(viewport()->rect()))
		updateAreaWidth();
}

void HexTextEdit::highlightCurrentLine()
{
	QList<QTextEdit::ExtraSelection> extraSelections;

	if (!isReadOnly())
	{
		// QTextEdit::ExtraSelection selection;
		// selection.format.setBackground(m_currLineHighlightColor);
		// selection.format.setProperty(QTextFormat::FullWidthSelection, true);
		// selection.cursor = textCursor();
		// selection.cursor.clearSelection();
		// extraSelections.append(selection);
	}

	setExtraSelections(extraSelections);
}

void HexTextEdit::paintEvent(QPaintEvent* event)
{
	QPlainTextEdit::paintEvent(event);

	if (!m_hasThumbnail)
		return;
#if 0
	QPainter dc(viewport());
	dc.setRenderHint(QPainter::Antialiasing, true);
	int splitLineY = viewport()->rect().right();
	QPen verticalLinePen = QPen(QColor(Qt::gray));
	verticalLinePen.setStyle(Qt::DotLine);
	dc.setPen(verticalLinePen);
	//dc.drawLine(verticalLineX, contentsRect().top(), verticalLineX, contentsRect().bottom());
	dc.drawLine(splitLineY, contentsRect().top(), splitLineY, contentsRect().bottom());
#endif
}
void HexTextEdit::resizeEvent(QResizeEvent* e)
{
	QPlainTextEdit::resizeEvent(e);

	QString strMaxLine(48, QChar('F'));
	QRect lineRect = fontMetrics().boundingRect(strMaxLine);
	QRect cr = contentsRect();
	m_lineNumberArea->setGeometry(QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
	qDebug() << "resize number area rect:" << QString("%1 %2 %3 %4").arg(m_lineNumberArea->rect().x()).arg(m_lineNumberArea->rect().y()).arg(m_lineNumberArea->rect().width()).arg(m_lineNumberArea->rect().height());
	if (m_hasThumbnail)
	{
		m_thumbnailArea->setGeometry(
			QRect(cr.left() + lineNumberAreaWidth() + viewport()->width(),
				cr.top(),
				(cr.width() - lineNumberAreaWidth() - hexStringAreaWidth()),
				cr.height()));
		qDebug() << "resize thumbnail area rect:" << QString("%1 %2 %3 %4").arg(m_thumbnailArea->rect().x()).arg(m_thumbnailArea->rect().y()).arg(m_thumbnailArea->rect().width()).arg(m_thumbnailArea->rect().height());
	}
	static bool lastVScrollBarVisiableFlag = verticalScrollBar()->isVisible();

	if (verticalScrollBar()->isVisible() == false)
	{
		lastVScrollBarVisiableFlag = false;
	}
	else
	{
		if (verticalScrollBar()->isVisible() != lastVScrollBarVisiableFlag)
		{
			lastVScrollBarVisiableFlag = verticalScrollBar()->isVisible();
		}
	}
	updateAreaWidth();
}

void HexTextEdit::lineNumberAreaMouseEvent(QMouseEvent* event)
{
	QWidget::mousePressEvent(event);
}

void HexTextEdit::lineNumberAreaPaintEvent(QPaintEvent* event)
{
	QPainter painter(m_lineNumberArea);
	painter.setRenderHint(QPainter::Antialiasing, true);

	painter.fillRect(event->rect(), m_lineNumBgColor);
	qDebug() << "update number area rect:" << QString("%1 %2 %3 %4").arg(event->rect().x()).arg(event->rect().y()).arg(event->rect().width()).arg(event->rect().height());
	QTextBlock block = firstVisibleBlock();
	int blockNumber = block.blockNumber();
	int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
	int height = qRound(blockBoundingRect(block).height());
	int bottom = top + height;
#if 1
	int currLineNum = textCursor().blockNumber();
	while (block.isValid() && top <= event->rect().bottom())
	{
		if (block.isVisible() && bottom >= event->rect().top())
		{
			int lineNum = blockNumber + 1;
			if (m_lineNumHighlightEnabled && blockNumber == currLineNum)
			{
				QRect highLightAreaRect(0, top, lineNumberAreaWidth(), fontMetrics().height() + 1);
				painter.fillRect(highLightAreaRect, m_lineNumHighlightBgColor);
			}
			if (m_lineNumHighlightBold && blockNumber == currLineNum)
			{
				QFont font = painter.font();
				font.setBold(true);
				painter.setFont(font);
			}
			painter.setPen(m_lineNumTextColor);
			painter.drawText(0, top, lineNumberAreaWidth() - m_lineAreaPaddingRight, fontMetrics().height(),
				Qt::AlignRight, QString("%1").arg(blockNumber << 4, 8, 16, QChar('0')));
		}
		block = block.next();
		top = bottom;
		height = qRound(blockBoundingRect(block).height());
		bottom = top + height;
		++blockNumber;
	}
#endif
}
int HexTextEdit::countVisibleBlocks()
{
	int visibleBlockCount = 0;
	QTextBlock block = firstVisibleBlock();
	while (block.isValid() && block.isVisible()) {
		visibleBlockCount++;
		block = block.next();
	}
	return visibleBlockCount;
}
void HexTextEdit::thumbnailAreaPaintEvent(QPaintEvent* event)
{
	if (!m_hasThumbnail)
		return;

	QPainter painter(m_thumbnailArea);
	painter.setRenderHint(QPainter::Antialiasing, true);
	// painter.fillRect(event->rect(), palette().brush(QPalette::Base).color());
	painter.fillRect(event->rect(), m_thumbnailBgColor);
	qDebug() << "update thumbnail area rect:" << QString("%1 %2 %3 %4").arg(event->rect().x()).arg(event->rect().y()).arg(event->rect().width()).arg(event->rect().height());
	QTextBlock block = firstVisibleBlock();
	int blockNumber = block.blockNumber();
	int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
	int height = qRound(blockBoundingRect(block).height());
	int bottom = top + height;
	int currLineNum = textCursor().blockNumber();
	int currPosition = textCursor().position() % (48);
	char* data = m_data.data();
	while (block.isValid() && top <= event->rect().bottom())
	{
		if (block.isVisible() && bottom >= event->rect().top())
		{
			int loopFlag = 16;

			if ((blockNumber + 1) * 16 > m_dataSize)
				loopFlag = m_dataSize % 16;
			QString strChar;
			strChar.clear();
			for (int i = 0; i < loopFlag; i++)
			{
				if ((blockNumber * 16 + i) >= m_dataSize)
					break;
				if (data[blockNumber * 16 + i] < 32 || data[blockNumber * 16 + i] > 127)
				{
					strChar += QString(".");
				}
				else
				{
					unsigned char ch = data[blockNumber * 16 + i];
					strChar += QString::asprintf("%c", ch);
				}
			}
			if (m_thumbNailHighlightEnabled && blockNumber == currLineNum)
			{
				QRect highLightAreaRect(0, top, thumbnailAreaWidth(), fontMetrics().height() + 1);
				painter.fillRect(highLightAreaRect, m_lineNumHighlightBgColor);
				QRect highlightCharAreaRect(fontMetrics().horizontalAdvance('F') * currPosition, top, fontMetrics().horizontalAdvance('F'), fontMetrics().height() + 1);
				painter.fillRect(highlightCharAreaRect, m_thumbNailHighlightBgColor);
			}
			painter.setPen(m_thumbnailAreaTextColor);
			// painter.drawText(lineNumberAreaWidth() + hexStringAreaWidth(),
			//                  top,
			//                  fontMetrics().horizontalAdvance('F') * loopFlag,
			//                  fontMetrics().height(),
			//                  Qt::AlignRight, strChar);
			painter.drawText(0,
				top,
				fontMetrics().horizontalAdvance('F') * loopFlag,
				fontMetrics().height(),
				Qt::AlignRight, strChar);
		}
		block = block.next();
		top = bottom;
		height = qRound(blockBoundingRect(block).height());
		bottom = top + height;
		++blockNumber;
	}
}

void HexTextEdit::setData(QByteArray data)
{
	m_data = data;
	m_dataSize = m_data.size();
	if (m_loadThread->isRunning())
	{
		m_loadThread->quit();
		m_loadThread->wait();
	}
	m_loadThread->start();
}
void HexTextEdit::LoadDataText()
{
	clear();
	QString strData;
	char* data = m_data.data();
	for (int i = 0; i < m_dataSize; i++)
	{
		unsigned char byte = data[i];
		if ((i & 0xf) == 0xf)
			strData += QString("%1\n").arg(byte, 2, 16, QChar('0'));
		else
			strData += QString("%1 ").arg(byte, 2, 16, QChar('0'));
	}
	appendPlainText(strData);
	moveCursor(QTextCursor::Start);
}
