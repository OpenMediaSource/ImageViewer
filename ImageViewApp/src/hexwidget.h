#ifndef HEXWIDGET_H
#define HEXWIDGET_H

#include <QWidget>
#include <QFile>
#include <QTextEdit>
#include <QListWidget>

QT_BEGIN_NAMESPACE
namespace Ui { class HexWidget; }
QT_END_NAMESPACE
class HexWidget : public QWidget
{
    Q_OBJECT

public:
    HexWidget(QWidget *parent = nullptr);
    ~HexWidget();
    Ui::HexWidget *ui;
    // ... 其他成员函数 ...
private slots:
    void onOpenFile(QString fileName);
    void onSearch();
    void onNextMatch();
    void onPreviousMatch();
signals:
    void updateCanvasNotice(QString notice);
    void freshImageSize(int size);
private:
    void displayFileContents();
    void searchAndHighlight(const QString &searchTerm);
    void updateDisplayArea(int offset);  

    // ... 其他槽函数 ...
private:
    QListWidget *matchesList;
    QFile *file;
    QByteArray fileData;
    QList<int> matchOffsets;
    int currentMatchIndex;
    // ... 其他UI元素 ...

    // ... 私有成员函数 ...
};

#endif // HexWidget_H