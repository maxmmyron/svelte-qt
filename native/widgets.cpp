#include "qt_host.hpp"

#include <QBoxLayout>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QStandardItemModel>
#include <QStyle>
#include <QUrl>

#include <functional>
#include <utility>

namespace {
QString keyboardKey(const QKeyEvent &event)
{
    switch (event.key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter: return QStringLiteral("Enter");
    case Qt::Key_Escape: return QStringLiteral("Escape");
    case Qt::Key_Tab:
    case Qt::Key_Backtab: return QStringLiteral("Tab");
    case Qt::Key_Backspace: return QStringLiteral("Backspace");
    case Qt::Key_Delete: return QStringLiteral("Delete");
    case Qt::Key_Insert: return QStringLiteral("Insert");
    case Qt::Key_Left: return QStringLiteral("ArrowLeft");
    case Qt::Key_Right: return QStringLiteral("ArrowRight");
    case Qt::Key_Up: return QStringLiteral("ArrowUp");
    case Qt::Key_Down: return QStringLiteral("ArrowDown");
    case Qt::Key_Home: return QStringLiteral("Home");
    case Qt::Key_End: return QStringLiteral("End");
    case Qt::Key_PageUp: return QStringLiteral("PageUp");
    case Qt::Key_PageDown: return QStringLiteral("PageDown");
    case Qt::Key_Shift: return QStringLiteral("Shift");
    case Qt::Key_Control: return QStringLiteral("Control");
    case Qt::Key_Alt: return QStringLiteral("Alt");
    case Qt::Key_Meta: return QStringLiteral("Meta");
    default: break;
    }
    if (event.key() >= Qt::Key_F1 && event.key() <= Qt::Key_F35)
        return QStringLiteral("F%1").arg(event.key() - Qt::Key_F1 + 1);
    const auto text = event.text();
    if (!text.isEmpty() && (text.front().isPrint() || text.front().isHighSurrogate()))
        return text;
    if (event.key() >= Qt::Key_A && event.key() <= Qt::Key_Z) {
        const auto letter = QChar(static_cast<ushort>(event.key()));
        return QString(event.modifiers().testFlag(Qt::ShiftModifier) ? letter : letter.toLower());
    }
    if (event.key() == Qt::Key_Space)
        return QStringLiteral(" ");
    return QStringLiteral("Unidentified");
}

class KeyEvents final : public QObject {
public:
    using Handler = std::function<bool(const QString &, const QKeyEvent &)>;

    KeyEvents(QWidget *widget, Handler handler) : QObject(widget), handler_(std::move(handler))
    {
        widget->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        const auto type = event->type();
        if (type != QEvent::KeyPress && type != QEvent::KeyRelease)
            return false;
        // Qt may forward an ignored key event to parents; JS only receives it at the focused widget.
        if (!static_cast<QWidget *>(watched)->hasFocus())
            return false;
        const bool down = type == QEvent::KeyPress;
        if (!watched->property(down ? "htmlKeyDown" : "htmlKeyUp").toBool())
            return false;
        if (handler_(down ? QStringLiteral("keydown") : QStringLiteral("keyup"),
                     *static_cast<QKeyEvent *>(event)))
            return false;
        event->accept();
        return true;
    }

private:
    Handler handler_;
};

QJSValue keyboardValue(QWidget *widget)
{
    if (auto *edit = qobject_cast<QLineEdit *>(widget))
        return QJSValue(edit->text());
    if (auto *edit = qobject_cast<QPlainTextEdit *>(widget))
        return QJSValue(edit->toPlainText());
    if (auto *combo = qobject_cast<QComboBox *>(widget))
        return QJSValue(combo->currentData().toString());
    if (auto *slider = qobject_cast<QSlider *>(widget))
        return QJSValue(QString::number(slider->value()));
    if (auto *number = qobject_cast<QDoubleSpinBox *>(widget))
        return QJSValue(QString::number(number->value(), 'g', 15));
    if (auto *button = qobject_cast<QAbstractButton *>(widget))
        return QJSValue(button->property("htmlValue").toString());
    return {};
}
QString stringProp(const QJSValue &props, const QString &name, const QString &fallback = {})
{
    const auto value = props.property(name);
    return value.isUndefined() || value.isNull() ? fallback : value.toString();
}

int intProp(const QJSValue &props, const QString &name, int fallback)
{
    return props.hasOwnProperty(name) ? props.property(name).toInt() : fallback;
}

void openLink(const QString &href)
{
    const QUrl url(href);
    if (url.isValid() && (url.scheme() == "https" || url.scheme() == "http" || url.scheme() == "mailto"))
        QDesktopServices::openUrl(url);
}

void updateRadioGroup(QRadioButton *radio, const QString &name, QWidget *scope)
{
    if (auto *old = radio->group()) {
        if (old->objectName() == name && old->parent() == scope)
            return;
        old->removeButton(radio);
        if (old->buttons().isEmpty())
            delete old;
    }
    if (name.isEmpty())
        return;
    auto *group = scope->findChild<QButtonGroup *>(name, Qt::FindDirectChildrenOnly);
    if (!group) {
        group = new QButtonGroup(scope);
        group->setObjectName(name);
    }
    group->addButton(radio);
}

void updateSelect(QComboBox *combo, const QJSValue &props)
{
    const auto options = props.property("options");
    const int count = options.property("length").toInt();
    const auto previous = combo->currentData();
    const int previousIndex = combo->currentIndex();
    int selected = -1;
    for (int i = 0; i < count; ++i) {
        const auto option = options.property(i);
        const auto text = stringProp(option, "text");
        const auto value = stringProp(option, "value");
        if (i >= combo->count())
            combo->addItem(text, value);
        else {
            combo->setItemText(i, text);
            combo->setItemData(i, value);
        }
        if (auto *model = qobject_cast<QStandardItemModel *>(combo->model()))
            model->item(i)->setEnabled(!option.property("disabled").toBool());
        if (option.property("selected").toBool())
            selected = i;
    }
    while (combo->count() > count)
        combo->removeItem(combo->count() - 1);
    if (props.hasOwnProperty("value"))
        combo->setCurrentIndex(combo->findData(stringProp(props, "value")));
    else if (selected >= 0)
        combo->setCurrentIndex(selected);
    else if (previousIndex >= 0 && combo->findData(previous) >= 0)
        combo->setCurrentIndex(combo->findData(previous));
}
} // namespace

int QtHost::create_widget(const QString &kind, const QString &tag, const QJSValue &callback)
{
    QWidget *widget = nullptr;
    auto changed = [this, callback](const QString &value) {
        dispatch(callback, "input", value);
        dispatch(callback, "change", value);
    };
    if (kind == "box") {
        widget = new QWidget(&window_);
        widget->setAttribute(Qt::WA_StyledBackground);
        auto *box = new QBoxLayout(QBoxLayout::TopToBottom, widget);
        box->setContentsMargins(0, 0, 0, 0);
    } else if (kind == "text" || kind == "img") {
        auto *label = new QLabel(&window_);
        label->setTextFormat(Qt::PlainText);
        label->setAlignment(Qt::AlignCenter);
        label->setWordWrap(tag != "pre" && tag != "img");
        connect(label, &QLabel::linkActivated, label, &openLink);
        widget = label;
    } else if (kind == "button" || kind == "checkbox" || kind == "radio") {
        QAbstractButton *button;
        if (kind == "checkbox")
            button = new QCheckBox(&window_);
        else if (kind == "radio")
            button = new QRadioButton(&window_);
        else
            button = new QPushButton(&window_);
        button->setCursor(Qt::PointingHandCursor);
        connect(button, &QAbstractButton::clicked, button, [this, button, callback](bool checked) {
            const auto value = button->property("htmlValue").toString();
            const bool proceed = dispatch(callback, "click", value, checked);
            if (button->isCheckable()) {
                dispatch(callback, "input", value, checked);
                dispatch(callback, "change", value, checked);
            } else if (proceed && button->property("htmlTag") == "a") {
                openLink(button->property("href").toString());
            }
        });
        widget = button;
    } else if (kind == "input") {
        auto *edit = new QLineEdit(&window_);
        connect(edit, &QLineEdit::textEdited, edit, [this, callback](const QString &text) {
            dispatch(callback, "input", text);
        });
        connect(edit, &QLineEdit::editingFinished, edit, [this, edit, callback] {
            dispatch(callback, "change", edit->text());
        });
        widget = edit;
    } else if (kind == "textarea") {
        auto *edit = new QPlainTextEdit(&window_);
        connect(edit, &QPlainTextEdit::textChanged, edit, [edit, changed] { changed(edit->toPlainText()); });
        widget = edit;
    } else if (kind == "number") {
        auto *number = new QDoubleSpinBox(&window_);
        connect(number, &QDoubleSpinBox::valueChanged, number, [changed](double value) {
            changed(QString::number(value, 'g', 15));
        });
        widget = number;
    } else if (kind == "range") {
        auto *slider = new QSlider(Qt::Horizontal, &window_);
        connect(slider, &QSlider::valueChanged, slider, [changed](int value) { changed(QString::number(value)); });
        widget = slider;
    } else if (kind == "select") {
        auto *combo = new QComboBox(&window_);
        connect(combo, &QComboBox::currentIndexChanged, combo, [combo, changed] {
            changed(combo->currentData().toString());
        });
        widget = combo;
    } else if (kind == "progress") {
        widget = new QProgressBar(&window_);
    } else if (kind == "hr") {
        auto *line = new QFrame(&window_);
        line->setFrameShape(QFrame::HLine);
        widget = line;
    } else if (kind == "br") {
        widget = new QWidget(&window_);
        widget->setFixedHeight(1);
    } else {
        engine_.throwError(QStringLiteral("Unsupported Qt widget: ") + kind);
        return 0;
    }
    widget->setProperty("htmlTag", tag);
    new KeyEvents(widget, [this, widget, callback](const QString &type, const QKeyEvent &event) {
        const auto modifiers = event.modifiers();
        auto keyboard = engine_.newObject();
        keyboard.setProperty("key", keyboardKey(event));
        keyboard.setProperty("repeat", event.isAutoRepeat());
        keyboard.setProperty("shiftKey", modifiers.testFlag(Qt::ShiftModifier));
        keyboard.setProperty("ctrlKey", modifiers.testFlag(Qt::ControlModifier));
        keyboard.setProperty("altKey", modifiers.testFlag(Qt::AltModifier));
        keyboard.setProperty("metaKey", modifiers.testFlag(Qt::MetaModifier));
        const auto *button = qobject_cast<QAbstractButton *>(widget);
        return dispatch(callback, type, keyboardValue(widget), button && button->isChecked(), keyboard);
    });
    widgets_.insert(++nextId_, widget);
    return nextId_;
}

void QtHost::update_widget(int id, const QJSValue &props)
{
    auto *widget = widgetFor(id);
    if (!widget)
        return;
    // Model updates must not look like user edits or disturb the current cursor.
    const QSignalBlocker blocker(widget);
    const auto type = stringProp(props, "type");
    const auto classes = stringProp(props, "class").simplified().split(' ', Qt::SkipEmptyParts);
    const auto elementId = stringProp(props, "id");
    const bool restyle = widget->objectName() != elementId || widget->property("cssClasses").toStringList() != classes
        || widget->property("htmlType").toString() != type;
    widget->setObjectName(elementId);
    widget->setProperty("cssClasses", classes);
    widget->setProperty("htmlType", type);
    widget->setProperty("htmlHidden", props.property("hidden").toBool());
    widget->setProperty("htmlKeyDown", props.property("keydown").toBool());
    widget->setProperty("htmlKeyUp", props.property("keyup").toBool());
    widget->setEnabled(!props.property("disabled").toBool());
    widget->setToolTip(stringProp(props, "title"));
    widget->setAccessibleName(stringProp(props, "aria-label", stringProp(props, "alt")));
    const auto value = stringProp(props, "value");
    const bool hasValue = props.hasOwnProperty("value");
    const auto text = stringProp(props, "text");
    const bool topLeft = props.property("topLeft").toBool();

    if (stringProp(props, "kind") == "box") {
        auto *box = static_cast<QBoxLayout *>(widget->layout());
        box->setDirection(props.property("row").toBool() ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
        box->setSpacing(intProp(props, "gap", 8));
        // Use the assigned width so wrapping agrees with Qt's height-for-width calculation.
        box->setAlignment(topLeft ? Qt::AlignTop : Qt::Alignment{});
        box->invalidate();
    } else if (auto *label = qobject_cast<QLabel *>(widget)) {
        label->setAlignment(topLeft ? Qt::AlignLeft | Qt::AlignVCenter : Qt::AlignCenter);
        if (widget->property("htmlTag") == "img") {
            QPixmap image(stringProp(props, "src"));
            if (image.isNull()) {
                label->setText(stringProp(props, "alt"));
            } else {
                const auto width = intProp(props, "width", 0);
                const auto height = intProp(props, "height", 0);
                if (width > 0 && height > 0)
                    image = image.scaled(width, height, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                else if (width > 0)
                    image = image.scaledToWidth(width, Qt::SmoothTransformation);
                else if (height > 0)
                    image = image.scaledToHeight(height, Qt::SmoothTransformation);
                label->setPixmap(image);
            }
        } else {
            label->setTextFormat(props.property("rich").toBool() ? Qt::RichText : Qt::PlainText);
            label->setText(text);
        }
    } else if (auto *button = qobject_cast<QAbstractButton *>(widget)) {
        button->setText(QString(text).replace('&', "&&"));
        button->setProperty("href", stringProp(props, "href"));
        button->setProperty("htmlValue", value);
        if (auto *radio = qobject_cast<QRadioButton *>(button))
            updateRadioGroup(radio, stringProp(props, "name"), &window_);
        if (props.hasOwnProperty("checked"))
            button->setChecked(props.property("checked").toBool());
    } else if (auto *edit = qobject_cast<QLineEdit *>(widget)) {
        edit->setPlaceholderText(stringProp(props, "placeholder"));
        edit->setReadOnly(props.property("readonly").toBool());
        edit->setMaxLength(intProp(props, "maxlength", 32767));
        edit->setEchoMode(type == "password" ? QLineEdit::Password : QLineEdit::Normal);
        if (hasValue && edit->text() != value)
            edit->setText(value);
    } else if (auto *edit = qobject_cast<QPlainTextEdit *>(widget)) {
        edit->setPlaceholderText(stringProp(props, "placeholder"));
        edit->setReadOnly(props.property("readonly").toBool());
        if (hasValue && edit->toPlainText() != value)
            edit->setPlainText(value);
    } else if (auto *number = qobject_cast<QDoubleSpinBox *>(widget)) {
        const auto step = stringProp(props, "step", "1");
        number->setDecimals(step == "any" ? 6 : step.section('.', 1).size());
        number->setRange(stringProp(props, "min", "-1e12").toDouble(), stringProp(props, "max", "1e12").toDouble());
        number->setSingleStep(step == "any" ? 1 : step.toDouble());
        number->setReadOnly(props.property("readonly").toBool());
        if (hasValue)
            number->setValue(value.toDouble());
    } else if (auto *range = qobject_cast<QSlider *>(widget)) {
        range->setRange(intProp(props, "min", 0), intProp(props, "max", 100));
        range->setSingleStep(intProp(props, "step", 1));
        if (hasValue)
            range->setValue(value.toInt());
    } else if (auto *bar = qobject_cast<QProgressBar *>(widget)) {
        if (!hasValue && widget->property("htmlTag") == "progress") {
            bar->setRange(0, 0);
        } else {
            const double min = stringProp(props, "min", "0").toDouble();
            const double max = stringProp(props, "max", "1").toDouble();
            const double ratio = max > min ? (value.toDouble() - min) / (max - min) : 0;
            bar->setRange(0, 1000);
            bar->setValue(qRound(qBound(0., ratio, 1.) * 1000));
        }
    } else if (auto *combo = qobject_cast<QComboBox *>(widget)) {
        updateSelect(combo, props);
    }

    if (restyle && widget->testAttribute(Qt::WA_WState_Polished)) {
        widget->style()->unpolish(widget);
        widget->style()->polish(widget);
        widget->updateGeometry();
        widget->update();
    }
}
