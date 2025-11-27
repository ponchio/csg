QT       += core gui concurrent qml

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

INCLUDEPATH += /usr/include/eigen3

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    scadconversionservice.cpp \
    scene.cpp \
    renderer.cpp \
    spanrenderer.cpp \
    sdfrenderer.cpp \
    geargeneratordialog.cpp \
    gear.cpp \
    randomgeardialog.cpp \
    csgparser.cpp \
    turntable.cpp

HEADERS += \
    mainwindow.h \
    ray.h \
    scadconversionservice.h \
    scene.h \
    camera.h \
    renderer.h \
    spanrenderer.h \
    sdfrenderer.h \
    geargeneratordialog.h \
    gear.h \
    randomgeardialog.h \
    csgparser.h \
    turntable.h

FORMS +=

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
