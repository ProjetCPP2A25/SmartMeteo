QT += core gui widgets sql printsupport
QT += serialport

CONFIG += c++17

TEMPLATE = app
TARGET = SmartSupply

SOURCES += \
    arduino.cpp \
    connection.cpp \
    crudfournisseurs.cpp \
    supplier.cpp \
    main.cpp \
    metiersfournisseurs.cpp \
    planificationlivraisons.cpp

HEADERS += \
    arduino.h \
    crudfournisseurs.h \
     supplier.h \
    metiersfournisseurs.h \
    connection.h \
    logo.h \
    planificationlivraisons.h

RESOURCES +=