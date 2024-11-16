#ifndef __IMAGE_TAB_WIDGET_H
#define __IMAGE_TAB_WIDGET_H

#include <QTabWidget>
#include "imageutils.h"
#include "imagecanvas.h"

QT_BEGIN_NAMESPACE
namespace Ui { class ImageTabWidget; }
QT_END_NAMESPACE
class ImageTabWidget : public QTabWidget
{
    Q_OBJECT
public:
    Ui::ImageTabWidget *ui;
    ImageTabWidget(QWidget *parent);
private:
    void setupUi();

};
#endif