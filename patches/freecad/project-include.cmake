# Injected into FreeCAD's configure with CMAKE_PROJECT_INCLUDE.
# FreeCAD 26.3 only looks for Qt LinguistTools when BUILD_GUI is ON, but src/App still calls
# qt_add_translation(), so a build without GUI fails. Load it up front.
find_package(Qt6 REQUIRED COMPONENTS Core LinguistTools)
