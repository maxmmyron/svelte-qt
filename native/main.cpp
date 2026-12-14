#include "qt_host.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QTextStream>

#include <exception>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Native Qt Widgets rendered by Svelte"));
    parser.addHelpOption();

    parser.addOption({QStringLiteral("watch"), QStringLiteral("Load and watch a local development bundle."),
                      QStringLiteral("file")});
    parser.process(app);
    if (!parser.positionalArguments().isEmpty())
        parser.showHelp(1);

    try {
        QtHost host(parser.value(QStringLiteral("watch")));
        host.start();
        host.window().show();
        return app.exec();
    } catch (const std::exception &error) {
        QTextStream(stderr) << error.what() << '\n';
        return 1;
    }
}
