// Real FreeCAD on Android, without its GUI: embedded CPython imports FreeCAD 26.3 (App, Part,
// Sketcher, PartDesign), fc.py builds a PartDesign body and saves an .FCStd, and the result is
// shown with Coin3D. An on-screen console shows every step and error.
#include "../common/part_python.hpp"

#include <QApplication>
#include <QBoxLayout>
#include <QOpenGLWindow>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QPlainTextEdit>
#include <QSurfaceFormat>
#include <QStyleFactory>
#include <QResizeEvent>
#include <QTimer>
#include <QElapsedTimer>
#include <dlfcn.h>
#include <unistd.h>
#include <cstdio>
#include <thread>

#include <Inventor/SbViewportRegion.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/elements/SoGLCacheContextElement.h>
#include <Inventor/nodes/SoPerspectiveCamera.h>
#include <Inventor/nodes/SoDirectionalLight.h>

class CoinWindow : public QOpenGLWindow {
public:
    explicit CoinWindow(SoSeparator *scene) {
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
    ~CoinWindow() override { root->unref(); delete action; }
    void reframe() { needFrame = true; }
protected:
    void initializeGL() override {
        action = new SoGLRenderAction(SbViewportRegion(width(), height()));
        action->setCacheContext(SoGLCacheContextElement::getUniqueCacheContext());
    }
    void resizeGL(int w, int h) override {
        const qreal dpr = devicePixelRatio();
        vp = SbViewportRegion(int(w * dpr), int(h * dpr));
        action->setViewportRegion(vp);
        camera->aspectRatio = h > 0 ? float(w) / float(h) : 1.f;
        needFrame = true;
    }
    void paintGL() override {
        if (needFrame) {
            camera->position.setValue(0.f, -120.f, 90.f);
            camera->pointAt(SbVec3f(0, 0, 2.5f), SbVec3f(0, 0, 1));
            spin->rotation.setValue(SbRotation::identity());
            camera->viewAll(root, vp, width() < height() ? 1.0f : 1.2f);
            needFrame = false;
        }
        spin->rotation.setValue(SbRotation(SbVec3f(0, 0, 1), 0.4f * timer.elapsed() / 1000.f));
        SoDB::getSensorManager()->processTimerQueue();
        SoDB::getSensorManager()->processDelayQueue(TRUE);
        auto *f = context()->functions();
        f->glClearColor(0.87f, 0.94f, 0.98f, 1.f);
        f->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        f->glEnable(GL_DEPTH_TEST);
        action->apply(root);
    }
private:
    bool needFrame = true;
    SbViewportRegion vp;
    SoSeparator *root = nullptr;
    SoPerspectiveCamera *camera = nullptr;
    SoTransform *spin = nullptr;
    SoGLRenderAction *action = nullptr;
    QElapsedTimer timer;
};

static QPlainTextEdit *g_console = nullptr;
static QtMessageHandler g_prev = nullptr;
static void consoleHandler(QtMsgType type, const QMessageLogContext &ctx, const QString &msg) {
    if (g_prev) g_prev(type, ctx, msg);
    if (msg.startsWith("QDragManager::drag")) return;
    if (!g_console) return;
    const bool bad = type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg;
    QString line = msg;
    if (line.startsWith("py-part: ")) line = line.mid(9);
    line = (bad ? "⚠ " : "") + line;
    QMetaObject::invokeMethod(g_console, [line] { g_console->appendPlainText(line); }, Qt::QueuedConnection);
}

// FreeCAD reports through C stdout/stderr, which Android throws away: send both to the console.
static void captureStdio() {
    int p[2];
    if (pipe(p) != 0) return;
    setvbuf(stdout, nullptr, _IOLBF, 0);
    setvbuf(stderr, nullptr, _IONBF, 0);
    dup2(p[1], 1);
    dup2(p[1], 2);
    std::thread([fd = p[0]] {
        FILE *in = fdopen(fd, "r");
        char buf[4096];
        while (in && fgets(buf, sizeof buf, in)) {
            const QString line = QString::fromUtf8(buf).trimmed();
            if (!line.isEmpty()) qInfo().noquote() << "[stdio]" << line;
        }
    }).detach();
}

class MainWidget : public QWidget {
public:
    QBoxLayout *box = new QBoxLayout(QBoxLayout::TopToBottom, this);
    MainWidget() { box->setContentsMargins(0, 0, 0, 0); box->setSpacing(0); }
protected:
    void resizeEvent(QResizeEvent *e) override {
        const bool portrait = e->size().width() < e->size().height();
        box->setDirection(portrait ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        if (g_console) {
            if (portrait) { g_console->setMaximumWidth(QWIDGETSIZE_MAX); g_console->setMaximumHeight(e->size().height() * 40 / 100); }
            else { g_console->setMaximumHeight(QWIDGETSIZE_MAX); g_console->setMaximumWidth(e->size().width() * 40 / 100); }
        }
        QWidget::resizeEvent(e);
    }
};

int main(int argc, char **argv) {
    qputenv("LIBGL_ES", "2");
    qputenv("LIBGL_GL", "21");
    QSurfaceFormat fmt;
    fmt.setRenderableType(QSurfaceFormat::OpenGLES);
    fmt.setVersion(2, 0);
    fmt.setDepthBufferSize(24);
    QSurfaceFormat::setDefaultFormat(fmt);

    QApplication app(argc, argv);
    QApplication::setStyle(QStyleFactory::create("Fusion"));
    SoDB::init();
    g_scene = new SoSeparator;
    g_scene->ref();

    MainWidget win;
    auto *view = new CoinWindow(g_scene);
    win.box->addWidget(QWidget::createWindowContainer(view), 1);
    g_console = new QPlainTextEdit;
    g_console->setReadOnly(true);
    g_console->setStyleSheet("QPlainTextEdit { background:#06111f; color:#cfe8f5; font-family:monospace; }");
    win.box->addWidget(g_console);
    g_prev = qInstallMessageHandler(consoleHandler);
    captureStdio();
    win.showMaximized();
    qInfo() << "Qt" << qVersion() << "· Coin3D ready";

    QTimer::singleShot(200, [view] {
        QElapsedTimer clock;
        clock.start();
        const QString base = extractAssets({"python", "freecad"});
        // FreeCAD keeps user settings under $HOME; give it the app's private storage.
        qputenv("HOME", base.toUtf8());
        // Load FreeCAD's libraries here rather than at app start, so a linker error is readable.
        // Its Python modules link to each other by file name (Part.so, ...); Android only finds
        // such names once they are loaded, so load them first, in dependency order.
        // Exception tracer first (see throwtrace.cpp), so FreeCAD's libraries bind to it.
        qputenv("FC_TRACE_THROW", "1");
        if (!dlopen("libthrowtrace.so", RTLD_NOW | RTLD_GLOBAL)) qWarning() << "throwtrace:" << dlerror();
        QStringList libs = {"libFreeCADBase.so", "libFreeCADApp.so"};
        for (const char *m : {"FreeCAD.so", "Materials.so", "Part.so", "Sketcher.so", "_PartDesign.so"})
            libs << base + "/freecad/lib/" + m;
        for (const QString &l : libs) {
            QElapsedTimer t;
            t.start();
            if (!dlopen(l.toUtf8().constData(), RTLD_NOW | RTLD_GLOBAL)) {
                qWarning() << "dlopen" << QFileInfo(l).fileName() << "FAILED:" << dlerror();
                return;
            }
            qInfo() << "loaded" << QFileInfo(l).fileName() << t.elapsed() << "ms";
        }
        qInfo() << "FreeCAD files ready in" << clock.elapsed() << "ms";
        const bool ok = runScript(base + "/python", "fc.py");
        qInfo() << (ok ? "fc.py OK" : "fc.py FAILED, see above") << "in" << clock.elapsed() << "ms";
        view->reframe();
    });
    return app.exec();
}
