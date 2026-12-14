#include "qt_host.hpp"

#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>

#include <QVBoxLayout>

#include <stdexcept>

namespace {
QString formatError(const QJSValue &error)
{
    const auto stack = error.property("stack");
    return error.toString() + (stack.isString() ? '\n' + stack.toString() : QString());
}

QJSValue check(QJSValue result)
{
    if (result.isError())
        throw std::runtime_error(formatError(result).toStdString());
    return result;
}
} // namespace

QtHost::QtHost(const QString &watchPath)
{
    window_.setObjectName(QStringLiteral("appRoot"));
    window_.setWindowTitle(QStringLiteral("Svelte Qt"));
    window_.resize(640, 400);
    auto *layout = new QVBoxLayout(&window_);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(10);
    set_root_alignment(false);
    auto globals = engine_.globalObject();
    QJSEngine::setObjectOwnership(this, QJSEngine::CppOwnership);
    globals.setProperty("qt", engine_.newQObject(this));
    if (!globals.hasProperty("globalThis"))
        globals.setProperty("globalThis", globals);

    check(engine_.evaluate(QStringLiteral(R"JS(
        if (typeof queueMicrotask === 'undefined') {
            globalThis.queueMicrotask = (callback) => {
                Promise.resolve().then(callback).catch((error) => {
                    qt.report_error(String(error) + (error && error.stack ? '\n' + error.stack : ''));
                });
            };
        }
    )JS"), QStringLiteral("qt-bootstrap.js")));

    watching_ = !watchPath.isEmpty();
    if (watching_) {
        // Atomic renames replace the file inode, so watch the dedicated bundle directory.
        auto *watcher = new QFileSystemWatcher(this);
        if (!watcher->addPath(QFileInfo(watchPath).absolutePath()))
            throw std::runtime_error("Could not watch the development bundle directory");
        connect(watcher, &QFileSystemWatcher::directoryChanged, this, [this, watchPath] {
            try {
                loadBundle(watchPath);
            } catch (const std::exception &error) {
                qCritical().noquote() << error.what();
            }
        });
    }
    loadBundle(watching_ ? watchPath : QStringLiteral(":/app.js"));
}

void QtHost::loadBundle(const QString &filename)
{
    QFile bundle(filename);
    if (!bundle.open(QIODevice::ReadOnly))
        throw std::runtime_error(bundle.errorString().toStdString());
    check(engine_.evaluate(QString::fromUtf8(bundle.readAll()), filename));
    app_ = engine_.globalObject().property("SvelteQt");
}

void QtHost::start()
{
    check(app_.property("start").call({engine_.globalObject().property("qt")}));
}

bool QtHost::dispatch(const QJSValue &callback, const QString &type, const QJSValue &value,
                      bool checked, const QJSValue &keyboard)
{
    const auto result = callback.call({type, value, checked, keyboard});
    if (result.isError()) {
        report_error(formatError(result));
        return false;
    }
    return result.toBool();
}

QWidget *QtHost::widgetFor(int id)
{
    auto *widget = widgets_.value(id);
    if (!widget)
        engine_.throwError(QStringLiteral("Unknown widget ID: ") + QString::number(id));
    return widget;
}


void QtHost::set_style_sheet(const QString &qss)
{
    window_.setStyleSheet(qss);
}

void QtHost::set_root_alignment(bool topLeft)
{
    auto *layout = window_.layout();
    layout->setAlignment(topLeft ? Qt::AlignTop | Qt::AlignLeft : Qt::AlignVCenter);
    layout->invalidate();
}

void QtHost::place_widget(int id, int parentId, int index)
{
    auto *widget = widgetFor(id);
    auto *parent = parentId ? widgetFor(parentId) : &window_;
    if (!widget || !parent)
        return;
    auto *layout = qobject_cast<QBoxLayout *>(parent->layout());
    if (!layout) {
        engine_.throwError(QStringLiteral("Cannot insert widgets into a leaf element"));
        return;
    }
    if (layout->indexOf(widget) != index) {
        if (auto *oldLayout = widget->parentWidget()->layout())
            oldLayout->removeWidget(widget);
        if (widget->parentWidget() != parent)
            widget->setParent(parent);
        layout->insertWidget(index, widget);
    }
    widget->setVisible(!widget->property("htmlHidden").toBool());
}

void QtHost::remove_widget(int id)
{
    if (auto *widget = widgetFor(id)) {
        widgets_.remove(id);
        widget->parentWidget()->layout()->removeWidget(widget);
        widget->hide();
        widget->deleteLater();
    }
}

void QtHost::report_error(const QString &message)
{
    error_ = message;
    qCritical().noquote() << message;
    if (!watching_)
        QCoreApplication::exit(1);
}
