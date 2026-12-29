QT       += core gui widgets charts sql serialport

TARGET   = SmartWeather
TEMPLATE = app

CONFIG   += c++17

gcc: QMAKE_CXXFLAGS += -finput-charset=UTF-8
msvc: QMAKE_CXXFLAGS += /utf-8

# Folder structure according to ESPRIT guidelines
INCLUDEPATH += Headers

# Source files
SOURCES += \
    Sources/fournisseur.cpp \
    Sources/connection.cpp \
    Sources/main.cpp \
    Sources/zone.cpp \
    Sources/mainwindow.cpp \
    Sources/accueilpage.cpp \
    Sources/zonespage.cpp \
    Sources/zonesmodule.cpp \
    Sources/zoneservice.cpp \
    Sources/zonerepository.cpp \
    Sources/zonedialog.cpp \
    Sources/zonedetailsdialog.cpp \
    Sources/interventionservice.cpp \
    Sources/interventionwidget.cpp \
    Sources/interventiondialog.cpp \
    Sources/statschartwidget.cpp \
    Sources/arduinobridge.cpp \
    Sources/arduinodialog.cpp \
    Sources/emploipage.cpp \
    Sources/equipmentpage.cpp \
    Sources/equipmentdialog.cpp \
    Sources/equipmentservice.cpp \
    Sources/equipment.cpp \
    Sources/equipmentrepository.cpp \
    Sources/database.cpp \
    Sources/mapwidget.cpp \
    Sources/coveragepage.cpp

# Header files
HEADERS += \
    Headers/fournisseur.h \
    Headers/connection.h \
    Headers/mainwindow.h \
    Headers/accueilpage.h \
    Headers/zonespage.h \
    Headers/zonesmodule.h \
    Headers/zoneservice.h \
    Headers/zonerepository.h \
    Headers/zonedialog.h \
    Headers/zonedetailsdialog.h \
    Headers/interventionservice.h \
    Headers/interventionwidget.h \
    Headers/interventiondialog.h \
    Headers/interventiontheme.h \
    Headers/statschartwidget.h \
    Headers/arduinobridge.h \
    Headers/arduinodialog.h \
    Headers/emploipage.h \
    Headers/equipmentpage.h \
    Headers/equipmentdialog.h \
    Headers/equipmentservice.h \
    Headers/equipmentrepository.h \
    Headers/database.h \
    Headers/mapwidget.h \
    Headers/coveragepage.h \
    Headers/intervention.h \
    Headers/equipment.h \
    Headers/theme.h \
    Headers/uihelpers.h \
    Headers/zone.h

# UI files
FORMS += \
    Forms/mainwindow.ui \
    Forms/interventiondialog.ui

# Resources
RESOURCES += resources/resources.qrc
