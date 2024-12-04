#ifndef HEX_TEXT_EDITOR_H
#define HEX_TEXT_EDITOR_H
 
#include <QPlainTextEdit>
#include <QObject>
#include <QWidget>
#include <QDebug>
#include <QThread>

QT_BEGIN_NAMESPACE
class QPaintEvent;
class QResizeEvent;
class QSize;
class QWidget;
class QMouseEvent;
QT_END_NAMESPACE
 
class LineNumberArea;
class ThumbnailArea;
class LoadThread;
 
class HexTextEdit : public QPlainTextEdit
{
    Q_OBJECT
public:
    HexTextEdit(QWidget *parent = nullptr);
    ~HexTextEdit();
 
    int lineNumberAreaWidth();
    int hexStringAreaWidth();
    int thumbnailAreaWidth();
    // 处理行号区域鼠标点击事件
    void lineNumberAreaMouseEvent(QMouseEvent *event);
    // 处理行号区重绘事件
    void lineNumberAreaPaintEvent(QPaintEvent *event);
    // 缩略图区重绘事件
    void thumbnailAreaPaintEvent(QPaintEvent *event);
    // 缩略图设置
    void setThumbnail(bool enable) { m_hasThumbnail = enable; }
    // 行号高亮设置
    void setLineNumHighlightBold(bool flag)        { m_lineNumHighlightBold = flag; };
    void setLineNumHighlightEnabled(bool flag)     { m_lineNumHighlightEnabled = flag; };
    void setThumbNailHighlightEnabled(bool flag)     { m_thumbNailHighlightEnabled = flag; };
    void setLineNumHightlightBgColor(QColor color) { m_lineNumHighlightBgColor = color; };
 
    // 行号颜色设置
    void setLineNumBgColor(QColor color)   { m_lineNumBgColor   = color; };
    void setLineThumbnailBgColor(QColor color)   { m_thumbnailBgColor   = color; };
    void setLineNumTextColor(QColor color) { m_lineNumTextColor = color; };
    // 设置Hex文本数据
    void setData(QByteArray data);
    //
    void setThumbnailAreaTextColor(QColor color) { m_thumbnailAreaTextColor = color; };
    int countVisibleBlocks();
    void LoadDataText();
 
protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
private slots:
    void updateAreaWidth(int newBlockCount=0);
    void highlightCurrentLine();
    void updateLineNumberArea(const QRect &rect, int dy);

private:
    QWidget *m_lineNumberArea = nullptr;  // 行号区对象
    QWidget *m_thumbnailArea  = nullptr;   // 缩略图区对象
    QThread *m_loadThread = nullptr;         // 加载数据
    QByteArray m_data;
    quint32 m_dataSize = 0;
    quint32 m_holdSize = 0;
 
    int m_lineAreaPaddingLeft  = 5;   //行号文字左侧留5像素画标记
    int m_lineAreaPaddingRight = 5;   //行号文字右侧留5像素画标记
 
    // 高亮行背景色
    QColor m_currLineHighlightColor = QColor(0x30, 0x50, 0x80).lighter();
 
    // 行号区背景色
    QColor m_lineNumBgColor = QColor(0x40, 0x40, 0x40); //QColor(0x60, 0x50, 0x60);
    // QColor m_lineNumBgColor = QColor(Qt::green); //QColor(0x60, 0x50, 0x60);
    // 行号文本颜色
    QColor m_lineNumTextColor  = QColor(Qt::yellow).lighter();
    // 行号是否高亮
    bool m_lineNumHighlightEnabled = true;
    bool m_thumbNailHighlightEnabled = true;
    // 行号高亮颜色
    QColor m_lineNumHighlightBgColor = m_currLineHighlightColor; //Qt::blue;
    // 当前行行号是否加粗显示
    bool m_lineNumHighlightBold = false;

    bool m_hasThumbnail = true;       //是否显示右侧缩略图
    // 缩略图区文字颜色
    QColor m_thumbnailAreaTextColor = QColor(Qt::yellow).lighter();
    QColor m_thumbnailBgColor  = QColor(Qt::lightGray);
    QColor m_thumbNailHighlightBgColor = m_currLineHighlightColor; //Qt::blue;
};

class LineNumberArea : public QWidget
{
public:
    LineNumberArea(HexTextEdit *editor) : QWidget(editor), m_hexEditor(editor)
    {
    }
 
    QSize sizeHint() const override
    {
        return QSize(m_hexEditor->lineNumberAreaWidth(), 0);
    }
 
protected:
    void paintEvent(QPaintEvent *event) override
    {
        m_hexEditor->lineNumberAreaPaintEvent(event);
    }
 
    void mousePressEvent(QMouseEvent *event) override
    {
        m_hexEditor->lineNumberAreaMouseEvent(event);
    }
 
private:
    HexTextEdit *m_hexEditor;
};
 
class ThumbnailArea : public QWidget
{
public:
    ThumbnailArea(HexTextEdit *editor) : QWidget(editor), m_hexEditor(editor)
    {
 
    }
 
    QSize sizeHint() const override
    {
        return QSize(m_hexEditor->thumbnailAreaWidth(), 0); //QSize(m_hexEditor->lineNumberAreaWidth(), 0);
    }
protected:
    void paintEvent(QPaintEvent *event) override
    {
        m_hexEditor->thumbnailAreaPaintEvent(event);
    }
 
private:
    HexTextEdit *m_hexEditor;
};

class LoadThread : public QThread
{
    Q_OBJECT
public:
    LoadThread(HexTextEdit* editor = nullptr):QThread(editor), m_hexEditor(editor){
    }
    ~LoadThread(){
        quit();
        wait();
    }
protected:
    void run() override
    {
        m_hexEditor->LoadDataText();
    }
private:
    HexTextEdit *m_hexEditor;
};
 
#endif // HEX_TEXT_EDITOR_H