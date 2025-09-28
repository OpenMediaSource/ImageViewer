#include "hextextedit.h"
#include <QPainter>
#include <QTextBlock>
#include <QByteArray>
#include <QScrollBar>

HexTextEdit::HexTextEdit(QWidget *parent) : QPlainTextEdit(parent)
{
    m_loadThread = new LoadThread(this);
    // 创建行号区对象
    m_lineNumberArea = new LineNumberArea(this);
    m_lineNumberArea->setCursor(Qt::ArrowCursor);
    m_hasThumbnail = true;
    // 创建缩略图对象
    m_thumbnailArea = new ThumbnailArea(this);
    m_thumbnailArea->setCursor(Qt::OpenHandCursor);

    viewport()->setCursor(Qt::PointingHandCursor); // 更改文本区鼠标指针
    setCursorWidth(2);                             // 光标宽度

    updateAreaWidth();
    connect(this, &HexTextEdit::blockCountChanged, this, &HexTextEdit::updateAreaWidth);
    connect(this, &HexTextEdit::updateRequest, this, &HexTextEdit::updateLineNumberArea);
    connect(this, &HexTextEdit::cursorPositionChanged, this, &HexTextEdit::highlightCurrentLine);
}

HexTextEdit::~HexTextEdit()
{
}

// 重新计算行号区域宽度，当行数目变化时，blockCountChanged事件触发本函数计算。
void HexTextEdit::updateAreaWidth(int newBlockCount)
{
    // PlainEdit 默认视口Margin为0，0，0，0，表示滚动区边缘到左、顶、右、底的距离
    // 左侧设置为行号区域宽度，则左侧行号区等同于从视口滚动区剥离，
    // 主体文字将不会显示在左侧被剥离的区域。
    int vScrollBarWidth = verticalScrollBar()->isVisible() ? verticalScrollBar()->rect().width() : 0;
    int rightMargin = thumbnailAreaWidth() + vScrollBarWidth;
    setViewportMargins(lineNumberAreaWidth(), 0, rightMargin, 0);
    QRect cr = contentsRect();
    // 右侧视口margin改变后会导致textEdit横向滚动条无法出现，设置一下滚动条最大宽度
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
    // 缩略图显示输出 16 Hex数字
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
    // 缩略图显示输出 16 Hex数字
    QString strMaxLine(16 * 3, QChar('F'));
    QRect lineRect = fontMetrics().boundingRect(strMaxLine);
    return lineRect.width();
}
// updateReqest信号触发本函数
// 文本卷动时，rect包含整个视口区域，
// 当文本垂直卷动时，dy参数携带视口卷动的像素数。
void HexTextEdit::updateLineNumberArea(const QRect &rect, int dy)
{
    if (dy) // scrolled vertically
    {
        m_lineNumberArea->scroll(0, dy); // 行号区同步滚动dy像素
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

void HexTextEdit::paintEvent(QPaintEvent *event)
{
    QPlainTextEdit::paintEvent(event);

    if (!m_hasThumbnail)
        return;
#if 0
    QPainter dc(viewport());
 
    // 开启反锯齿
    dc.setRenderHint(QPainter::Antialiasing, true);
 
    // 右侧缩略图虚线位置y坐标
    int splitLineY = viewport()->rect().right();
 
    QPen verticalLinePen = QPen(QColor(Qt::gray));
    verticalLinePen.setStyle(Qt::DotLine);
    dc.setPen(verticalLinePen);
    // 绘制左侧行号与正文分隔线
    //dc.drawLine(verticalLineX, contentsRect().top(), verticalLineX, contentsRect().bottom());
    // 绘制右侧提示线
    dc.drawLine(splitLineY, contentsRect().top(), splitLineY, contentsRect().bottom());
#endif
}
// PlainEdit大小变化时，同步更新行号区域大小
void HexTextEdit::resizeEvent(QResizeEvent *e)
{
    QPlainTextEdit::resizeEvent(e);

    QString strMaxLine(48, QChar('F'));
    QRect lineRect = fontMetrics().boundingRect(strMaxLine);
    QRect cr = contentsRect();
    // 设定行号区大小
    m_lineNumberArea->setGeometry(QRect(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height()));
    qDebug() << "resize number area rect:" << QString("%1 %2 %3 %4").arg(m_lineNumberArea->rect().x()).arg(m_lineNumberArea->rect().y()).arg(m_lineNumberArea->rect().width()).arg(m_lineNumberArea->rect().height());
    // viewPort 同时设置左右两侧区域时，似乎有bug（仅设置左侧行号区域无问题）
    // 因此resize这里增加重新设置viewPort Margin，但重设viewPort Margin，又会引起resize事件
    // 会引起循环，加入一些保护条件
    // 设定缩略图区大小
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

void HexTextEdit::lineNumberAreaMouseEvent(QMouseEvent *event)
{
    QWidget::mousePressEvent(event);
}

void HexTextEdit::lineNumberAreaPaintEvent(QPaintEvent *event)
{
    QPainter painter(m_lineNumberArea);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // 绘制行号默认背景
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
            // 当前行号背景高亮与否
            if (m_lineNumHighlightEnabled && blockNumber == currLineNum)
            {
                QRect highLightAreaRect(0, top, lineNumberAreaWidth(), fontMetrics().height() + 1);
                painter.fillRect(highLightAreaRect, m_lineNumHighlightBgColor);
            }
            //当前行的行号字体加粗与否
            if (m_lineNumHighlightBold && blockNumber == currLineNum)
            {
                QFont font = painter.font();
                font.setBold(true);
                painter.setFont(font);
            }
            painter.setPen(m_lineNumTextColor);
            //右对齐方式绘制行号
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
void HexTextEdit::thumbnailAreaPaintEvent(QPaintEvent *event)
{
    if (!m_hasThumbnail)
        return;

    QPainter painter(m_thumbnailArea);
    painter.setRenderHint(QPainter::Antialiasing, true);
    // 绘制缩略图区默认背景
    // painter.fillRect(event->rect(), palette().brush(QPalette::Base).color());
    painter.fillRect(event->rect(), m_thumbnailBgColor);
    qDebug() << "update thumbnail area rect:" << QString("%1 %2 %3 %4").arg(event->rect().x()).arg(event->rect().y()).arg(event->rect().width()).arg(event->rect().height());
    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int height = qRound(blockBoundingRect(block).height());
    int bottom = top + height;
    int currLineNum = textCursor().blockNumber();
    int currPosition = textCursor().position()%(48);
    char* data = m_data.data();
    while (block.isValid() && top <= event->rect().bottom())
    {
        if (block.isVisible() && bottom >= event->rect().top())
        {
            // 右对齐方式绘制char字符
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
            // 当前行号背景高亮与否
            if (m_thumbNailHighlightEnabled && blockNumber == currLineNum)
            {
                QRect highLightAreaRect(0, top, thumbnailAreaWidth(), fontMetrics().height() + 1);
                painter.fillRect(highLightAreaRect, m_lineNumHighlightBgColor);
                QRect highlightCharAreaRect(fontMetrics().horizontalAdvance('F') * currPosition, top,fontMetrics().horizontalAdvance('F'), fontMetrics().height() + 1);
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
    if(m_loadThread->isRunning())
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
