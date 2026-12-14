#pragma once

#include <QHash>
#include <QJSEngine>
#include <QWidget>


class QtHost final : public QObject {
    Q_OBJECT

public:
    explicit QtHost(const QString &watchPath = {});
    void start();
    QWidget &window() { return window_; }
    const QString &error() const { return error_; }

    Q_INVOKABLE int create_widget(const QString &kind, const QString &tag, const QJSValue &callback);
    Q_INVOKABLE void update_widget(int id, const QJSValue &props);
    Q_INVOKABLE void set_style_sheet(const QString &qss);
    Q_INVOKABLE void set_root_alignment(bool topLeft);
    Q_INVOKABLE void place_widget(int id, int parentId, int index);
    Q_INVOKABLE void remove_widget(int id);
    Q_INVOKABLE void report_error(const QString &message);

private:
    QWidget *widgetFor(int id);
    bool dispatch(const QJSValue &callback, const QString &type, const QJSValue &value = {},
                  bool checked = false, const QJSValue &keyboard = {});
    void loadBundle(const QString &filename);

    // The window destroys its widgets (and their JS callbacks) before the engine.
    QJSEngine engine_;
    QWidget window_;

    QJSValue app_;
    QHash<int, QWidget *> widgets_;
    int nextId_ = 0;
    QString error_;
    bool watching_ = false;
};
