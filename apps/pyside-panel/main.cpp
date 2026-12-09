// PySide6 on Android: a FreeCAD-like task panel written in Python drives an OpenCASCADE part
// shown with Coin3D. The C++ side only provides the window, the 3D view and the "part" module;
// the panel (spin boxes, labels, live rebuild) is built by panel.py with PySide6 widgets.
#include "../common/part_python.hpp"

#include <QApplication>
#include <QBoxLayout>
#include <QOpenGLWidget>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QStyleFactory>
#include <QResizeEvent>
#include <QTimer>
#include <QElapsedTimer>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QOpenGLWindow>
#include <QVBoxLayout>
#include <QHBoxLayout>

#include <Inventor/SbViewportRegion.h>
#include <Inventor/actions/SoGLRenderAction.h>
#include <Inventor/elements/SoGLCacheContextElement.h>
#include <Inventor/nodes/SoPerspectiveCamera.h>
#include <Inventor/nodes/SoDirectionalLight.h>
#include <Inventor/nodes/SoSwitch.h>

class CoinView : public QOpenGLWidget {
public:
    CoinView(SoSeparator *scene, bool ok, QWidget *parent = nullptr) : QOpenGLWidget(parent), ok(ok) {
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
    ~CoinView() override { root->unref(); delete action; }

protected:
    void initializeGL() override {
        action = new SoGLRenderAction(SbViewportRegion(width(), height()));
        action->setCacheContext(SoGLCacheContextElement::getUniqueCacheContext());
    }
    void resizeGL(int w, int h) override {
        const qreal dpr = devicePixelRatioF();
        vp = SbViewportRegion(int(w * dpr), int(h * dpr));
        action->setViewportRegion(vp);
        camera->aspectRatio = h > 0 ? float(w) / float(h) : 1.f;
        reframe = true;
    }
    void paintGL() override {
        if (reframe) {  // frame a fixed 120 mm plate so the camera does not jump when the panel edits the part
            camera->position.setValue(0.f, -120.f, 90.f);
            camera->pointAt(SbVec3f(0, 0, 2.5f), SbVec3f(0, 0, 1));
            spin->rotation.setValue(SbRotation::identity());
            camera->viewAll(root, vp, width() < height() ? 1.0f : 1.2f);
            reframe = false;
        }
        spin->rotation.setValue(SbRotation(SbVec3f(0, 0, 1), 0.4f * timer.elapsed() / 1000.f));
        SoDB::getSensorManager()->processTimerQueue();
        SoDB::getSensorManager()->processDelayQueue(TRUE);
        auto *f = context()->functions();
        if (ok) f->glClearColor(0.87f, 0.94f, 0.98f, 1.f);
        else f->glClearColor(0.55f, 0.10f, 0.13f, 1.f);
        f->glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        f->glEnable(GL_DEPTH_TEST);
        action->apply(root);
    }

private:
    bool ok;
    bool reframe = true;
    SbViewportRegion vp;
    SoSeparator *root = nullptr;
    SoPerspectiveCamera *camera = nullptr;
    SoTransform *spin = nullptr;
    SoGLRenderAction *action = nullptr;
    QElapsedTimer timer;
};

// Same renderer as CoinView, but as a QOpenGLWindow (native surface, like the apps that already work),
// embedded in the widget layout with QWidget::createWindowContainer.
class CoinWindow : public QOpenGLWindow {
public:
    CoinWindow(SoSeparator *scene) {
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
protected:
    void initializeGL() override {
        qInfo() << "3D (native window): GL context ready";
        action = new SoGLRenderAction(SbViewportRegion(width(), height()));
        action->setCacheContext(SoGLCacheContextElement::getUniqueCacheContext());
    }
    void resizeGL(int w, int h) override {
        const qreal dpr = devicePixelRatio();
        vp = SbViewportRegion(int(w * dpr), int(h * dpr));
        action->setViewportRegion(vp);
        camera->aspectRatio = h > 0 ? float(w) / float(h) : 1.f;
        reframe = true;
    }
    void paintGL() override {
        if (reframe) {
            camera->position.setValue(0.f, -120.f, 90.f);
            camera->pointAt(SbVec3f(0, 0, 2.5f), SbVec3f(0, 0, 1));
            spin->rotation.setValue(SbRotation::identity());
            camera->viewAll(root, vp, width() < height() ? 1.0f : 1.2f);
            reframe = false;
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
    bool reframe = true;
    SbViewportRegion vp;
    SoSeparator *root = nullptr;
    SoPerspectiveCamera *camera = nullptr;
    SoTransform *spin = nullptr;
    SoGLRenderAction *action = nullptr;
    QElapsedTimer timer;
};

// On-screen console: every qInfo/qWarning (and Python print/tracebacks) also lands here.
static QPlainTextEdit *g_console = nullptr;
static QtMessageHandler g_prevHandler = nullptr;
static void consoleHandler(QtMsgType type, const QMessageLogContext &ctx, const QString &msg) {
    if (g_prevHandler) g_prevHandler(type, ctx, msg);  // still goes to logcat
    if (msg.startsWith("QDragManager::drag")) return;  // touch-scrolling the console, harmless
    if (g_console) {
        const bool bad = type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg;
        const QString line = (bad ? "⚠ " : "") + msg;
        QMetaObject::invokeMethod(g_console, [line] { g_console->appendPlainText(line); }, Qt::QueuedConnection);
    }
}

// 3D view and panel side by side in landscape, stacked in portrait.
class MainWidget : public QWidget {
public:
    QBoxLayout *box = new QBoxLayout(QBoxLayout::LeftToRight, this);
    QWidget *panel = new QWidget;
    MainWidget() {
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(0);
        panel->setObjectName("panel");
        panel->setAutoFillBackground(true);
    }
protected:
    void resizeEvent(QResizeEvent *e) override {
        const bool portrait = e->size().width() < e->size().height();
        box->setDirection(portrait ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        if (portrait) { panel->setMaximumWidth(QWIDGETSIZE_MAX); panel->setMaximumHeight(e->size().height() * 55 / 100); }
        else { panel->setMaximumHeight(QWIDGETSIZE_MAX); panel->setMaximumWidth(qMax(300, e->size().width() * 32 / 100)); }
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

    MainWidget win;
    g_panel = win.panel;

    // Left / top: 3D area with two buttons to choose how the 3D view is created.
    auto *area = new QWidget;
    auto *areaLay = new QVBoxLayout(area);
    auto *btnRow = new QHBoxLayout;
    auto *btnWidget = new QPushButton("3D widget");
    auto *btnWindow = new QPushButton("3D natif");
    for (auto *b : {btnWidget, btnWindow}) { b->setMinimumHeight(56); b->setEnabled(false); btnRow->addWidget(b); }
    areaLay->addLayout(btnRow);
    g_console = new QPlainTextEdit;
    g_console->setReadOnly(true);
    g_console->setStyleSheet("QPlainTextEdit { background:#06111f; color:#cfe8f5; font-family:monospace; }");
    areaLay->addWidget(g_console, 1);
    g_prevHandler = qInstallMessageHandler(consoleHandler);

    win.box->addWidget(area, 1);
    win.box->addWidget(win.panel);
    win.showMaximized();
    qInfo() << "1/4 window shown (Qt" << qVersion() << ")";

    QTimer::singleShot(300, [&] {
        QElapsedTimer clock;
        clock.start();
        SoDB::init();
        g_scene = new SoSeparator;
        g_scene->ref();
        qInfo() << "2/4 Coin3D initialised";
        const QString home = extractPython();
        qInfo() << "3/4 Python files ready in" << clock.elapsed() << "ms, running panel.py";
        const bool ok = runScript(home, "panel.py", /*sitePackages=*/true);
        qInfo() << (ok ? "4/4 panel.py OK" : "4/4 panel.py FAILED, see messages above") << "in" << clock.elapsed() << "ms";
        btnWidget->setEnabled(true);
        btnWindow->setEnabled(true);
        if (ok) {
            btnWindow->click();  // the 3D path known to work on devices
            // Narrow screens (folded phone): the test buttons and the console only take room now.
            btnWidget->hide();
            btnWindow->hide();
            g_console->hide();
        }
    });

    auto replaceConsole = [&](QWidget *view, const char *what) {
        qInfo() << "creating 3D view:" << what;
        areaLay->insertWidget(1, view, 2);
        btnWidget->setEnabled(false);
        btnWindow->setEnabled(false);
    };
    QObject::connect(btnWidget, &QPushButton::clicked, [&] {
        replaceConsole(new CoinView(g_scene, true), "QOpenGLWidget");
    });
    QObject::connect(btnWindow, &QPushButton::clicked, [&] {
        replaceConsole(QWidget::createWindowContainer(new CoinWindow(g_scene)), "QOpenGLWindow in createWindowContainer");
    });
    return app.exec();
}
