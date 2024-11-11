#ifndef __IMAGE_TAB_WIDGET_H
#define __IMAGE_TAB_WIDGET_H

#include <QTabWidget>
#include "imageutils.h"
#include "imagecanvas.h"

class ImageTabWidget : public QTabWidget
{
    Q_OBJECT
public:
    ImageCanvas *imgCanvas;
    ImageTabWidget(QWidget *parent);
private:
    void setupUi();
};
#endif