// Coin3D on Android smoke test.
// Renders a lit, rotating, coloured cube with Coin3D inside a QOpenGLWindow.
// Coin's desktop OpenGL calls go through gl4es (libGL.so) on top of OpenGL ES.
#include <QGuiApplication>
#include <QOpenGLWindow>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QTimer>
#include <QElapsedTimer>
#include <QDebug>

#include <Inventor/SoDB.h>
#include <Inventor/SbViewportRegion.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/elements/SoGLCacheContextElement.h>
#include <Inventor/nodes/SoSeparator.h>
#include <Inventor/nodes/SoPerspectiveCamera.h>
#include <Inventor/nodes/SoDirectionalLight.h>
#include <Inventor/nodes/SoMaterial.h>
#include <Inventor/nodes/SoCube.h>
#include <Inventor/nodes/SoCone.h>
#include <Inventor/nodes/SoTransform.h>

#include <cmath>
#include <cstdlib>

class CoinWindow : public QOpenGLWindow {
public:
    CoinWindow() {
        root = new SoSeparator;
        root->ref();
        camera = new SoPerspectiveCamera;
        root->addChild(camera);
        root->addChild(new SoDirectionalLight);

        auto *spin = new SoTransform;
        root->addChild(spin);
        this->spin = spin;

        auto *mat = new SoMaterial;
        mat->diffuseColor.setValue(0.12f, 0.43f, 0.70f);   // blue
        mat->specularColor.setValue(0.6f, 0.6f, 0.6f);
        mat->shininess = 0.4f;
        root->addChild(mat);
        root->addChild(new SoCube);

        auto *off = new SoTransform;
        off->translation.setValue(0.f, 1.9f, 0.f);
        root->addChild(off);
        auto *mat2 = new SoMaterial;
        mat2->diffuseColor.setValue(0.90f, 0.22f, 0.27f);  // red
        root->addChild(mat2);
        root->addChild(new SoCone);

        camera->position.setValue(0.f, 1.f, 9.f);
        camera->pointAt(SbVec3f(0.f, 0.6f, 0.f));

        timer.start();
        auto *t = new QTimer(this);
        connect(t, &QTimer::timeout, this, [this] { update(); });
        t->start(16);
    }
    ~CoinWindow() override { root->unref(); delete action; }

protected:
    void initializeGL() override {
        auto *ctx = QOpenGLContext::currentContext();
        qInfo() << "coin-cube: GL context" << ctx->format().majorVersion() << ctx->format().minorVersion()
                << (ctx->isOpenGLES() ? "ES" : "desktop");
        action = new SoGLRenderAction(SbViewportRegion(width(), height()));
        action->setCacheContext(SoGLCacheContextElement::getUniqueCacheContext());
        action->setTransparencyType(SoGLRenderAction::BLEND);
    }
    void resizeGL(int w, int h) override {
        const qreal dpr = devicePixelRatio();
        action->setViewportRegion(SbViewportRegion(int(w * dpr), int(h * dpr)));
        camera->aspectRatio = h > 0 ? float(w) / float(h) : 1.f;
    }
    void paintGL() override {
        const float t = timer.elapsed() / 1000.f;
        spin->rotation.setValue(SbRotation(SbVec3f(0.3f, 1.f, 0.15f), t));
        SoDB::getSensorManager()->processTimerQueue();
        SoDB::getSensorManager()->processDelayQueue(TRUE);
        auto *f = context()->functions();
        f->glClearColor(0.05f, 0.13f, 0.25f, 1.f);
        f->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        f->glEnable(GL_DEPTH_TEST);
        action->apply(root);
        if (!logged) { qInfo() << "coin-cube: first frame rendered"; logged = true; }
    }

private:
    SoSeparator *root = nullptr;
    SoPerspectiveCamera *camera = nullptr;
    SoTransform *spin = nullptr;
    SoGLRenderAction *action = nullptr;
    QElapsedTimer timer;
    bool logged = false;
};

int main(int argc, char **argv) {
    // gl4es reads its settings from the environment; these are safe defaults for GLES2 drivers.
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
    qInfo() << "coin-cube: Coin" << SoDB::getVersion();

    CoinWindow w;
    w.setTitle("Coin3D on Android");
    w.showMaximized();
    return app.exec();
}
