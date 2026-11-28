# SPDX-License-Identifier: MIT
TARGET = tst_browse
QT += testlib
QT -= gui
CONFIG += testcase console
CONFIG -= app_bundle
include(../../bluos/bluos.pri)
INCLUDEPATH += ../client ../../src
HEADERS += ../client/fakeplayer.h ../../src/qmlbrowsemodel.h
SOURCES += tst_browse.cpp ../../src/qmlbrowsemodel.cpp
