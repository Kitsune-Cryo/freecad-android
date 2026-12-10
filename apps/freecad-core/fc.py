# Runs inside the Android app: the real FreeCAD 26.3 (no GUI), driven from Python.
# Builds the level-1 tutorial plate the PartDesign way, saves an .FCStd, and shows the result.
#
# On the device, "import FreeCAD" removes names from __main__ (part, time, ...) and takes over
# sys.stdout/stderr. So import it first, keep what we need on the sys module, and only then
# define everything else.
import os, sys, time
sys.path.append(os.path.join(os.environ["HOME"], "freecad", "lib"))  # HOME: app storage, set by main.cpp
sys._android = (sys.stdout, time.time())
try:
    import FreeCAD
    _err = None
except BaseException:
    import traceback
    _err = traceback.format_exc()
import os, sys, time, traceback
import part as _viewer
sys.stdout = sys.stderr = sys._android[0]
_t0 = sys._android[1]


def say(*a, _log=_viewer.log):
    _log(" ".join(str(x) for x in a))


if _err:
    for _line in _err.splitlines():
        say("! " + _line)
    raise RuntimeError("import FreeCAD failed")
say("import FreeCAD OK in", round(time.time() - _t0, 2), "s")
base = os.environ["HOME"]


def main(say=say, _viewer=_viewer, os=os, time=time, base=base, t0=_t0):
    import FreeCAD as App
    say("FreeCAD", ".".join(App.Version()[:3]), "· home", App.getHomePath())
    import Part, Sketcher
    import PartDesign
    say("modules imported in", round(time.time() - t0, 2), "s")

    # Diagnostics: do C++ exceptions reach Python correctly across FreeCAD's libraries?
    probes = [
        ("OCCT error, line through one point", lambda: Part.makeLine((0, 0, 0), (0, 0, 0))),
        ("OCCT error, face from open wire", lambda: Part.Face(Part.Wire([Part.makeLine((0, 0, 0), (1, 0, 0))]))),
        ("FreeCAD error, Quantity('1 zorglub')", lambda: App.Units.Quantity("1 zorglub")),
    ]
    for label, fn in probes:
        try:
            fn()
            say("probe", label, "-> no error")
        except Exception as e:
            say("probe", label, "->", type(e).__name__ + ":", str(e)[:120])

    doc = App.newDocument("Plaque")
    body = doc.addObject("PartDesign::Body", "Body")
    xy = [f for f in body.Origin.OriginFeatures if f.Role == "XY_Plane"][0]

    sk = body.newObject("Sketcher::SketchObject", "Sketch")
    # Attaching to the XY plane failed on Android with "Unknown C++ exception": try it, but an
    # unattached sketch already lies on XY, so go on without the attachment if it fails.
    try:
        sk.MapMode = "FlatFace"
        sk.AttachmentSupport = [(xy, "")]
        doc.recompute()
        say("attachment OK:", sk.AttachmentSupport[0][0].Name, sk.MapMode)
    except Exception as e:
        say("attachment failed:", type(e).__name__ + ":", str(e)[:120], "-> sketch left on XY")
        sk.MapMode = "Deactivated"
        sk.AttachmentSupport = []
    V = App.Vector
    C = Sketcher.Constraint
    pts = [V(-40, -20, 0), V(40, -20, 0), V(40, 20, 0), V(-40, 20, 0)]
    lines = [sk.addGeometry(Part.LineSegment(pts[i], pts[(i + 1) % 4])) for i in range(4)]
    for i in range(4):
        sk.addConstraint(C("Coincident", lines[i], 2, lines[(i + 1) % 4], 1))
    sk.addConstraint(C("Horizontal", lines[0])); sk.addConstraint(C("Horizontal", lines[2]))
    sk.addConstraint(C("Vertical", lines[1])); sk.addConstraint(C("Vertical", lines[3]))
    sk.addConstraint(C("Symmetric", lines[0], 1, lines[2], 1, -1, 1))
    sk.addConstraint(C("DistanceX", lines[0], 1, lines[0], 2, 80))
    sk.addConstraint(C("DistanceY", lines[1], 1, lines[1], 2, 40))
    c1 = sk.addGeometry(Part.Circle(V(-30, 0, 0), V(0, 0, 1), 3.25))
    c2 = sk.addGeometry(Part.Circle(V(30, 0, 0), V(0, 0, 1), 3.25))
    sk.addConstraint(C("Equal", c1, c2))
    sk.addConstraint(C("Diameter", c1, 6.5))
    sk.addConstraint(C("Symmetric", c1, 3, c2, 3, -1, 1))
    sk.addConstraint(C("PointOnObject", c1, 3, -1))
    sk.addConstraint(C("DistanceX", c1, 3, c2, 3, 60))

    pad = body.newObject("PartDesign::Pad", "Pad")
    pad.Profile = sk
    pad.Length = 5
    doc.recompute()
    say("sketch fully constrained:", sk.FullyConstrained, "· pad valid:", pad.Shape.isValid())

    edges = [f"Edge{i + 1}" for i, e in enumerate(pad.Shape.Edges)
             if abs(e.BoundBox.ZLength - 5) < 1e-6 and e.BoundBox.XLength < 1e-6 and abs(abs(e.BoundBox.XMin) - 40) < 1e-6]
    fil = body.newObject("PartDesign::Fillet", "Fillet")
    fil.Base = (pad, edges)
    fil.Radius = 5
    doc.recompute()

    shape = body.Shape
    say("volume", round(shape.Volume, 1), "mm3 ·", len(shape.Faces), "faces · valid", shape.isValid())
    path = os.path.join(base, "plaque.FCStd")
    doc.saveAs(path)
    say("saved", path, os.path.getsize(path), "bytes")

    _viewer.show_brep(shape.exportBrepToString(), (0.12, 0.43, 0.70))
    say("built and shown in", round(time.time() - t0, 2), "s")


def run(_log=_viewer.log, _fmt=traceback.format_exc):
    try:
        main()
    except BaseException:
        for line in _fmt().splitlines():
            _log("! " + line)
        return False
    return True


if not run():
    raise RuntimeError("fc.py stopped") from None  # not SystemExit: that would close the app
