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
    void onResetMatch();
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
    QList<QString> matchesList;
    QFile *file;
    QByteArray fileData;
    QList<int> matchOffsets;
    int privMatchIndex;
    int nextMatchIndex;
    int currentMatchIndex;
    QString curFileName;
    // ... 私有成员函数 ...
};

#endif // HexWidget_H