#include "qt_host.hpp"

#include <QBoxLayout>
#include <QCheckBox>
#include <QComboBox>

#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QSaveFile>
#include <QSlider>
#include <QTemporaryDir>
#include <QTest>

namespace {
QString bundlePath(const QString &name)
{
    return QDir(QStringLiteral(TEST_FIXTURE_DIR)).filePath(name + QStringLiteral(".js"));
}

class Fixture {
public:
    // Static fixtures share their names with the QTest slots that drive them.
    explicit Fixture(const QString &path = bundlePath(QString::fromLatin1(QTest::currentTestFunction())))
        : host(path)
    {
        host.start();
        host.window().show();
    }

    template <typename T>
    T *find(const char *id)
    {
        return host.window().findChild<T *>(QString::fromLatin1(id));
    }

    QString text(const char *id)
    {
        const auto *label = find<QLabel>(id);
        return label ? label->text() : QString();
    }

    QtHost host;
};

class ReloadBundle {
public:
    bool publish(const QString &snapshot)
    {
        if (!dir_.isValid())
            return false;
        QFile source(bundlePath(QStringLiteral("hmr/") + snapshot));
        QSaveFile target(path());
        if (!source.open(QIODevice::ReadOnly) || !target.open(QIODevice::WriteOnly))
            return false;
        const auto code = source.readAll();
        return target.write(code) == code.size() && target.commit();
    }

    QString path() const { return dir_.filePath(QStringLiteral("app.js")); }

private:
    QTemporaryDir dir_;
};
} // namespace

class AppTest : public QObject {
    Q_OBJECT

private slots:
    void embeddedFixture()
    {
        QtHost host;
        host.start();
        auto &window = host.window();
        window.show();
        QTRY_VERIFY(window.findChild<QLabel *>());
        auto *label = window.findChild<QLabel *>();
        QCOMPARE(label->text(), QString("Fixture heading"));
        QCOMPARE(label->alignment(), Qt::AlignCenter);
        for (auto size : {QSize(640, 400), QSize(825, 503)}) {
            window.resize(size);
            QTRY_VERIFY((label->mapTo(&window, label->rect().center()) - window.rect().center()).manhattanLength() <= 2);
        }
    }

    void topLeftAlignment()
    {
        Fixture fixture;
        auto &window = fixture.host.window();
        QTRY_VERIFY(fixture.find<QLabel>("heading"));
        auto *heading = fixture.find<QLabel>("heading");
        QCOMPARE(heading->alignment(), Qt::AlignLeft | Qt::AlignVCenter);
        QCOMPARE(window.layout()->alignment(), Qt::AlignTop | Qt::AlignLeft);
        window.resize(900, 900);
        QTRY_COMPARE(heading->mapTo(&window, QPoint(0, 0)), window.layout()->contentsRect().topLeft());
    }

    void wrappedLabel()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QLabel>("message"));
        auto *label = fixture.find<QLabel>("message");
        for (int width : {900, 210}) {
            fixture.host.window().resize(width, 400);
            QTRY_VERIFY(label->height() >= label->heightForWidth(label->width()));
        }
    }

    void scopedStyle()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QLabel>("heading"));
        QCOMPARE(fixture.find<QLabel>("heading")->font().pixelSize(), 27);
    }

    void inputTypeStyle()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QLineEdit>("field"));
        QCOMPARE(fixture.find<QLineEdit>("field")->palette().color(QPalette::Text), QColor("#224477"));
    }

    void inputPlaceholder()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QLineEdit>("field"));
        QCOMPARE(fixture.find<QLineEdit>("field")->placeholderText(), "Name");
    }


    void plainText()
    {
        Fixture fixture;
        QTRY_COMPARE(fixture.text("result"), QString("Hello <Ada>!"));
        QCOMPARE(fixture.find<QLabel>("result")->textFormat(), Qt::PlainText);
    }

    void escapedRichText()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QLabel>("message"));
        auto *label = fixture.find<QLabel>("message");
        QCOMPARE(label->textFormat(), Qt::RichText);
        QVERIFY(label->text().contains("<b>bold</b>"));
        QVERIFY(label->text().contains("&lt;Ada&gt;"));
    }

    void inlineText()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QWidget>("greeting"));
        auto *greeting = fixture.find<QWidget>("greeting");
        QTRY_COMPARE(greeting->layout()->count(), 1);
        auto *label = greeting->findChild<QLabel *>();
        QVERIFY(label);
        QCOMPARE(label->text(), QString("Welcome <i>Ada</i>!"));
    }

    void events_data()
    {
        QTest::addColumn<QString>("action");
        for (const char *action : {"click", "keyboard", "checkbox", "select", "submit"})
            QTest::newRow(action) << QString::fromLatin1(action);
    }

    void events()
    {
        QFETCH(QString, action);
        Fixture fixture;

        if (action == "click") {
            QTRY_COMPARE(fixture.text("click-result"), QString("Count: 0"));
            auto *increment = fixture.find<QPushButton>("increment");
            QVERIFY(increment);
            QTest::mouseClick(increment, Qt::LeftButton);
            QTRY_COMPARE(fixture.text("click-result"), QString("Count: 1"));
        } else if (action == "keyboard") {
            QTRY_VERIFY(fixture.find<QLineEdit>("field"));
            auto *field = fixture.find<QLineEdit>("field");
            field->setFocus();
            QTRY_VERIFY(field->hasFocus());
            QTest::keyClicks(field, "Ada");
            QTRY_COMPARE(fixture.text("input-result"), QString("Hello Ada!"));
            QTest::keyClick(field, Qt::Key_Backspace);
            QCOMPARE(field->text(), QString("Ada"));
            QTest::keyPress(field, Qt::Key_Return, Qt::ControlModifier);
            QTRY_COMPARE(fixture.text("keydown-result"), QString("Enter:true:Ada"));
            QVERIFY(fixture.find<QLabel>("keyup-result"));
            QCOMPARE(fixture.text("keyup-result"), QString());
            QTest::keyRelease(field, Qt::Key_Return, Qt::ControlModifier);
            QTRY_COMPARE(fixture.text("keyup-result"), QString("Enter"));
        } else if (action == "checkbox") {
            QTRY_VERIFY(fixture.find<QCheckBox>("check"));
            auto *check = fixture.find<QCheckBox>("check");
            QVERIFY(check->isChecked());
            QTest::keyClick(check, Qt::Key_Space);
            QTRY_COMPARE(fixture.text("checkbox-result"), QString("Unchecked"));
        } else if (action == "select") {
            QTRY_VERIFY(fixture.find<QComboBox>("choice"));
            auto *select = fixture.find<QComboBox>("choice");
            QCOMPARE(select->currentText(), "Beta");
            QTest::keyClick(select, Qt::Key_Up);
            QTRY_COMPARE(fixture.text("select-result"), QString("Choice: a"));
        } else if (action == "submit") {
            QTRY_COMPARE(fixture.text("submit-result"), QString("Not submitted"));
            auto *submit = fixture.find<QPushButton>("submit");
            QVERIFY(submit);
            QTest::mouseClick(submit, Qt::LeftButton);
            QTRY_COMPARE(fixture.text("submit-result"), QString("Submitted"));
        } else {
            QFAIL("Unknown event action");
        }
        QVERIFY2(fixture.host.error().isEmpty(), qPrintable(fixture.host.error()));
    }

    void radioGroup()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QRadioButton>("right"));
        auto *left = fixture.find<QRadioButton>("left");
        auto *right = fixture.find<QRadioButton>("right");
        QVERIFY(left && left->isChecked());
        QTest::keyClick(right, Qt::Key_Space);
        QVERIFY(right->isChecked() && !left->isChecked());
    }


    void sliderProgress()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QProgressBar>("progress"));
        auto *slider = fixture.find<QSlider>("slider");
        auto *progress = fixture.find<QProgressBar>("progress");
        QVERIFY(slider);
        QCOMPARE(slider->value(), 25);
        QTest::keyClick(slider, Qt::Key_Right);
        QTRY_COMPARE(progress->value(), 260);
    }

    void readOnly()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QPlainTextEdit>("notes"));
        auto *notes = fixture.find<QPlainTextEdit>("notes");
        QVERIFY(notes->isReadOnly());
        QTest::keyClicks(notes, "Changed");
        QCOMPARE(notes->toPlainText(), "Notes");
    }

    void rowLayout()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QWidget>("row"));
        auto *row = qobject_cast<QBoxLayout *>(fixture.find<QWidget>("row")->layout());
        QVERIFY(row);
        QCOMPARE(row->direction(), QBoxLayout::LeftToRight);
    }

    void keyedReorder()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QLabel>("Two"));
        QPointer<QLabel> first = fixture.find<QLabel>("One");
        auto *items = fixture.find<QWidget>("items");
        auto *reverse = fixture.find<QPushButton>("reverse");
        QVERIFY(first && items && reverse);
        auto *layout = items->layout();
        QCOMPARE(layout->indexOf(first), 0);
        QTest::mouseClick(reverse, Qt::LeftButton);
        QTRY_COMPARE(layout->indexOf(first), 1);
    }

    void conditionalRemoval()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QLabel>("message"));
        QPointer<QLabel> old = fixture.find<QLabel>("message");
        auto *toggle = fixture.find<QPushButton>("toggle");
        QVERIFY(toggle);
        QTest::mouseClick(toggle, Qt::LeftButton);
        QTRY_VERIFY(old.isNull());
        QTest::mouseClick(toggle, Qt::LeftButton);
        QTRY_VERIFY(fixture.find<QLabel>("message"));
    }

    void disabledButton()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QPushButton>("target"));
        auto *target = fixture.find<QPushButton>("target");
        auto *toggle = fixture.find<QPushButton>("toggle");
        QVERIFY(toggle && target->isEnabled());
        QTest::mouseClick(toggle, Qt::LeftButton);
        QTRY_VERIFY(!target->isEnabled());
    }

    void disclosureToggle()
    {
        Fixture fixture;
        QTRY_VERIFY(fixture.find<QLabel>("extra"));
        auto *extra = fixture.find<QLabel>("extra");
        auto *toggle = fixture.find<QPushButton>("toggle");
        QVERIFY(toggle && !extra->isVisible());
        QTest::mouseClick(toggle, Qt::LeftButton);
        QTRY_VERIFY(extra->isVisible());
    }


    void hmrCss()
    {
        ReloadBundle bundle;
        QVERIFY(bundle.publish("css-before"));
        Fixture fixture(bundle.path());
        QTRY_COMPARE(fixture.text("count"), QString("Count: 0"));
        QPointer<QLabel> count = fixture.find<QLabel>("count");
        auto *increment = fixture.find<QPushButton>("increment");
        QVERIFY(count && increment);
        QCOMPARE(count->font().pixelSize(), 15);
        QTest::mouseClick(increment, Qt::LeftButton);
        QTRY_COMPARE(fixture.text("count"), QString("Count: 1"));
        QVERIFY(bundle.publish("css-after"));
        QTRY_VERIFY(count && count->font().pixelSize() == 23);
        QCOMPARE(count->text(), QString("Count: 1"));
    }

    void hmrComponent()
    {
        ReloadBundle bundle;
        QVERIFY(bundle.publish("child-before"));
        Fixture fixture(bundle.path());
        QTRY_COMPARE(fixture.text("greeting"), QString("Hello, Ada!"));
        QPointer<QPushButton> parent = fixture.find<QPushButton>("switch");
        QVERIFY(parent);
        QTest::mouseClick(parent, Qt::LeftButton);
        QTRY_COMPARE(fixture.text("greeting"), QString("Hello, Lin!"));
        QVERIFY(bundle.publish("child-after"));
        QTRY_COMPARE(fixture.text("greeting"), QString("Welcome, Lin!"));
        QVERIFY(bundle.publish("child-again"));
        QTRY_COMPARE(fixture.text("greeting"), QString("Hi, Lin!"));
        QVERIFY(parent && parent == fixture.find<QPushButton>("switch"));
        QTest::mouseClick(parent, Qt::LeftButton);
        QTRY_COMPARE(fixture.text("greeting"), QString("Hi, Ada!"));
    }

    void hmrShared()
    {
        ReloadBundle bundle;
        QVERIFY(bundle.publish("shared-before"));
        Fixture fixture(bundle.path());
        QTRY_COMPARE(fixture.text("message"), QString("Initial"));
        QPointer<QLabel> old = fixture.find<QLabel>("message");
        QVERIFY(old);
        QVERIFY(bundle.publish("shared-after"));
        QTRY_COMPARE(fixture.text("message"), QString("Updated"));
        QTRY_VERIFY(old.isNull());
        QVERIFY2(fixture.host.error().isEmpty(), qPrintable(fixture.host.error()));
    }
};

QTEST_MAIN(AppTest)
#include "qt_app_test.moc"
