# A FreeCAD-style task panel, written in Python with PySide6, running on Android.
# Every change rebuilds the OpenCASCADE part and refreshes the Coin3D view.
# Sliders instead of spin boxes: on a touch screen they are far easier to use.
import part
import shiboken6
from PySide6 import QtCore, QtGui, QtWidgets

# Find the panel through Qt itself. shiboken6.wrapInstance(address) cannot take Android's tagged
# heap pointers (top byte 0xB4): the value overflows both the signed and unsigned conversion.
app = QtWidgets.QApplication.instance()
panel = next(w for w in app.allWidgets() if w.objectName() == "panel")
print("PySide6", QtCore.qVersion(), "shiboken6", shiboken6.__version__)


def scaled_font(widget, factor, bold=False):
    # Android fonts are often sized in pixels (pointSize() == -1), so scale whichever is set.
    f = widget.font()
    if f.pointSizeF() > 0:
        f.setPointSizeF(f.pointSizeF() * factor)
    elif f.pixelSize() > 0:
        f.setPixelSize(round(f.pixelSize() * factor))
    f.setBold(bold)
    widget.setFont(f)


panel.setStyleSheet("""
    QWidget#panel { background: #0d2240; }
    QLabel { color: #eaf5fb; }
    QLabel[role="value"] { color: #ffffff; font-weight: bold; }
    QLabel[role="error"] { color: #ffb3b9; }
    QSlider { min-height: 60px; }
    QSlider::groove:horizontal { height: 10px; background: #24405e; border-radius: 5px; }
    QSlider::sub-page:horizontal { background: #7cc4ec; border-radius: 5px; }
    QSlider::handle:horizontal { background: #e63946; width: 44px; margin: -17px 0; border-radius: 22px; }
""")

outer = QtWidgets.QVBoxLayout(panel)
outer.setContentsMargins(20, 14, 20, 14)
outer.setSpacing(4)

title = QtWidgets.QLabel("Plaque paramétrique")
scaled_font(title, 1.3, bold=True)
outer.addWidget(title)
note = QtWidgets.QLabel("Panneau en Python (PySide6) · géométrie OpenCASCADE · vue Coin3D")
note.setWordWrap(True)
scaled_font(note, 0.85)
outer.addWidget(note)
outer.addSpacing(6)

params = {}


grid = QtWidgets.QGridLayout()
grid.setHorizontalSpacing(18)
grid.setVerticalSpacing(2)
grid.setColumnStretch(1, 1)
outer.addLayout(grid)


def add_param(key, label, lo, hi, value, step, unit="mm", decimals=1):
    """One row: name and live value on the left, slider on the right. Values are stored in 'step' units."""
    r = grid.rowCount()
    name = QtWidgets.QLabel(label)
    val = QtWidgets.QLabel()
    val.setProperty("role", "value")
    texts = QtWidgets.QVBoxLayout()
    texts.setSpacing(0)
    texts.addWidget(name)
    texts.addWidget(val)
    grid.addLayout(texts, r, 0)
    s = QtWidgets.QSlider(QtCore.Qt.Horizontal)
    s.setRange(round(lo / step), round(hi / step))
    s.setValue(round(value / step))
    s.setPageStep(max(1, round((hi - lo) / step / 10)))
    s.setMinimumWidth(140)
    grid.addWidget(s, r, 1)

    def current():
        return s.value() * step

    def show():
        v = current()
        txt = f"{v:.{decimals}f}".replace(".", ",")
        val.setText(f"{txt} {unit}".strip())

    params[key] = current
    s.valueChanged.connect(lambda *_: (show(), rebuild()))
    show()


volume = QtWidgets.QLabel()
status = QtWidgets.QLabel()
status.setProperty("role", "error")
status.setWordWrap(True)


def rebuild():
    if len(params) < 6:
        return  # still building the panel
    L, W, T, R, n, D = (params[k]() for k in ("L", "W", "T", "R", "n", "D"))
    n = int(round(n))
    try:
        if R >= W / 2:
            raise ValueError("le rayon doit rester inférieur à la moitié de la largeur")
        p = part.box(L, W, T)
        if R > 0:
            p = p.fillet_vertical(R)
        if n:
            margin = max(R, D) + 5
            span = L - 2 * margin
            if n > 1 and span <= 0:
                raise ValueError("trop de trous pour cette longueur")
            xs = [0.0] if n == 1 else [-span / 2 + i * span / (n - 1) for i in range(n)]
            for x in xs:
                p = p.cut_cylinder(x, 0, D / 2)
        part.clear()
        part.show(p, (0.12, 0.43, 0.70))
        volume.setText(f"Volume : {p.volume():,.0f} mm³".replace(",", " "))
        status.setText("")
    except Exception as e:
        status.setText(f"⚠ {e}")


add_param("L", "Longueur", 40, 120, 100, 1, decimals=0)
add_param("W", "Largeur", 20, 60, 40, 1, decimals=0)
add_param("T", "Épaisseur", 2, 15, 5, 0.5)
add_param("R", "Rayon des angles", 0, 15, 5, 0.5)
add_param("n", "Nombre de trous", 0, 6, 3, 1, unit="", decimals=0)
add_param("D", "Diamètre des trous", 3, 12, 6.5, 0.5)

outer.addSpacing(6)
scaled_font(volume, 1.2, bold=True)
outer.addWidget(volume)
outer.addWidget(status)
outer.addStretch(1)
rebuild()
