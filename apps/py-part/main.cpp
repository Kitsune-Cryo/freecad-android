// Embedded CPython drives OpenCASCADE and Coin3D on Android, like FreeCAD's scripting layer.
// The app exposes a tiny "part" Python module (box, fillet, holes, show) implemented in C++,
// then runs assets/part.py. Python's stdlib ships as a zip in the APK assets.
#define PY_SSIZE_T_CLEAN
#include <Python.h>

#include <QGuiApplication>
#include <QOpenGLWindow>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QStandardPaths>
#include <QDirIterator>
#include <QFile>
#include <QDir>
#include <QTimer>
#include <QElapsedTimer>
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

#include <Inventor/SoDB.h>
#include <Inventor/SbViewportRegion.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/elements/SoGLCacheContextElement.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoPerspectiveCamera.h>
#include <Inventor/nodes/SoDirectionalLight.h>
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
// Copies assets:/python (stdlib zip + lib-dynload) to app storage once per app version.
static QString extractPython() {
    const QString dest = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/python";
    const QString stamp = dest + "/.stamp";
    QFile st(stamp);
    const QByteArray want = QByteArray(__DATE__ " " __TIME__);
    if (st.open(QIODevice::ReadOnly) && st.readAll() == want) return dest;
    st.close();
    QDir(dest).removeRecursively();
    QDirIterator it("assets:/python", QDir::Files, QDirIterator::Subdirectories);
    int n = 0;
    while (it.hasNext()) {
        const QString src = it.next();
        const QString rel = src.mid(QString("assets:/python/").size());
        QDir().mkpath(QFileInfo(dest + "/" + rel).path());
        QFile::copy(src, dest + "/" + rel);
        ++n;
    }
    if (st.open(QIODevice::WriteOnly)) st.write(want);
    qInfo() << "py-part: extracted" << n << "Python files to" << dest;
    return dest;
}

static bool runScript(const QString &home) {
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
        "    def write(self, s): part.log(s)\n"
        "    def flush(self): pass\n"
        "sys.stdout = sys.stderr = _Log()\n"
        "print('Python', sys.version.split()[0], 'on', sys.platform)\n");

    QFile f("assets:/part.py");
    if (!f.open(QIODevice::ReadOnly)) { qWarning() << "py-part: part.py missing"; return false; }
    const QByteArray code = f.readAll();
    const int rc = PyRun_SimpleString(code.constData());
    return rc == 0;
}

// ======================= window =======================
class PartWindow : public QOpenGLWindow {
public:
    PartWindow(SoSeparator *scene, bool ok) : ok(ok) {
        root = new SoSeparator;
        root->ref();
        camera = new SoPerspectiveCamera;
        root->addChild(camera);
        auto *light = new SoDirectionalLight;
        light->direction.setValue(-0.4f, 0.5f, -0.75f);
        root->addChild(light);
        spin = new SoTransform;
        root->addChild(spin);
        root->addChild(scene);
        timer.start();
        auto *t = new QTimer(this);
        connect(t, &QTimer::timeout, this, [this] { update(); });
        t->start(16);
    }
    ~PartWindow() override { root->unref(); delete action; }

protected:
    void initializeGL() override {
        action = new SoGLRenderAction(SbViewportRegion(width(), height()));
        action->setCacheContext(SoGLCacheContextElement::getUniqueCacheContext());
    }
    void resizeGL(int w, int h) override {
        const qreal dpr = devicePixelRatio();
        SbViewportRegion vp(int(w * dpr), int(h * dpr));
        action->setViewportRegion(vp);
        camera->aspectRatio = h > 0 ? float(w) / float(h) : 1.f;
        camera->position.setValue(0.f, -120.f, 90.f);
        camera->pointAt(SbVec3f(0, 0, 2.5f), SbVec3f(0, 0, 1));
        spin->rotation.setValue(SbRotation::identity());
        // Portrait screens are narrow: frame tighter there so the part fills the width.
        camera->viewAll(root, vp, w < h ? 0.9f : 1.15f);
    }
    void paintGL() override {
        spin->rotation.setValue(SbRotation(SbVec3f(0, 0, 1), 0.6f * timer.elapsed() / 1000.f));
        SoDB::getSensorManager()->processTimerQueue();
        SoDB::getSensorManager()->processDelayQueue(TRUE);
        auto *f = context()->functions();
        if (ok) f->glClearColor(0.87f, 0.94f, 0.98f, 1.f);   // ice blue: script ran
        else f->glClearColor(0.55f, 0.10f, 0.13f, 1.f);      // dark red: Python or script failed
        f->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        f->glEnable(GL_DEPTH_TEST);
        action->apply(root);
    }

private:
    bool ok;
    SoSeparator *root = nullptr;
    SoPerspectiveCamera *camera = nullptr;
    SoTransform *spin = nullptr;
    SoGLRenderAction *action = nullptr;
    QElapsedTimer timer;
};

int main(int argc, char **argv) {
    qputenv("LIBGL_ES", "2");
    qputenv("LIBGL_GL", "21");
    QSurfaceFormat fmt;
    fmt.setRenderableType(QSurfaceFormat::OpenGLES);
    fmt.setVersion(2, 0);
    fmt.setDepthBufferSize(24);
    fmt.setSamples(4);
    QSurfaceFormat::setDefaultFormat(fmt);

    QGuiApplication app(argc, argv);
    SoDB::init();
    g_scene = new SoSeparator;

    QElapsedTimer clock;
    clock.start();
    const QString home = extractPython();
    const bool ok = runScript(home);
    qInfo() << "py-part: script" << (ok ? "ok" : "FAILED") << "in" << clock.elapsed() << "ms";

    PartWindow w(g_scene, ok);
    w.showMaximized();
    return app.exec();
}
