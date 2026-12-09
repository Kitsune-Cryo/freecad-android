// OpenCASCADE + Coin3D on Android: the same chain as FreeCAD (geometry kernel -> mesh -> scene graph).
// Builds the level-1 plate of the FreeCAD tutorial (80 x 40 x 5, R5 corners, two 6.5 mm holes)
// as a real B-rep solid with OCCT, tessellates it, and shows faces and edges with Coin3D.
#include <QGuiApplication>
#include <QOpenGLWindow>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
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
#include <Standard_Version.hxx>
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

// ---- Geometry: the tutorial plate, built with OCCT ----
static TopoDS_Shape makePlate() {
    TopoDS_Shape box = BRepPrimAPI_MakeBox(gp_Pnt(-40, -20, 0), 80, 40, 5).Shape();

    BRepFilletAPI_MakeFillet fillet(box);
    TopTools_IndexedMapOfShape edges;
    TopExp::MapShapes(box, TopAbs_EDGE, edges);
    for (int i = 1; i <= edges.Extent(); ++i) {
        const TopoDS_Edge &e = TopoDS::Edge(edges(i));
        gp_Pnt a = BRep_Tool::Pnt(TopExp::FirstVertex(e));
        gp_Pnt b = BRep_Tool::Pnt(TopExp::LastVertex(e));
        if (std::abs(a.X() - b.X()) < 1e-6 && std::abs(a.Y() - b.Y()) < 1e-6)  // vertical corner edge
            fillet.Add(5.0, e);
    }
    TopoDS_Shape plate = fillet.Shape();

    for (double x : {-30.0, 30.0}) {
        TopoDS_Shape hole = BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x, 0, -1), gp::DZ()), 3.25, 7).Shape();
        plate = BRepAlgoAPI_Cut(plate, hole).Shape();
    }
    return plate;
}

// ---- Tessellation into Coin3D nodes ----
static SoSeparator *facesNode(const TopoDS_Shape &shape) {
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
            int n1, n2, n3;
            tri->Triangle(t).Get(n1, n2, n3);
            if (rev) std::swap(n2, n3);
            idx.insert(idx.end(), {base + n1 - 1, base + n2 - 1, base + n3 - 1, SO_END_FACE_INDEX});
        }
    }
    auto *sep = new SoSeparator;
    auto *hints = new SoShapeHints;
    hints->vertexOrdering = SoShapeHints::COUNTERCLOCKWISE;
    hints->creaseAngle = 0.5f;  // smooth on the cylinders and fillets, sharp between faces
    sep->addChild(hints);
    auto *off = new SoPolygonOffset;  // keeps the edges drawn on top of the faces
    sep->addChild(off);
    auto *mat = new SoMaterial;
    mat->diffuseColor.setValue(0.62f, 0.66f, 0.70f);
    mat->specularColor.setValue(0.35f, 0.35f, 0.35f);
    mat->shininess = 0.3f;
    sep->addChild(mat);
    auto *coords = new SoCoordinate3;
    coords->point.setValues(0, int(pts.size()), pts.data());
    sep->addChild(coords);
    auto *set = new SoIndexedFaceSet;
    set->coordIndex.setValues(0, int(idx.size()), idx.data());
    sep->addChild(set);
    qInfo() << "occt-part:" << pts.size() << "mesh nodes," << idx.size() / 4 << "triangles";
    return sep;
}

static SoSeparator *edgesNode(const TopoDS_Shape &shape) {
    std::vector<SbVec3f> pts;
    std::vector<int32_t> counts;
    TopTools_IndexedMapOfShape edges;
    TopExp::MapShapes(shape, TopAbs_EDGE, edges);
    for (int i = 1; i <= edges.Extent(); ++i) {
        BRepAdaptor_Curve c(TopoDS::Edge(edges(i)));
        GCPnts_TangentialDeflection d(c, 0.1, 0.02);
        if (d.NbPoints() < 2) continue;
        for (int k = 1; k <= d.NbPoints(); ++k) {
            gp_Pnt p = d.Value(k);
            pts.emplace_back(float(p.X()), float(p.Y()), float(p.Z()));
        }
        counts.push_back(d.NbPoints());
    }
    auto *sep = new SoSeparator;
    auto *lm = new SoLightModel;
    lm->model = SoLightModel::BASE_COLOR;
    sep->addChild(lm);
    auto *ds = new SoDrawStyle;
    ds->lineWidth = 2.f;
    sep->addChild(ds);
    auto *mat = new SoMaterial;
    mat->diffuseColor.setValue(0.05f, 0.13f, 0.25f);
    sep->addChild(mat);
    auto *coords = new SoCoordinate3;
    coords->point.setValues(0, int(pts.size()), pts.data());
    sep->addChild(coords);
    auto *ls = new SoLineSet;
    ls->numVertices.setValues(0, int(counts.size()), counts.data());
    sep->addChild(ls);
    return sep;
}

class PartWindow : public QOpenGLWindow {
public:
    explicit PartWindow(SoSeparator *part) {
        root = new SoSeparator;
        root->ref();
        camera = new SoPerspectiveCamera;
        root->addChild(camera);
        auto *light = new SoDirectionalLight;
        light->direction.setValue(-0.4f, 0.5f, -0.75f);
        root->addChild(light);
        spin = new SoTransform;
        root->addChild(spin);
        root->addChild(part);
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
        // Look down at the plate from the front, Z up, then frame it with room for the rotation.
        camera->position.setValue(0.f, -120.f, 90.f);
        camera->pointAt(SbVec3f(0, 0, 2.5f), SbVec3f(0, 0, 1));
        spin->rotation.setValue(SbRotation::identity());
        camera->viewAll(root, vp, w < h ? 0.9f : 1.15f);  // tighter on portrait screens
    }
    void paintGL() override {
        const float t = timer.elapsed() / 1000.f;
        spin->rotation.setValue(SbRotation(SbVec3f(0, 0, 1), 0.6f * t));
        SoDB::getSensorManager()->processTimerQueue();
        SoDB::getSensorManager()->processDelayQueue(TRUE);
        auto *f = context()->functions();
        f->glClearColor(0.87f, 0.94f, 0.98f, 1.f);
        f->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        f->glEnable(GL_DEPTH_TEST);
        action->apply(root);
    }

private:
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

    QElapsedTimer clock;
    clock.start();
    TopoDS_Shape plate = makePlate();
    BRepMesh_IncrementalMesh mesher(plate, 0.02, false, 0.2, true);
    GProp_GProps props;
    BRepGProp::VolumeProperties(plate, props);
    qInfo() << "occt-part: OCCT" << OCC_VERSION_COMPLETE << "plate volume" << props.Mass()
            << "mm3, built and meshed in" << clock.elapsed() << "ms";

    auto *part = new SoSeparator;
    part->addChild(facesNode(plate));
    part->addChild(edgesNode(plate));

    PartWindow w(part);
    w.showMaximized();
    return app.exec();
}
