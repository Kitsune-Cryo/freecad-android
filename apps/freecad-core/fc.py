# Runs inside the Android app: the real FreeCAD 26.3 (no GUI), driven from Python.
# Builds the level-1 tutorial plate the PartDesign way, saves an .FCStd, and shows the result.
import os, sys, time, traceback
# On the device, importing FreeCAD removed the name "part" from __main__ and took over
# sys.stdout/stderr. So bind the viewer's functions as default arguments and
# put our output streams back after the import.
import part as _viewer
_out = sys.stdout


def say(*a, _log=_viewer.log):
    _log(" ".join(str(x) for x in a))

base = os.environ["HOME"]  # app storage, set by main.cpp
sys.path.append(os.path.join(base, "freecad", "lib"))



def main(say=say, _viewer=_viewer, _out=_out, _g=globals()):
    t0 = time.time()
    before = set(_g)
    import FreeCAD as App
    sys.stdout = sys.stderr = _out
    gone = sorted(before - set(_g))
    if gone:
        say("note: import FreeCAD removed", gone, "from __main__")
    say("FreeCAD", ".".join(App.Version()[:3]), "· home", App.getHomePath())
    import Part, Sketcher
    import PartDesign
    say("modules imported in", round(time.time() - t0, 2), "s")

    doc = App.newDocument("Plaque")
    body = doc.addObject("PartDesign::Body", "Body")
    xy = [f for f in body.Origin.OriginFeatures if f.Role == "XY_Plane"][0]

    sk = body.newObject("Sketcher::SketchObject", "Sketch")
    sk.AttachmentSupport = [(xy, "")]
    sk.MapMode = "FlatFace"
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
