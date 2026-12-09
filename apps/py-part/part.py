# This script runs inside the Android app, in embedded CPython.
# "part" is a small C++ module of the app that calls OpenCASCADE, like FreeCAD's Part module.
import part

# A plate like level 1 of the tutorial, but longer and with three holes,
# so it is obvious that this one comes from Python.
plate = part.box(100, 40, 5).fillet_vertical(5)
for x in (-35, 0, 35):
    plate = plate.cut_cylinder(x, 0, 3.25)

print("plate volume:", round(plate.volume(), 1), "mm3")
part.show(plate, (0.12, 0.43, 0.70))
