/********************************************************************************
** Form generated from reading UI file 'mainwindow.ui'
**
** Created by: Qt User Interface Compiler version 5.9.9
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_MAINWINDOW_H
#define UI_MAINWINDOW_H

#include <QtCore/QVariant>
#include <QtWidgets/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include <imagewidget.h>

QT_BEGIN_NAMESPACE

class Ui_MainWindow
{
public:
    QAction *actionOpen;
    QAction *actionClose;
    QAction *actionExit;
    QAction *actionYUV;
    QAction *actionAYUV;
    QAction *action444P;
    QAction *actionYV24;
    QAction *actionYV32;
    QAction *actionY410;
    QAction *actionY416;
    QAction *actionYUY2;
    QAction *actionP208;
    QAction *action422H;
    QAction *actionY210;
    QAction *actionY216;
    QAction *actionYV16;
    QAction *actionP010;
    QAction *actionP016;
    QAction *actionVYUY;
    QAction *actionYVYU;
    QAction *actionNV12;
    QAction *actionNV21;
    QAction *actionYV12;
    QAction *actionI420;
    QAction *actionI010;
    QAction *action422V;
    QAction *actionNV11;
    QAction *action411P;
    QAction *action411R;
    QAction *actionRGBA;
    QAction *actionBGRA;
    QAction *actionARGB;
    QAction *actionABGR;
    QAction *actionRGBX;
    QAction *actionGBRX;
    QAction *actionXRGB;
    QAction *actionRGBP;
    QAction *actionBGRP;
    QAction *actionBGR565;
    QAction *actionRGB565;
    QAction *actionARGB64;
    QAction *actionABGR64;
    QAction *actionAR30;
    QAction *actionAB30;
    QAction *actionY800;
    QAction *actionAI44;
    QAction *actionY8;
    QAction *actionY16;
    QAction *actionPNG;
    QAction *actionJPEG;
    QAction *actionBMP;
    QAction *actionFmtTrans;
    QAction *action1920x1080;
    QAction *action1280x720;
    QAction *action720x480;
    QAction *actionsingle;
    QAction *actionmuti;
    QAction *actionothers;
    QWidget *centralwidget;
    QGridLayout *gridLayout;
    QVBoxLayout *verticalLayout;
    QVBoxLayout *verticalLayout_2;
    QHBoxLayout *horizontalLayout;
    QVBoxLayout *verticalLayout_3;
    QHBoxLayout *horizontalLayout_2;
    QLabel *labelPath;
    QLineEdit *lineEditPath;
    QHBoxLayout *horizontalLayout_3;
    QLabel *labelWidth;
    QLineEdit *lineEditWidth;
    QLabel *labelHeight;
    QLineEdit *lineEditHeight;
    QLabel *labelFormat;
    QLineEdit *lineEditFomat;
    QPushButton *showButton;
    ImageWidget *widget;
    QMenuBar *menubar;
    QMenu *menuFile;
    QMenu *menuFormat;
    QMenu *menuYUV444;
    QMenu *menuYUV422;
    QMenu *menuYUV440;
    QMenu *menuYUV420;
    QMenu *menuYUV411;
    QMenu *menuRGB;
    QMenu *menuGRAY;
    QMenu *menuNormal;
    QMenu *menuTrans;
    QMenu *menuHelp;
    QMenu *menuSize;
    QMenu *menu1080P;
    QMenu *menu720P;
    QMenu *menu480P;
    QMenu *menuMode;
    QStatusBar *statusbar;

    void setupUi(QMainWindow *MainWindow)
    {
        if (MainWindow->objectName().isEmpty())
            MainWindow->setObjectName(QStringLiteral("MainWindow"));
        MainWindow->resize(1200, 900);
        QFont font;
        font.setPointSize(12);
        MainWindow->setFont(font);
        MainWindow->setIconSize(QSize(48, 48));
        MainWindow->setDocumentMode(false);
        actionOpen = new QAction(MainWindow);
        actionOpen->setObjectName(QStringLiteral("actionOpen"));
        actionOpen->setFont(font);
        actionClose = new QAction(MainWindow);
        actionClose->setObjectName(QStringLiteral("actionClose"));
        actionExit = new QAction(MainWindow);
        actionExit->setObjectName(QStringLiteral("actionExit"));
        actionYUV = new QAction(MainWindow);
        actionYUV->setObjectName(QStringLiteral("actionYUV"));
        actionYUV->setCheckable(true);
        actionYUV->setFont(font);
        actionAYUV = new QAction(MainWindow);
        actionAYUV->setObjectName(QStringLiteral("actionAYUV"));
        actionAYUV->setCheckable(true);
        actionAYUV->setFont(font);
        action444P = new QAction(MainWindow);
        action444P->setObjectName(QStringLiteral("action444P"));
        action444P->setCheckable(true);
        action444P->setFont(font);
        actionYV24 = new QAction(MainWindow);
        actionYV24->setObjectName(QStringLiteral("actionYV24"));
        actionYV24->setCheckable(true);
        actionYV24->setFont(font);
        actionYV32 = new QAction(MainWindow);
        actionYV32->setObjectName(QStringLiteral("actionYV32"));
        actionYV32->setCheckable(true);
        actionYV32->setFont(font);
        actionY410 = new QAction(MainWindow);
        actionY410->setObjectName(QStringLiteral("actionY410"));
        actionY410->setCheckable(true);
        actionY410->setFont(font);
        actionY416 = new QAction(MainWindow);
        actionY416->setObjectName(QStringLiteral("actionY416"));
        actionY416->setCheckable(true);
        actionY416->setFont(font);
        actionYUY2 = new QAction(MainWindow);
        actionYUY2->setObjectName(QStringLiteral("actionYUY2"));
        actionYUY2->setCheckable(true);
        actionYUY2->setFont(font);
        actionP208 = new QAction(MainWindow);
        actionP208->setObjectName(QStringLiteral("actionP208"));
        actionP208->setCheckable(true);
        actionP208->setFont(font);
        action422H = new QAction(MainWindow);
        action422H->setObjectName(QStringLiteral("action422H"));
        action422H->setCheckable(true);
        action422H->setFont(font);
        actionY210 = new QAction(MainWindow);
        actionY210->setObjectName(QStringLiteral("actionY210"));
        actionY210->setCheckable(true);
        actionY210->setFont(font);
        actionY216 = new QAction(MainWindow);
        actionY216->setObjectName(QStringLiteral("actionY216"));
        actionY216->setCheckable(true);
        actionY216->setFont(font);
        actionYV16 = new QAction(MainWindow);
        actionYV16->setObjectName(QStringLiteral("actionYV16"));
        actionYV16->setCheckable(true);
        actionYV16->setFont(font);
        actionP010 = new QAction(MainWindow);
        actionP010->setObjectName(QStringLiteral("actionP010"));
        actionP010->setCheckable(true);
        actionP010->setFont(font);
        actionP016 = new QAction(MainWindow);
        actionP016->setObjectName(QStringLiteral("actionP016"));
        actionP016->setCheckable(true);
        actionP016->setFont(font);
        actionVYUY = new QAction(MainWindow);
        actionVYUY->setObjectName(QStringLiteral("actionVYUY"));
        actionVYUY->setCheckable(true);
        actionVYUY->setFont(font);
        actionYVYU = new QAction(MainWindow);
        actionYVYU->setObjectName(QStringLiteral("actionYVYU"));
        actionYVYU->setCheckable(true);
        actionYVYU->setFont(font);
        actionNV12 = new QAction(MainWindow);
        actionNV12->setObjectName(QStringLiteral("actionNV12"));
        actionNV12->setCheckable(true);
        actionNV12->setFont(font);
        actionNV21 = new QAction(MainWindow);
        actionNV21->setObjectName(QStringLiteral("actionNV21"));
        actionNV21->setCheckable(true);
        actionNV21->setFont(font);
        actionYV12 = new QAction(MainWindow);
        actionYV12->setObjectName(QStringLiteral("actionYV12"));
        actionYV12->setCheckable(true);
        actionYV12->setFont(font);
        actionI420 = new QAction(MainWindow);
        actionI420->setObjectName(QStringLiteral("actionI420"));
        actionI420->setCheckable(true);
        actionI420->setFont(font);
        actionI010 = new QAction(MainWindow);
        actionI010->setObjectName(QStringLiteral("actionI010"));
        actionI010->setCheckable(true);
        actionI010->setFont(font);
        action422V = new QAction(MainWindow);
        action422V->setObjectName(QStringLiteral("action422V"));
        action422V->setCheckable(true);
        action422V->setFont(font);
        actionNV11 = new QAction(MainWindow);
        actionNV11->setObjectName(QStringLiteral("actionNV11"));
        actionNV11->setCheckable(true);
        actionNV11->setFont(font);
        action411P = new QAction(MainWindow);
        action411P->setObjectName(QStringLiteral("action411P"));
        action411P->setCheckable(true);
        action411P->setFont(font);
        action411R = new QAction(MainWindow);
        action411R->setObjectName(QStringLiteral("action411R"));
        action411R->setCheckable(true);
        action411R->setFont(font);
        actionRGBA = new QAction(MainWindow);
        actionRGBA->setObjectName(QStringLiteral("actionRGBA"));
        actionRGBA->setCheckable(true);
        actionRGBA->setFont(font);
        actionBGRA = new QAction(MainWindow);
        actionBGRA->setObjectName(QStringLiteral("actionBGRA"));
        actionBGRA->setCheckable(true);
        actionBGRA->setFont(font);
        actionARGB = new QAction(MainWindow);
        actionARGB->setObjectName(QStringLiteral("actionARGB"));
        actionARGB->setCheckable(true);
        actionARGB->setFont(font);
        actionABGR = new QAction(MainWindow);
        actionABGR->setObjectName(QStringLiteral("actionABGR"));
        actionABGR->setCheckable(true);
        actionABGR->setFont(font);
        actionRGBX = new QAction(MainWindow);
        actionRGBX->setObjectName(QStringLiteral("actionRGBX"));
        actionRGBX->setCheckable(true);
        actionRGBX->setFont(font);
        actionGBRX = new QAction(MainWindow);
        actionGBRX->setObjectName(QStringLiteral("actionGBRX"));
        actionGBRX->setCheckable(true);
        actionGBRX->setFont(font);
        actionXRGB = new QAction(MainWindow);
        actionXRGB->setObjectName(QStringLiteral("actionXRGB"));
        actionXRGB->setCheckable(true);
        actionXRGB->setFont(font);
        actionRGBP = new QAction(MainWindow);
        actionRGBP->setObjectName(QStringLiteral("actionRGBP"));
        actionRGBP->setCheckable(true);
        actionRGBP->setFont(font);
        actionBGRP = new QAction(MainWindow);
        actionBGRP->setObjectName(QStringLiteral("actionBGRP"));
        actionBGRP->setCheckable(true);
        actionBGRP->setFont(font);
        actionBGR565 = new QAction(MainWindow);
        actionBGR565->setObjectName(QStringLiteral("actionBGR565"));
        actionBGR565->setCheckable(true);
        actionBGR565->setFont(font);
        actionRGB565 = new QAction(MainWindow);
        actionRGB565->setObjectName(QStringLiteral("actionRGB565"));
        actionRGB565->setCheckable(true);
        actionRGB565->setFont(font);
        actionARGB64 = new QAction(MainWindow);
        actionARGB64->setObjectName(QStringLiteral("actionARGB64"));
        actionARGB64->setCheckable(true);
        actionARGB64->setFont(font);
        actionABGR64 = new QAction(MainWindow);
        actionABGR64->setObjectName(QStringLiteral("actionABGR64"));
        actionABGR64->setCheckable(true);
        actionABGR64->setFont(font);
        actionAR30 = new QAction(MainWindow);
        actionAR30->setObjectName(QStringLiteral("actionAR30"));
        actionAR30->setCheckable(true);
        actionAR30->setFont(font);
        actionAB30 = new QAction(MainWindow);
        actionAB30->setObjectName(QStringLiteral("actionAB30"));
        actionAB30->setCheckable(true);
        actionAB30->setFont(font);
        actionY800 = new QAction(MainWindow);
        actionY800->setObjectName(QStringLiteral("actionY800"));
        actionY800->setCheckable(true);
        actionY800->setFont(font);
        actionAI44 = new QAction(MainWindow);
        actionAI44->setObjectName(QStringLiteral("actionAI44"));
        actionAI44->setCheckable(true);
        actionAI44->setFont(font);
        actionY8 = new QAction(MainWindow);
        actionY8->setObjectName(QStringLiteral("actionY8"));
        actionY8->setCheckable(true);
        actionY8->setFont(font);
        actionY16 = new QAction(MainWindow);
        actionY16->setObjectName(QStringLiteral("actionY16"));
        actionY16->setCheckable(true);
        actionY16->setFont(font);
        actionPNG = new QAction(MainWindow);
        actionPNG->setObjectName(QStringLiteral("actionPNG"));
        actionPNG->setCheckable(true);
        actionPNG->setChecked(true);
        actionPNG->setFont(font);
        actionJPEG = new QAction(MainWindow);
        actionJPEG->setObjectName(QStringLiteral("actionJPEG"));
        actionJPEG->setCheckable(true);
        actionJPEG->setFont(font);
        actionBMP = new QAction(MainWindow);
        actionBMP->setObjectName(QStringLiteral("actionBMP"));
        actionBMP->setCheckable(true);
        actionBMP->setFont(font);
        actionFmtTrans = new QAction(MainWindow);
        actionFmtTrans->setObjectName(QStringLiteral("actionFmtTrans"));
        actionFmtTrans->setCheckable(true);
        actionFmtTrans->setChecked(true);
        actionFmtTrans->setFont(font);
        action1920x1080 = new QAction(MainWindow);
        action1920x1080->setObjectName(QStringLiteral("action1920x1080"));
        action1920x1080->setCheckable(true);
        action1920x1080->setChecked(true);
        action1920x1080->setFont(font);
        action1280x720 = new QAction(MainWindow);
        action1280x720->setObjectName(QStringLiteral("action1280x720"));
        action1280x720->setCheckable(true);
        action1280x720->setFont(font);
        action720x480 = new QAction(MainWindow);
        action720x480->setObjectName(QStringLiteral("action720x480"));
        action720x480->setCheckable(true);
        action720x480->setFont(font);
        actionsingle = new QAction(MainWindow);
        actionsingle->setObjectName(QStringLiteral("actionsingle"));
        actionsingle->setCheckable(true);
        actionsingle->setChecked(true);
        actionsingle->setFont(font);
        actionmuti = new QAction(MainWindow);
        actionmuti->setObjectName(QStringLiteral("actionmuti"));
        actionmuti->setCheckable(true);
        actionmuti->setChecked(false);
        actionmuti->setFont(font);
        actionothers = new QAction(MainWindow);
        actionothers->setObjectName(QStringLiteral("actionothers"));
        actionothers->setCheckable(true);
        centralwidget = new QWidget(MainWindow);
        centralwidget->setObjectName(QStringLiteral("centralwidget"));
        gridLayout = new QGridLayout(centralwidget);
        gridLayout->setObjectName(QStringLiteral("gridLayout"));
        verticalLayout = new QVBoxLayout();
        verticalLayout->setSpacing(0);
        verticalLayout->setObjectName(QStringLiteral("verticalLayout"));
        verticalLayout->setSizeConstraint(QLayout::SetDefaultConstraint);
        verticalLayout->setContentsMargins(5, 5, 5, 5);
        verticalLayout_2 = new QVBoxLayout();
        verticalLayout_2->setObjectName(QStringLiteral("verticalLayout_2"));
        horizontalLayout = new QHBoxLayout();
        horizontalLayout->setObjectName(QStringLiteral("horizontalLayout"));
        horizontalLayout->setContentsMargins(5, 5, 5, 5);
        verticalLayout_3 = new QVBoxLayout();
        verticalLayout_3->setSpacing(5);
        verticalLayout_3->setObjectName(QStringLiteral("verticalLayout_3"));
        horizontalLayout_2 = new QHBoxLayout();
        horizontalLayout_2->setSpacing(5);
        horizontalLayout_2->setObjectName(QStringLiteral("horizontalLayout_2"));
        horizontalLayout_2->setContentsMargins(5, 5, 5, 5);
        labelPath = new QLabel(centralwidget);
        labelPath->setObjectName(QStringLiteral("labelPath"));
        labelPath->setFont(font);
        labelPath->setAlignment(Qt::AlignCenter);

        horizontalLayout_2->addWidget(labelPath);

        lineEditPath = new QLineEdit(centralwidget);
        lineEditPath->setObjectName(QStringLiteral("lineEditPath"));
        QSizePolicy sizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        sizePolicy.setHorizontalStretch(0);
        sizePolicy.setVerticalStretch(0);
        sizePolicy.setHeightForWidth(lineEditPath->sizePolicy().hasHeightForWidth());
        lineEditPath->setSizePolicy(sizePolicy);
        QFont font1;
        font1.setPointSize(16);
        lineEditPath->setFont(font1);

        horizontalLayout_2->addWidget(lineEditPath);

        horizontalLayout_2->setStretch(0, 1);
        horizontalLayout_2->setStretch(1, 9);

        verticalLayout_3->addLayout(horizontalLayout_2);

        horizontalLayout_3 = new QHBoxLayout();
        horizontalLayout_3->setSpacing(5);
        horizontalLayout_3->setObjectName(QStringLiteral("horizontalLayout_3"));
        horizontalLayout_3->setContentsMargins(5, 5, 5, 5);
        labelWidth = new QLabel(centralwidget);
        labelWidth->setObjectName(QStringLiteral("labelWidth"));
        labelWidth->setFont(font);
        labelWidth->setAlignment(Qt::AlignCenter);

        horizontalLayout_3->addWidget(labelWidth);

        lineEditWidth = new QLineEdit(centralwidget);
        lineEditWidth->setObjectName(QStringLiteral("lineEditWidth"));
        sizePolicy.setHeightForWidth(lineEditWidth->sizePolicy().hasHeightForWidth());
        lineEditWidth->setSizePolicy(sizePolicy);
        lineEditWidth->setFont(font1);

        horizontalLayout_3->addWidget(lineEditWidth);

        labelHeight = new QLabel(centralwidget);
        labelHeight->setObjectName(QStringLiteral("labelHeight"));
        labelHeight->setAlignment(Qt::AlignCenter);

        horizontalLayout_3->addWidget(labelHeight);

        lineEditHeight = new QLineEdit(centralwidget);
        lineEditHeight->setObjectName(QStringLiteral("lineEditHeight"));
        QSizePolicy sizePolicy1(QSizePolicy::Expanding, QSizePolicy::Expanding);
        sizePolicy1.setHorizontalStretch(0);
        sizePolicy1.setVerticalStretch(0);
        sizePolicy1.setHeightForWidth(lineEditHeight->sizePolicy().hasHeightForWidth());
        lineEditHeight->setSizePolicy(sizePolicy1);
        lineEditHeight->setFont(font1);

        horizontalLayout_3->addWidget(lineEditHeight);

        labelFormat = new QLabel(centralwidget);
        labelFormat->setObjectName(QStringLiteral("labelFormat"));
        labelFormat->setFont(font);
        labelFormat->setAlignment(Qt::AlignCenter);

        horizontalLayout_3->addWidget(labelFormat);

        lineEditFomat = new QLineEdit(centralwidget);
        lineEditFomat->setObjectName(QStringLiteral("lineEditFomat"));
        sizePolicy.setHeightForWidth(lineEditFomat->sizePolicy().hasHeightForWidth());
        lineEditFomat->setSizePolicy(sizePolicy);
        lineEditFomat->setFont(font1);

        horizontalLayout_3->addWidget(lineEditFomat);

        horizontalLayout_3->setStretch(0, 1);
        horizontalLayout_3->setStretch(1, 2);
        horizontalLayout_3->setStretch(2, 1);
        horizontalLayout_3->setStretch(3, 2);
        horizontalLayout_3->setStretch(4, 1);
        horizontalLayout_3->setStretch(5, 3);

        verticalLayout_3->addLayout(horizontalLayout_3);

        verticalLayout_3->setStretch(0, 1);
        verticalLayout_3->setStretch(1, 1);

        horizontalLayout->addLayout(verticalLayout_3);

        showButton = new QPushButton(centralwidget);
        showButton->setObjectName(QStringLiteral("showButton"));
        sizePolicy.setHeightForWidth(showButton->sizePolicy().hasHeightForWidth());
        showButton->setSizePolicy(sizePolicy);

        horizontalLayout->addWidget(showButton);

        horizontalLayout->setStretch(0, 5);
        horizontalLayout->setStretch(1, 1);

        verticalLayout_2->addLayout(horizontalLayout);


        verticalLayout->addLayout(verticalLayout_2);

        widget = new ImageWidget(centralwidget);
        widget->setObjectName(QStringLiteral("widget"));

        verticalLayout->addWidget(widget);

        verticalLayout->setStretch(0, 1);
        verticalLayout->setStretch(1, 5);

        gridLayout->addLayout(verticalLayout, 0, 0, 1, 1);

        MainWindow->setCentralWidget(centralwidget);
        menubar = new QMenuBar(MainWindow);
        menubar->setObjectName(QStringLiteral("menubar"));
        menubar->setGeometry(QRect(0, 0, 1200, 32));
        menubar->setFont(font);
        menuFile = new QMenu(menubar);
        menuFile->setObjectName(QStringLiteral("menuFile"));
        menuFile->setFont(font);
        menuFormat = new QMenu(menubar);
        menuFormat->setObjectName(QStringLiteral("menuFormat"));
        menuFormat->setFont(font);
        menuYUV444 = new QMenu(menuFormat);
        menuYUV444->setObjectName(QStringLiteral("menuYUV444"));
        menuYUV422 = new QMenu(menuFormat);
        menuYUV422->setObjectName(QStringLiteral("menuYUV422"));
        menuYUV440 = new QMenu(menuFormat);
        menuYUV440->setObjectName(QStringLiteral("menuYUV440"));
        menuYUV420 = new QMenu(menuFormat);
        menuYUV420->setObjectName(QStringLiteral("menuYUV420"));
        menuYUV411 = new QMenu(menuFormat);
        menuYUV411->setObjectName(QStringLiteral("menuYUV411"));
        menuRGB = new QMenu(menuFormat);
        menuRGB->setObjectName(QStringLiteral("menuRGB"));
        menuGRAY = new QMenu(menuFormat);
        menuGRAY->setObjectName(QStringLiteral("menuGRAY"));
        menuNormal = new QMenu(menuFormat);
        menuNormal->setObjectName(QStringLiteral("menuNormal"));
        menuTrans = new QMenu(menubar);
        menuTrans->setObjectName(QStringLiteral("menuTrans"));
        menuTrans->setFont(font);
        menuHelp = new QMenu(menubar);
        menuHelp->setObjectName(QStringLiteral("menuHelp"));
        menuHelp->setFont(font);
        menuSize = new QMenu(menubar);
        menuSize->setObjectName(QStringLiteral("menuSize"));
        menuSize->setFont(font);
        menu1080P = new QMenu(menuSize);
        menu1080P->setObjectName(QStringLiteral("menu1080P"));
        menu1080P->setFont(font);
        menu720P = new QMenu(menuSize);
        menu720P->setObjectName(QStringLiteral("menu720P"));
        menu720P->setAutoFillBackground(false);
        menu720P->setInputMethodHints(Qt::ImhNone);
        menu480P = new QMenu(menuSize);
        menu480P->setObjectName(QStringLiteral("menu480P"));
        menuMode = new QMenu(menubar);
        menuMode->setObjectName(QStringLiteral("menuMode"));
        MainWindow->setMenuBar(menubar);
        statusbar = new QStatusBar(MainWindow);
        statusbar->setObjectName(QStringLiteral("statusbar"));
        MainWindow->setStatusBar(statusbar);

        menubar->addAction(menuFile->menuAction());
        menubar->addAction(menuFormat->menuAction());
        menubar->addAction(menuSize->menuAction());
        menubar->addAction(menuMode->menuAction());
        menubar->addAction(menuTrans->menuAction());
        menubar->addAction(menuHelp->menuAction());
        menuFile->addAction(actionOpen);
        menuFile->addAction(actionClose);
        menuFile->addAction(actionExit);
        menuFormat->addAction(menuNormal->menuAction());
        menuFormat->addAction(menuYUV444->menuAction());
        menuFormat->addAction(menuYUV422->menuAction());
        menuFormat->addAction(menuYUV420->menuAction());
        menuFormat->addAction(menuYUV440->menuAction());
        menuFormat->addAction(menuYUV411->menuAction());
        menuFormat->addAction(menuRGB->menuAction());
        menuFormat->addAction(menuGRAY->menuAction());
        menuYUV444->addAction(actionYUV);
        menuYUV444->addAction(actionAYUV);
        menuYUV444->addAction(action444P);
        menuYUV444->addAction(actionYV24);
        menuYUV444->addAction(actionYV32);
        menuYUV444->addAction(actionY410);
        menuYUV444->addAction(actionY416);
        menuYUV422->addAction(actionYUY2);
        menuYUV422->addAction(actionVYUY);
        menuYUV422->addAction(actionYVYU);
        menuYUV422->addAction(actionP208);
        menuYUV422->addAction(action422H);
        menuYUV422->addAction(actionY210);
        menuYUV422->addAction(actionY216);
        menuYUV422->addAction(actionYV16);
        menuYUV422->addAction(actionP010);
        menuYUV422->addAction(actionP016);
        menuYUV440->addAction(action422V);
        menuYUV420->addAction(actionNV12);
        menuYUV420->addAction(actionNV21);
        menuYUV420->addAction(actionYV12);
        menuYUV420->addAction(actionI420);
        menuYUV420->addAction(actionI010);
        menuYUV411->addAction(actionNV11);
        menuYUV411->addAction(action411P);
        menuYUV411->addAction(action411R);
        menuRGB->addAction(actionRGBA);
        menuRGB->addAction(actionBGRA);
        menuRGB->addAction(actionARGB);
        menuRGB->addAction(actionABGR);
        menuRGB->addAction(actionRGBX);
        menuRGB->addAction(actionGBRX);
        menuRGB->addAction(actionXRGB);
        menuRGB->addAction(actionRGBP);
        menuRGB->addAction(actionBGRP);
        menuRGB->addAction(actionBGR565);
        menuRGB->addAction(actionRGB565);
        menuRGB->addAction(actionARGB64);
        menuRGB->addAction(actionABGR64);
        menuRGB->addAction(actionAR30);
        menuRGB->addAction(actionAB30);
        menuGRAY->addAction(actionY800);
        menuGRAY->addAction(actionAI44);
        menuGRAY->addAction(actionY8);
        menuGRAY->addAction(actionY16);
        menuNormal->addAction(actionPNG);
        menuNormal->addAction(actionJPEG);
        menuNormal->addAction(actionBMP);
        menuTrans->addAction(actionFmtTrans);
        menuSize->addAction(menu1080P->menuAction());
        menuSize->addAction(menu720P->menuAction());
        menuSize->addAction(menu480P->menuAction());
        menuSize->addAction(actionothers);
        menu1080P->addAction(action1920x1080);
        menu720P->addAction(action1280x720);
        menu480P->addAction(action720x480);
        menuMode->addAction(actionsingle);
        menuMode->addAction(actionmuti);

        retranslateUi(MainWindow);

        QMetaObject::connectSlotsByName(MainWindow);
    } // setupUi

    void retranslateUi(QMainWindow *MainWindow)
    {
        MainWindow->setWindowTitle(QApplication::translate("MainWindow", "ImageViewer", Q_NULLPTR));
        actionOpen->setText(QApplication::translate("MainWindow", "Open", Q_NULLPTR));
        actionClose->setText(QApplication::translate("MainWindow", "Close", Q_NULLPTR));
        actionExit->setText(QApplication::translate("MainWindow", "Exit", Q_NULLPTR));
        actionYUV->setText(QApplication::translate("MainWindow", "YUV", Q_NULLPTR));
        actionAYUV->setText(QApplication::translate("MainWindow", "AYUV", Q_NULLPTR));
        action444P->setText(QApplication::translate("MainWindow", "444P", Q_NULLPTR));
        actionYV24->setText(QApplication::translate("MainWindow", "YV24", Q_NULLPTR));
        actionYV32->setText(QApplication::translate("MainWindow", "YV32", Q_NULLPTR));
        actionY410->setText(QApplication::translate("MainWindow", "Y410", Q_NULLPTR));
        actionY416->setText(QApplication::translate("MainWindow", "Y416", Q_NULLPTR));
        actionYUY2->setText(QApplication::translate("MainWindow", "YUY2(YUYV)", Q_NULLPTR));
        actionP208->setText(QApplication::translate("MainWindow", "P208", Q_NULLPTR));
        action422H->setText(QApplication::translate("MainWindow", "422H", Q_NULLPTR));
        actionY210->setText(QApplication::translate("MainWindow", "Y210", Q_NULLPTR));
        actionY216->setText(QApplication::translate("MainWindow", "Y216", Q_NULLPTR));
        actionYV16->setText(QApplication::translate("MainWindow", "YV16", Q_NULLPTR));
        actionP010->setText(QApplication::translate("MainWindow", "P010", Q_NULLPTR));
        actionP016->setText(QApplication::translate("MainWindow", "P016", Q_NULLPTR));
        actionVYUY->setText(QApplication::translate("MainWindow", "VYUY", Q_NULLPTR));
        actionYVYU->setText(QApplication::translate("MainWindow", "YVYU", Q_NULLPTR));
        actionNV12->setText(QApplication::translate("MainWindow", "NV12", Q_NULLPTR));
        actionNV21->setText(QApplication::translate("MainWindow", "NV21", Q_NULLPTR));
        actionYV12->setText(QApplication::translate("MainWindow", "YV12(IMC3)", Q_NULLPTR));
        actionI420->setText(QApplication::translate("MainWindow", "I420(IYUV)", Q_NULLPTR));
        actionI010->setText(QApplication::translate("MainWindow", "I010", Q_NULLPTR));
        action422V->setText(QApplication::translate("MainWindow", "422V", Q_NULLPTR));
        actionNV11->setText(QApplication::translate("MainWindow", "NV11", Q_NULLPTR));
        action411P->setText(QApplication::translate("MainWindow", "411P", Q_NULLPTR));
        action411R->setText(QApplication::translate("MainWindow", "411R", Q_NULLPTR));
        actionRGBA->setText(QApplication::translate("MainWindow", "RGBA", Q_NULLPTR));
        actionBGRA->setText(QApplication::translate("MainWindow", "BGRA", Q_NULLPTR));
        actionARGB->setText(QApplication::translate("MainWindow", "ARGB", Q_NULLPTR));
        actionABGR->setText(QApplication::translate("MainWindow", "ABGR", Q_NULLPTR));
        actionRGBX->setText(QApplication::translate("MainWindow", "RGBX", Q_NULLPTR));
        actionGBRX->setText(QApplication::translate("MainWindow", "BGRX", Q_NULLPTR));
        actionXRGB->setText(QApplication::translate("MainWindow", "XRGB", Q_NULLPTR));
        actionRGBP->setText(QApplication::translate("MainWindow", "RGBP", Q_NULLPTR));
        actionBGRP->setText(QApplication::translate("MainWindow", "BGRP", Q_NULLPTR));
        actionBGR565->setText(QApplication::translate("MainWindow", "BGR565", Q_NULLPTR));
        actionRGB565->setText(QApplication::translate("MainWindow", "RGB565", Q_NULLPTR));
        actionARGB64->setText(QApplication::translate("MainWindow", "ARGB64", Q_NULLPTR));
        actionABGR64->setText(QApplication::translate("MainWindow", "ABGR64", Q_NULLPTR));
        actionAR30->setText(QApplication::translate("MainWindow", "AR30", Q_NULLPTR));
        actionAB30->setText(QApplication::translate("MainWindow", "AB30", Q_NULLPTR));
        actionY800->setText(QApplication::translate("MainWindow", "Y800", Q_NULLPTR));
        actionAI44->setText(QApplication::translate("MainWindow", "AI44", Q_NULLPTR));
        actionY8->setText(QApplication::translate("MainWindow", "Y8", Q_NULLPTR));
        actionY16->setText(QApplication::translate("MainWindow", "Y16", Q_NULLPTR));
        actionPNG->setText(QApplication::translate("MainWindow", "PNG", Q_NULLPTR));
        actionJPEG->setText(QApplication::translate("MainWindow", "JPEG", Q_NULLPTR));
        actionBMP->setText(QApplication::translate("MainWindow", "BMP", Q_NULLPTR));
        actionFmtTrans->setText(QApplication::translate("MainWindow", "Format Trans", Q_NULLPTR));
        action1920x1080->setText(QApplication::translate("MainWindow", "1920x1080", Q_NULLPTR));
        action1280x720->setText(QApplication::translate("MainWindow", "1280x720", Q_NULLPTR));
        action720x480->setText(QApplication::translate("MainWindow", "720x480", Q_NULLPTR));
        actionsingle->setText(QApplication::translate("MainWindow", "single-image", Q_NULLPTR));
        actionmuti->setText(QApplication::translate("MainWindow", "muti-image", Q_NULLPTR));
        actionothers->setText(QApplication::translate("MainWindow", "others", Q_NULLPTR));
        labelPath->setText(QApplication::translate("MainWindow", "FilePath", Q_NULLPTR));
        labelWidth->setText(QApplication::translate("MainWindow", "Width", Q_NULLPTR));
        lineEditWidth->setText(QApplication::translate("MainWindow", "720", Q_NULLPTR));
        labelHeight->setText(QApplication::translate("MainWindow", "Height", Q_NULLPTR));
        lineEditHeight->setText(QApplication::translate("MainWindow", "480", Q_NULLPTR));
        labelFormat->setText(QApplication::translate("MainWindow", "Format", Q_NULLPTR));
        lineEditFomat->setText(QApplication::translate("MainWindow", "NV12", Q_NULLPTR));
        showButton->setText(QApplication::translate("MainWindow", "Show", Q_NULLPTR));
        menuFile->setTitle(QApplication::translate("MainWindow", "\346\226\207\344\273\266", Q_NULLPTR));
        menuFormat->setTitle(QApplication::translate("MainWindow", "\346\240\274\345\274\217", Q_NULLPTR));
        menuYUV444->setTitle(QApplication::translate("MainWindow", "YUV444 Series", Q_NULLPTR));
        menuYUV422->setTitle(QApplication::translate("MainWindow", "YUV422 Series", Q_NULLPTR));
        menuYUV440->setTitle(QApplication::translate("MainWindow", "YUV440 Series", Q_NULLPTR));
        menuYUV420->setTitle(QApplication::translate("MainWindow", "YUV420 Series", Q_NULLPTR));
        menuYUV411->setTitle(QApplication::translate("MainWindow", "YUV411 Series", Q_NULLPTR));
        menuRGB->setTitle(QApplication::translate("MainWindow", "RGB Series", Q_NULLPTR));
        menuGRAY->setTitle(QApplication::translate("MainWindow", "GRAY Series", Q_NULLPTR));
        menuNormal->setTitle(QApplication::translate("MainWindow", "Normal Format", Q_NULLPTR));
        menuTrans->setTitle(QApplication::translate("MainWindow", "\350\275\254\346\215\242", Q_NULLPTR));
        menuHelp->setTitle(QApplication::translate("MainWindow", "\345\270\256\345\212\251", Q_NULLPTR));
        menuSize->setTitle(QApplication::translate("MainWindow", "\345\260\272\345\257\270", Q_NULLPTR));
        menu1080P->setTitle(QApplication::translate("MainWindow", "1080P", Q_NULLPTR));
        menu720P->setTitle(QApplication::translate("MainWindow", "720P", Q_NULLPTR));
        menu480P->setTitle(QApplication::translate("MainWindow", "480P", Q_NULLPTR));
        menuMode->setTitle(QApplication::translate("MainWindow", "\346\250\241\345\274\217", Q_NULLPTR));
    } // retranslateUi

};

namespace Ui {
    class MainWindow: public Ui_MainWindow {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_MAINWINDOW_H
