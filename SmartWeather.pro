QT       += core gui widgets charts sql network

TARGET   = SmartWeather
TEMPLATE = app

CONFIG   += c++17

# Folder structure according to ESPRIT guidelines
INCLUDEPATH += Headers

# Source files
SOURCES += \
    Sources/accueilpage.cpp \
    Sources/connection.cpp \
    Sources/emploipage.cpp \
    Sources/equipment.cpp \
    Sources/fournisseur.cpp \
    Sources/intervention.cpp \
    Sources/main.cpp \
    Sources/mainwindow.cpp \
    Sources/zone.cpp \

# Header files
HEADERS += \
    Headers/accueilpage.h \
    Headers/connection.h \
    Headers/emploipage.h \
    Headers/mailconfig.h \
    Headers/equipment.h \
    Headers/fournisseur.h \
    Headers/intervention.h \
    Headers/inputfilters.h \
    Headers/mainwindow.h \
    Headers/theme.h \
    Headers/uihelpers.h \
    Headers/zone.h \

# UI files
FORMS += \
    Forms/interventiondialog.ui \
    Forms/mainwindow.ui

# Resources
RESOURCES += resources/resources.qrc
