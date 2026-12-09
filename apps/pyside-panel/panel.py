# A FreeCAD-style task panel, written in Python with PySide6, running on Android.
# Every change rebuilds the OpenCASCADE part and refreshes the Coin3D view.
import part
import shiboken6
from PySide6 import QtCore, QtGui, QtWidgets

# Find the panel through Qt itself. shiboken6.wrapInstance(address) cannot take Android's tagged
# heap pointers (top byte 0xB4): the value overflows both the signed and unsigned conversion.
app = QtWidgets.QApplication.instance()
panel = next(w for w in app.allWidgets() if w.objectName() == "panel")
print("PySide6", QtCore.qVersion(), "shiboken6", shiboken6.__version__)

pal = panel.palette()
pal.setColor(QtGui.QPalette.Window, QtGui.QColor("#0d2240"))
pal.setColor(QtGui.QPalette.WindowText, QtGui.QColor("#eaf5fb"))
panel.setPalette(pal)

outer = QtWidgets.QVBoxLayout(panel)
outer.setContentsMargins(24, 24, 24, 24)
outer.setSpacing(14)

title = QtWidgets.QLabel("Plaque paramétrique")
f = title.font(); f.setPointSize(f.pointSize() + 6); f.setBold(True); title.setFont(f)
outer.addWidget(title)
note = QtWidgets.QLabel("Panneau écrit en Python (PySide6), géométrie OpenCASCADE, vue Coin3D.")
note.setWordWrap(True)
outer.addWidget(note)

form = QtWidgets.QFormLayout()
form.setLabelAlignment(QtCore.Qt.AlignLeft)
outer.addLayout(form)

def spin(lo, hi, val, step=1.0, suffix=" mm", decimals=1):
    s = QtWidgets.QDoubleSpinBox()
    s.setRange(lo, hi); s.setValue(val); s.setSingleStep(step)
    s.setDecimals(decimals); s.setSuffix(suffix)
    s.setMinimumHeight(56)
    return s

length = spin(40, 120, 100, 5)
width = spin(20, 60, 40, 2)
thick = spin(2, 15, 5, 0.5)
radius = spin(0, 15, 5, 0.5)
holes = QtWidgets.QSpinBox(); holes.setRange(0, 6); holes.setValue(3); holes.setMinimumHeight(56)
diam = spin(3, 12, 6.5, 0.5)

for label, w in (("Longueur", length), ("Largeur", width), ("Épaisseur", thick),
                 ("Rayon des angles", radius), ("Nombre de trous", holes), ("Diamètre des trous", diam)):
    form.addRow(label, w)

volume = QtWidgets.QLabel()
f = volume.font(); f.setPointSize(f.pointSize() + 4); f.setBold(True); volume.setFont(f)
outer.addWidget(volume)
status = QtWidgets.QLabel()
status.setWordWrap(True)
outer.addWidget(status)
outer.addStretch(1)

def rebuild(*_):
    L, W, T, R, n, D = length.value(), width.value(), thick.value(), radius.value(), holes.value(), diam.value()
    try:
        if R >= W / 2:
            raise ValueError("le rayon doit rester inférieur à la moitié de la largeur")
        p = part.box(L, W, T)
        if R > 0:
            p = p.fillet_vertical(R)
        if n:
            margin = max(R, D) + 5
            span = L - 2 * margin
            xs = [0.0] if n == 1 else [-span / 2 + i * span / (n - 1) for i in range(n)]
            for x in xs:
                p = p.cut_cylinder(x, 0, D / 2)
        part.clear()
        part.show(p, (0.12, 0.43, 0.70))
        volume.setText(f"Volume : {p.volume():,.0f} mm³".replace(",", " "))
        status.setText("")
    except Exception as e:
        status.setText(f"⚠ {e}")

for w in (length, width, thick, radius, holes, diam):
    w.valueChanged.connect(rebuild)
rebuild()
