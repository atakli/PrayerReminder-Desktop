# Linux derlemesi: kütüphaneler ayrı derlenmez, kaynaklar doğrudan eklenir.
# mkdir build && cd build && qmake6 ../linux.pro && make -j4
TARGET = prayerReminder
QT += core gui widgets network
CONFIG += release
CONFIG -= debug
QMAKE_CXXFLAGS += -std=c++2a
DEFINES += QAPPLICATION_CLASS=QApplication
INCLUDEPATH += . updatecontroller
HEADERS = window.h calcTimes.h prayertimesparser.h \
    singleapplication.h singleapplication_p.h \
    updatecontroller/updatecontroller.h updatecontroller/httpmanager.h
SOURCES = main.cpp calcTimes.cpp prayertimesparser.cpp window.cpp \
    singleapplication.cpp singleapplication_p.cpp \
    updatecontroller/updatecontroller.cpp updatecontroller/httpmanager.cpp
FORMS = sehirSecwindow.ui
RESOURCES = infoIcon.qrc
