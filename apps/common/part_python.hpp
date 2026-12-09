// Shared by the Python test apps: OCCT -> Coin3D meshing, the small "part" Python module
// (a stand-in for FreeCAD's Part module) and the embedded CPython bootstrap.
#pragma once
#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <QStandardPaths>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDebug>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepFilletAPI_MakeFillet.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepGProp.hxx>
#include <BRep_Tool.hxx>
#include <GCPnts_TangentialDeflection.hxx>
#include <GProp_GProps.hxx>
#include <Poly_Triangulation.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <gp_Ax2.hxx>
#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <sstream>

#include <Inventor/SoDB.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoMaterial.h>
#include <Inventor/nodes/SoTransform.h>
#include <Inventor/nodes/SoCoordinate3.h>
#include <Inventor/nodes/SoIndexedFaceSet.h>
#include <Inventor/nodes/SoLineSet.h>
#include <Inventor/nodes/SoShapeHints.h>
#include <Inventor/nodes/SoPolygonOffset.h>
#include <Inventor/nodes/SoDrawStyle.h>
#include <Inventor/nodes/SoLightModel.h>

#include <cmath>
#include <string>
#include <vector>

// ======================= OCCT -> Coin3D =======================
static SoSeparator *shapeNode(const TopoDS_Shape &shape, SbColor color) {
    BRepMesh_IncrementalMesh mesher(shape, 0.02, false, 0.2, true);
    std::vector<SbVec3f> pts;
    std::vector<int32_t> idx;
    for (TopExp_Explorer ex(shape, TopAbs_FACE); ex.More(); ex.Next()) {
        const TopoDS_Face &face = TopoDS::Face(ex.Current());
        TopLoc_Location loc;
        Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);
        if (tri.IsNull()) continue;
        const gp_Trsf tr = loc.Transformation();
        const int base = int(pts.size());
        for (int i = 1; i <= tri->NbNodes(); ++i) {
            gp_Pnt p = tri->Node(i).Transformed(tr);
            pts.emplace_back(float(p.X()), float(p.Y()), float(p.Z()));
        }
        const bool rev = face.Orientation() == TopAbs_REVERSED;
        for (int t = 1; t <= tri->NbTriangles(); ++t) {
            int a, b, c;
            tri->Triangle(t).Get(a, b, c);
            if (rev) std::swap(b, c);
            idx.insert(idx.end(), {base + a - 1, base + b - 1, base + c - 1, SO_END_FACE_INDEX});
        }
    }
    auto *sep = new SoSeparator;
    auto *hints = new SoShapeHints;
    hints->vertexOrdering = SoShapeHints::COUNTERCLOCKWISE;
    hints->creaseAngle = 0.5f;
    sep->addChild(hints);
    sep->addChild(new SoPolygonOffset);
    auto *mat = new SoMaterial;
    mat->diffuseColor.setValue(color);
    mat->specularColor.setValue(0.35f, 0.35f, 0.35f);
    mat->shininess = 0.3f;
    sep->addChild(mat);
    auto *coords = new SoCoordinate3;
    coords->point.setValues(0, int(pts.size()), pts.data());
    sep->addChild(coords);
    auto *faces = new SoIndexedFaceSet;
    faces->coordIndex.setValues(0, int(idx.size()), idx.data());
    sep->addChild(faces);

    // edges
    std::vector<SbVec3f> ep;
    std::vector<int32_t> counts;
    TopTools_IndexedMapOfShape edges;
    TopExp::MapShapes(shape, TopAbs_EDGE, edges);
    for (int i = 1; i <= edges.Extent(); ++i) {
        BRepAdaptor_Curve c(TopoDS::Edge(edges(i)));
        GCPnts_TangentialDeflection d(c, 0.1, 0.02);
        if (d.NbPoints() < 2) continue;
        for (int k = 1; k <= d.NbPoints(); ++k) {
            gp_Pnt p = d.Value(k);
            ep.emplace_back(float(p.X()), float(p.Y()), float(p.Z()));
        }
        counts.push_back(d.NbPoints());
    }
    auto *esep = new SoSeparator;
    auto *lm = new SoLightModel;
    lm->model = SoLightModel::BASE_COLOR;
    esep->addChild(lm);
    auto *ds = new SoDrawStyle;
    ds->lineWidth = 2.f;
    esep->addChild(ds);
    auto *emat = new SoMaterial;
    emat->diffuseColor.setValue(0.05f, 0.13f, 0.25f);
    esep->addChild(emat);
    auto *ec = new SoCoordinate3;
    ec->point.setValues(0, int(ep.size()), ep.data());
    esep->addChild(ec);
    auto *ls = new SoLineSet;
    ls->numVertices.setValues(0, int(counts.size()), counts.data());
    esep->addChild(ls);
    sep->addChild(esep);
    return sep;
}

// ======================= the "part" Python module =======================
static SoSeparator *g_scene = nullptr;  // shapes passed to part.show()
static void *g_panel = nullptr;         // QWidget the Python script may fill (part.panel_address())

struct ShapeObject {
    PyObject_HEAD
    TopoDS_Shape *shape;
};
static PyTypeObject ShapeType = {PyVarObject_HEAD_INIT(nullptr, 0)};

static PyObject *wrap(const TopoDS_Shape &s) {
    auto *o = PyObject_New(ShapeObject, &ShapeType);
    if (o) o->shape = new TopoDS_Shape(s);
    return reinterpret_cast<PyObject *>(o);
}
static void shape_dealloc(PyObject *self) {
    delete reinterpret_cast<ShapeObject *>(self)->shape;
    PyObject_Free(self);
}

// Every OCCT call is guarded: a geometry failure becomes a Python exception, not a crash.
#define OCC_TRY try {
#define OCC_CATCH } catch (Standard_Failure &e) { PyErr_SetString(PyExc_RuntimeError, e.GetMessageString()); return nullptr; } \
                    catch (...) { PyErr_SetString(PyExc_RuntimeError, "OpenCASCADE error"); return nullptr; }

static PyObject *shape_fillet_vertical(PyObject *self, PyObject *args) {
    double r;
    if (!PyArg_ParseTuple(args, "d", &r)) return nullptr;
    OCC_TRY
    const TopoDS_Shape &s = *reinterpret_cast<ShapeObject *>(self)->shape;
    BRepFilletAPI_MakeFillet mk(s);
    TopTools_IndexedMapOfShape edges;
    TopExp::MapShapes(s, TopAbs_EDGE, edges);
    for (int i = 1; i <= edges.Extent(); ++i) {
        const TopoDS_Edge &e = TopoDS::Edge(edges(i));
        gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(e)), b = BRep_Tool::Pnt(TopExp::LastVertex(e));
        if (std::abs(a.X() - b.X()) < 1e-6 && std::abs(a.Y() - b.Y()) < 1e-6) mk.Add(r, e);
    }
    return wrap(mk.Shape());
    OCC_CATCH
}
static PyObject *shape_cut_cylinder(PyObject *self, PyObject *args) {
    double x, y, r;
    if (!PyArg_ParseTuple(args, "ddd", &x, &y, &r)) return nullptr;
    OCC_TRY
    const TopoDS_Shape &s = *reinterpret_cast<ShapeObject *>(self)->shape;
    TopoDS_Shape cyl = BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x, y, -1000), gp::DZ()), r, 2000).Shape();
    return wrap(BRepAlgoAPI_Cut(s, cyl).Shape());
    OCC_CATCH
}
static PyObject *shape_volume(PyObject *self, PyObject *) {
    OCC_TRY
    GProp_GProps p;
    BRepGProp::VolumeProperties(*reinterpret_cast<ShapeObject *>(self)->shape, p);
    return PyFloat_FromDouble(p.Mass());
    OCC_CATCH
}
static PyMethodDef shape_methods[] = {
    {"fillet_vertical", shape_fillet_vertical, METH_VARARGS, "Round every vertical edge with radius r."},
    {"cut_cylinder", shape_cut_cylinder, METH_VARARGS, "Drill a through hole of radius r at (x, y)."},
    {"volume", shape_volume, METH_NOARGS, "Volume in mm3."},
    {nullptr, nullptr, 0, nullptr}};

static PyObject *part_box(PyObject *, PyObject *args) {
    double l, w, h;
    if (!PyArg_ParseTuple(args, "ddd", &l, &w, &h)) return nullptr;
    OCC_TRY
    return wrap(BRepPrimAPI_MakeBox(gp_Pnt(-l / 2, -w / 2, 0), l, w, h).Shape());
    OCC_CATCH
}
static PyObject *part_show(PyObject *, PyObject *args) {
    PyObject *o;
    float r = 0.6f, g = 0.64f, b = 0.68f;
    if (!PyArg_ParseTuple(args, "O!|(fff)", &ShapeType, &o, &r, &g, &b)) return nullptr;
    OCC_TRY
    g_scene->addChild(shapeNode(*reinterpret_cast<ShapeObject *>(o)->shape, SbColor(r, g, b)));
    Py_RETURN_NONE;
    OCC_CATCH
}
// show_brep(text, (r, g, b)): display any shape exported with Part.Shape.exportBrepToString(),
// which is how a real FreeCAD document hands its geometry to this viewer.
static PyObject *part_show_brep(PyObject *, PyObject *args) {
    const char *text;
    float r = 0.6f, g = 0.64f, b = 0.68f;
    if (!PyArg_ParseTuple(args, "s|(fff)", &text, &r, &g, &b)) return nullptr;
    OCC_TRY
    std::istringstream in(text);
    TopoDS_Shape shape;
    BRep_Builder builder;
    BRepTools::Read(shape, in, builder);
    if (shape.IsNull()) { PyErr_SetString(PyExc_ValueError, "empty or invalid BREP"); return nullptr; }
    g_scene->addChild(shapeNode(shape, SbColor(r, g, b)));
    Py_RETURN_NONE;
    OCC_CATCH
}
static PyObject *part_clear(PyObject *, PyObject *) {
    g_scene->removeAllChildren();
    Py_RETURN_NONE;
}
static PyObject *part_panel_address(PyObject *, PyObject *) {
    // Android tags heap pointers in the top byte (0xB4…), so the unsigned value overflows
    // shiboken6.wrapInstance. The signed value has the same 64 bits.
    return PyLong_FromLongLong(static_cast<long long>(reinterpret_cast<intptr_t>(g_panel)));
}
static PyObject *part_log(PyObject *, PyObject *args) {
    const char *s;
    if (!PyArg_ParseTuple(args, "s", &s)) return nullptr;
    QString line = QString::fromUtf8(s).trimmed();
    if (!line.isEmpty()) qInfo().noquote() << "py-part:" << line;
    Py_RETURN_NONE;
}
static PyMethodDef part_methods[] = {
    {"box", part_box, METH_VARARGS, "box(length, width, height): centred on X/Y, from z=0."},
    {"show", part_show, METH_VARARGS, "show(shape, (r, g, b)=grey): add a shape to the 3D view."},
    {"log", part_log, METH_VARARGS, "Write a line to the Android log."},
    {"clear", part_clear, METH_NOARGS, "Remove every shape from the 3D view."},
    {"show_brep", part_show_brep, METH_VARARGS, "show_brep(brep_text, (r, g, b)): display a shape given as BREP text."},
    {"panel_address", part_panel_address, METH_NOARGS, "Address of the side panel QWidget, for shiboken6.wrapInstance."},
    {nullptr, nullptr, 0, nullptr}};
static PyModuleDef part_module = {PyModuleDef_HEAD_INIT, "part", "Minimal FreeCAD-like geometry API.", -1, part_methods};

static PyObject *PyInit_part() {
    ShapeType.tp_name = "part.Shape";
    ShapeType.tp_basicsize = sizeof(ShapeObject);
    ShapeType.tp_flags = Py_TPFLAGS_DEFAULT;
    ShapeType.tp_doc = "An OpenCASCADE shape";
    ShapeType.tp_methods = shape_methods;
    ShapeType.tp_dealloc = shape_dealloc;
    if (PyType_Ready(&ShapeType) < 0) return nullptr;
    PyObject *m = PyModule_Create(&part_module);
    if (!m) return nullptr;
    Py_INCREF(&ShapeType);
    PyModule_AddObject(m, "Shape", reinterpret_cast<PyObject *>(&ShapeType));
    return m;
}

// ======================= Python setup =======================
// Copies assets:/<root> folders to app storage once per app version.
static QString extractAssets(const QStringList &roots) {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString stamp = base + "/.assets-stamp";
    QFile st(stamp);
    const QByteArray want = QByteArray(__DATE__ " " __TIME__);
    if (st.open(QIODevice::ReadOnly) && st.readAll() == want) return base;
    st.close();
    int n = 0;
    for (const QString &root : roots) {
        QDir(base + "/" + root).removeRecursively();
        QDirIterator it("assets:/" + root, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString src = it.next();
            const QString rel = src.mid(QString("assets:/").size());
            QDir().mkpath(QFileInfo(base + "/" + rel).path());
            QFile::copy(src, base + "/" + rel);
            ++n;
        }
    }
    if (st.open(QIODevice::WriteOnly)) st.write(want);
    qInfo() << "py-part: extracted" << n << "files to" << base;
    return base;
}
static QString extractPython() { return extractAssets({"python"}) + "/python"; }

static bool runScript(const QString &home, const QString &script, bool sitePackages = false) {
    PyImport_AppendInittab("part", &PyInit_part);
    PyConfig config;
    PyConfig_InitIsolatedConfig(&config);
    config.site_import = 0;
    config.write_bytecode = 0;
    config.module_search_paths_set = 1;
    const std::wstring zip = (home + "/stdlib.zip").toStdWString();
    const std::wstring dyn = (home + "/lib-dynload").toStdWString();
    const std::wstring hm = home.toStdWString();
    PyWideStringList_Append(&config.module_search_paths, zip.c_str());
    PyWideStringList_Append(&config.module_search_paths, dyn.c_str());
    const std::wstring site = (home + "/site-packages").toStdWString();
    if (sitePackages) PyWideStringList_Append(&config.module_search_paths, site.c_str());
    PyConfig_SetString(&config, &config.home, hm.c_str());
    PyStatus status = Py_InitializeFromConfig(&config);
    PyConfig_Clear(&config);
    if (PyStatus_Exception(status)) {
        qWarning() << "py-part: Python init failed:" << (status.err_msg ? status.err_msg : "?");
        return false;
    }
    // Route print() and tracebacks to logcat.
    PyRun_SimpleString(
        "import sys, part\n"
        "class _Log:\n"
        "    def __init__(self): self.buf = ''\n"
        "    def write(self, s):\n"
        "        self.buf += s\n"
        "        while '\\n' in self.buf:\n"
        "            line, self.buf = self.buf.split('\\n', 1)\n"
        "            part.log(line)\n"
        "    def flush(self):\n"
        "        if self.buf: part.log(self.buf); self.buf = ''\n"
        "sys.stdout = sys.stderr = _Log()\n"
        "import atexit; atexit.register(sys.stdout.flush)\n"
        "print('Python', sys.version.split()[0], 'on', sys.platform)\n");

    QFile f("assets:/" + script);
    if (!f.open(QIODevice::ReadOnly)) { qWarning() << "py-part: script missing" << script; return false; }
    const QByteArray code = f.readAll();
    const int rc = PyRun_SimpleString(code.constData());
    PyRun_SimpleString("import sys; sys.stdout.flush()");
    return rc == 0;
}

