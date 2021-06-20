#ifndef IMAGEWIDGET_H
#define IMAGEWIDGET_H

#include <QWidget>
#include <QPainter>

class ImageWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ImageWidget(QWidget *parent = nullptr);
    ~ImageWidget();
    void addImage(const QString imagePath);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVector<QString> imageFileVector;
};

#endif // IMAGEWIDGET_H
