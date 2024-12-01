#include <QFileDialog>
#include <QTextStream>
#include <QScrollBar>
#include <QMessageBox>
#include "hexwidget.h"
#include "ui_hexwidget.h"
#include "hextextedit.h"

HexWidget::HexWidget(QWidget *parent) : QWidget(parent),ui(new Ui::HexWidget)
{
    // 初始化UI
    ui->setupUi(this);

    ui->displayArea->setWordWrapMode(QTextOption::NoWrap);
    ui->displayArea->setLineNumHighlightEnabled(true);
    ui->displayArea->setFont(QFont("JetBrains Mono", 12));
    ui->displayArea->setThumbnail(true);
    ui->displayArea->setReadOnly(true);
    connect(ui->searchButton,SIGNAL(clicked()),this,SLOT(onSearch()));
    connect(ui->prevButton,SIGNAL(clicked()),this,SLOT(onPreviousMatch()));
    connect(ui->nextButton,SIGNAL(clicked()),this,SLOT(onNextMatch()));
}
HexWidget::~HexWidget()
{
    disconnect(ui->searchButton,0,0,0);
    disconnect(ui->prevButton,0,0,0);
    disconnect(ui->nextButton,0,0,0);
}
void HexWidget::onOpenFile(QString filePath)
{
    if (!filePath.isEmpty())
    {
        if (file)
        {
            if (file->isOpen())
            {
                file->close();
            }
            delete file;
        }
        file = new QFile(filePath);
        if (file->open(QIODevice::ReadOnly))
        {
            fileData = file->readAll();
            emit freshImageSize(fileData.size());
            displayFileContents();
            file->close();
        }
        else
        {
            QMessageBox::warning(this, "Error", "Cannot open file.");
        }
    }
}
void HexWidget::onSearch()
{
    QString searchTerm=ui->searchInput->text();
    if (!searchTerm.isEmpty())
    {
        searchAndHighlight(searchTerm);
    }
}
void HexWidget::onNextMatch()
{
    if (matchOffsets.isEmpty() || currentMatchIndex == -1)
        return;
    int nextIndex = (currentMatchIndex + 1) % matchOffsets.size();
    updateDisplayArea(matchOffsets[nextIndex]);
    currentMatchIndex = nextIndex;
    matchesList->setCurrentRow(nextIndex);
}
void HexWidget::onPreviousMatch()
{
    if (matchOffsets.isEmpty() || currentMatchIndex == -1)
        return;
    int prevIndex = (currentMatchIndex - 1 + matchOffsets.size()) % matchOffsets.size();
    updateDisplayArea(matchOffsets[prevIndex]);
    currentMatchIndex = prevIndex;
    matchesList->setCurrentRow(prevIndex);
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
void HexWidget::searchAndHighlight(const QString &searchTerm)
{
    matchOffsets.clear();
    matchesList->clear();
    QTextCursor cursor(ui->displayArea->document());
    QString content = ui->displayArea->toPlainText();
    int index = 0;
    while ((index = content.indexOf(searchTerm, index)) != -1)
    {
        matchOffsets.append(index);
        matchesList->addItem(QString("0x%1").arg(index, 0, 16));
        index += searchTerm.length();
    }
    if (!matchOffsets.isEmpty())
    {
        currentMatchIndex = 0;
        updateDisplayArea(matchOffsets[0]);
        matchesList->setCurrentRow(0);
        ui->nextButton->setEnabled(true);
        ui->prevButton->setEnabled(true);
    }
    else
    {
        currentMatchIndex = -1;
        ui->nextButton->setEnabled(false);
        ui->prevButton->setEnabled(false);
    }
}
void HexWidget::updateDisplayArea(int offset)
{
    QTextCursor cursor(ui->displayArea->document());
    cursor.movePosition(QTextCursor::Start);
    cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::MoveAnchor, offset);
    ui->displayArea->setTextCursor(cursor);
    ui->displayArea->ensureCursorVisible();
}
