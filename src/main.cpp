#include <QApplication>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QMessageBox>
#include <QStyleFactory>
#include <QTranslator>
#include <QLibraryInfo>
#include <QDir>
#include <QLocale>
#include <QFile>
#include <QFont>
#include <QCoreApplication>

#ifndef _WIN32
#include <csignal>
#endif

#include "app/applicationcontext.h"
#include "storage/settingsstore.h"
#include "ui/mainwindow.h"
#include "ui/theme.h"

namespace {

/** Small generated app icon: a dark rounded square with a ">_" prompt. */
QIcon makeAppIcon()
{
    QPixmap pixmap(128, 128);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient gradient(0, 0, 0, 128);
    gradient.setColorAt(0.0, QColor(0x2d, 0x38, 0x4a));
    gradient.setColorAt(1.0, QColor(0x16, 0x1c, 0x26));
    painter.setBrush(gradient);
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(QRectF(4, 4, 120, 120), 26, 26);

    QFont font;
    font.setFamilies({QStringLiteral("DejaVu Sans Mono"),
                      QStringLiteral("Monospace")});
    font.setPixelSize(64);
    font.setBold(true);
    painter.setFont(font);
    painter.setPen(QColor(0x7a, 0xa2, 0xf7));
    painter.drawText(QRectF(18, 20, 92, 88), Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral(">"));
    painter.setPen(QColor(0x5c, 0xd6, 0x9a));
    painter.drawText(QRectF(48, 20, 70, 88), Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("_"));

    painter.end();
    return QIcon(pixmap);
}

} // namespace

int main(int argc, char *argv[])
{
#ifndef _WIN32
    // A remote process closing its PTY side must never terminate QTerm2.
    // Configure this process-wide once, instead of from a PtyProcess constructor.
    struct sigaction ignorePipe {};
    ignorePipe.sa_handler = SIG_IGN;
    sigemptyset(&ignorePipe.sa_mask);
    ignorePipe.sa_flags = 0;
    sigaction(SIGPIPE, &ignorePipe, nullptr);
#endif

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("QTerm2"));
    QApplication::setApplicationDisplayName(QStringLiteral("QTerm2"));
    QApplication::setOrganizationName(QStringLiteral("QTerm2"));
    QApplication::setOrganizationDomain(QStringLiteral("qterm2.local"));
    QApplication::setApplicationVersion(QStringLiteral("1.1.13"));
    QApplication::setDesktopFileName(QStringLiteral("QTerm2"));

    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    // macOS-like UI typography. On macOS the system font is used; on Linux we
    // fall back to common sans-serif fonts. TerminalWidget sets its own mono
    // font, so this only affects the chrome.
    QFont uiFont;
    uiFont.setFamilies({QStringLiteral(".AppleSystemUIFont"),
                        QStringLiteral("SF Pro Text"),
                        QStringLiteral("Helvetica Neue"),
                        QStringLiteral("Inter"),
                        QStringLiteral("Noto Sans"),
                        QStringLiteral("Cantarell"),
                        QStringLiteral("Sans Serif")});
#ifdef Q_OS_MAC
    uiFont.setPointSize(13);
#else
    uiFont.setPointSize(10);
#endif
    uiFont.setStyleHint(QFont::SansSerif);
    app.setFont(uiFont);

    qterm2::ApplicationContext context;
    QString error;
    if (!context.initialize(&error)) {
        QMessageBox::critical(nullptr, QObject::tr("QTerm2"),
                              QObject::tr("Could not start QTerm2:\n%1").arg(error));
        return 1;
    }

    // Load translation - English primary, Spanish secondary
    {
        QString lang = QLocale::system().name().left(2);
        if (context.settings())
            lang = context.settings()->value(QStringLiteral("ui/language"), lang).toString();
        // Default to English if not Spanish.  Store the effective language so
        // PreferencesDialog can show the real current value on reopen.
        if (lang != QStringLiteral("es"))
            lang = QStringLiteral("en");
        if (context.settings())
            context.settings()->setValue(QStringLiteral("ui/language"), lang);
        static QTranslator translator;
        bool loaded = false;
        if (lang == QStringLiteral("en")) {
            if (translator.load(QStringLiteral(":/translations/qterm2_en.qm"))) loaded = true;
            else if (translator.load(QStringLiteral(":/qterm2_en.qm"))) loaded = true;
            if (!loaded) {
                const QStringList candidates = {
                    QStringLiteral("translations/qterm2_en.qm"),
                    QCoreApplication::applicationDirPath() + QStringLiteral("/translations/qterm2_en.qm"),
                    QCoreApplication::applicationDirPath() + QStringLiteral("/../translations/qterm2_en.qm"),
                    QCoreApplication::applicationDirPath() + QStringLiteral("/../share/qterm2/translations/qterm2_en.qm"),
                };
                for (const auto &c : candidates) {
                    if (QFile::exists(c) && translator.load(c)) { loaded = true; break; }
                }
            }
        }
        if (loaded) app.installTranslator(&translator);
    }

    const bool dark = context.settings()
                          ->value(QStringLiteral("ui/darkTheme"), true)
                          .toBool();
    Theme::setCurrentMode(dark ? Theme::Mode::Dark : Theme::Mode::Light);
    Theme::apply(app);

    app.setWindowIcon(makeAppIcon());

    MainWindow window(&context);
    window.show();

    return app.exec();
}
