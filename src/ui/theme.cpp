#include "ui/theme.h"

#include <QApplication>
#include <QSettings>
#include <QVector>

#include <algorithm>
#include <cstring>

namespace Theme {

namespace {
Mode g_mode = Mode::Dark;
}

Mode currentMode()
{
    return g_mode;
}

void setCurrentMode(Mode mode)
{
    g_mode = mode;
    if (QApplication *app = qobject_cast<QApplication *>(QCoreApplication::instance())) {
        app->setPalette(applicationPalette(mode));
        app->setStyleSheet(styleSheet(mode));
    }
}

void apply(QApplication &app)
{
    app.setPalette(applicationPalette(g_mode));
    app.setStyleSheet(styleSheet(g_mode));
}

TerminalColors TerminalColors::dark()
{
    // macOS Terminal.app-inspired dark palette (no blur, solid background).
    TerminalColors c;
    c.background = QColor(0x1e, 0x1e, 0x1e);
    c.foreground = QColor(0xe6, 0xe6, 0xe6);
    c.cursor     = QColor(0x9a, 0x9a, 0x9a);
    c.selection  = QColor(0x3f, 0x63, 0x8b);
    const QColor p[16] = {
        QColor(0x00, 0x00, 0x00), QColor(0xc9, 0x1b, 0x00),
        QColor(0x00, 0xc2, 0x00), QColor(0xc7, 0xc4, 0x00),
        QColor(0x02, 0x25, 0xc7), QColor(0xca, 0x30, 0xc7),
        QColor(0x00, 0xc5, 0xc7), QColor(0xc7, 0xc7, 0xc7),
        QColor(0x68, 0x68, 0x68), QColor(0xff, 0x6e, 0x67),
        QColor(0x5f, 0xfa, 0x68), QColor(0xff, 0xfc, 0x67),
        QColor(0x68, 0x71, 0xff), QColor(0xff, 0x77, 0xff),
        QColor(0x60, 0xfd, 0xff), QColor(0xff, 0xff, 0xff),
    };
    for (int i = 0; i < 16; ++i)
        c.palette[i] = p[i];
    return c;
}

TerminalColors TerminalColors::light()
{
    TerminalColors c;
    c.background = QColor(0xff, 0xff, 0xff);
    c.foreground = QColor(0x1d, 0x1d, 0x1f);
    c.cursor     = QColor(0x4d, 0x4d, 0x4d);
    c.selection  = QColor(0xb3, 0xd7, 0xff);
    const QColor p[16] = {
        QColor(0x00, 0x00, 0x00), QColor(0xc4, 0x1a, 0x16),
        QColor(0x00, 0x74, 0x00), QColor(0x82, 0x6b, 0x00),
        QColor(0x00, 0x00, 0xc0), QColor(0xa9, 0x0d, 0x91),
        QColor(0x00, 0x6e, 0x7a), QColor(0xc7, 0xc7, 0xc7),
        QColor(0x67, 0x67, 0x67), QColor(0xd1, 0x2f, 0x1b),
        QColor(0x1a, 0x92, 0x1c), QColor(0xa3, 0x85, 0x00),
        QColor(0x1e, 0x45, 0xd0), QColor(0xc8, 0x2f, 0xa8),
        QColor(0x00, 0x8a, 0x9a), QColor(0xf2, 0xf2, 0xf2),
    };
    for (int i = 0; i < 16; ++i)
        c.palette[i] = p[i];
    return c;
}

TerminalColors TerminalColors::whiteOnBlack()
{
    TerminalColors c;
    c.background = QColor(0x00, 0x00, 0x00);
    c.foreground = QColor(0xff, 0xff, 0xff);
    c.cursor     = QColor(0xff, 0xff, 0xff);
    c.selection  = QColor(0x44, 0x44, 0x44);
    const QColor p[16] = {
        QColor(0x00, 0x00, 0x00), QColor(0xcd, 0x00, 0x00),
        QColor(0x00, 0xcd, 0x00), QColor(0xcd, 0xcd, 0x00),
        QColor(0x00, 0x00, 0xee), QColor(0xcd, 0x00, 0xcd),
        QColor(0x00, 0xcd, 0xcd), QColor(0xe5, 0xe5, 0xe5),
        QColor(0x7f, 0x7f, 0x7f), QColor(0xff, 0x00, 0x00),
        QColor(0x00, 0xff, 0x00), QColor(0xff, 0xff, 0x00),
        QColor(0x5c, 0x5c, 0xff), QColor(0xff, 0x00, 0xff),
        QColor(0x00, 0xff, 0xff), QColor(0xff, 0xff, 0xff),
    };
    for (int i = 0; i < 16; ++i)
        c.palette[i] = p[i];
    return c;
}

TerminalColors TerminalColors::greenOnBlack()
{
    TerminalColors c;
    c.background = QColor(0x00, 0x00, 0x00);
    c.foreground = QColor(0x00, 0xff, 0x00);
    c.cursor     = QColor(0x00, 0xff, 0x00);
    c.selection  = QColor(0x00, 0x55, 0x00);
    const QColor p[16] = {
        QColor(0x00, 0x00, 0x00), QColor(0x00, 0x88, 0x00),
        QColor(0x00, 0xff, 0x00), QColor(0x00, 0xcc, 0x00),
        QColor(0x00, 0x88, 0x00), QColor(0x00, 0xff, 0x00),
        QColor(0x00, 0xcc, 0x00), QColor(0x00, 0xee, 0x00),
        QColor(0x00, 0x55, 0x00), QColor(0x00, 0xaa, 0x00),
        QColor(0x00, 0xff, 0x00), QColor(0x00, 0xdd, 0x00),
        QColor(0x00, 0x99, 0x00), QColor(0x00, 0xff, 0x00),
        QColor(0x00, 0xee, 0x00), QColor(0x00, 0xff, 0x00),
    };
    for (int i = 0; i < 16; ++i)
        c.palette[i] = p[i];
    return c;
}

TerminalColors TerminalColors::forMode(Mode mode)
{
    return mode == Mode::Dark ? dark() : light();
}

QPalette applicationPalette(Mode mode)
{
    const bool dark = (mode == Mode::Dark);
    QPalette pal;
    if (dark) {
        // macOS dark system-like neutrals.
        pal.setColor(QPalette::Window,          QColor(0x2c, 0x2c, 0x2e));
        pal.setColor(QPalette::WindowText,      QColor(0xeb, 0xeb, 0xf5));
        pal.setColor(QPalette::Base,            QColor(0x1e, 0x1e, 0x1e));
        pal.setColor(QPalette::AlternateBase,   QColor(0x32, 0x32, 0x34));
        pal.setColor(QPalette::ToolTipBase,     QColor(0x3a, 0x3a, 0x3c));
        pal.setColor(QPalette::ToolTipText,     QColor(0xeb, 0xeb, 0xf5));
        pal.setColor(QPalette::Text,            QColor(0xeb, 0xeb, 0xf5));
        pal.setColor(QPalette::Button,          QColor(0x3a, 0x3a, 0x3c));
        pal.setColor(QPalette::ButtonText,      QColor(0xeb, 0xeb, 0xf5));
        pal.setColor(QPalette::BrightText,      Qt::white);
        pal.setColor(QPalette::Link,            QColor(0x0a, 0x84, 0xff));
        pal.setColor(QPalette::Highlight,       QColor(0x0a, 0x84, 0xff));
        pal.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
        pal.setColor(QPalette::PlaceholderText, QColor(0x98, 0x98, 0x9f));
        pal.setColor(QPalette::Mid,             QColor(0x48, 0x48, 0x4a));
        pal.setColor(QPalette::Dark,            QColor(0x1c, 0x1c, 0x1e));
        pal.setColor(QPalette::Light,           QColor(0x63, 0x63, 0x66));
    } else {
        pal.setColor(QPalette::Window,          QColor(0xf5, 0xf5, 0xf7));
        pal.setColor(QPalette::WindowText,      QColor(0x1d, 0x1d, 0x1f));
        pal.setColor(QPalette::Base,            QColor(0xff, 0xff, 0xff));
        pal.setColor(QPalette::AlternateBase,   QColor(0xf2, 0xf2, 0xf7));
        pal.setColor(QPalette::ToolTipBase,     QColor(0xff, 0xff, 0xff));
        pal.setColor(QPalette::ToolTipText,     QColor(0x1d, 0x1d, 0x1f));
        pal.setColor(QPalette::Text,            QColor(0x1d, 0x1d, 0x1f));
        pal.setColor(QPalette::Button,          QColor(0xff, 0xff, 0xff));
        pal.setColor(QPalette::ButtonText,      QColor(0x1d, 0x1d, 0x1f));
        pal.setColor(QPalette::BrightText,      Qt::black);
        pal.setColor(QPalette::Link,            QColor(0x00, 0x64, 0xe0));
        pal.setColor(QPalette::Highlight,       QColor(0x00, 0x7a, 0xff));
        pal.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
        pal.setColor(QPalette::PlaceholderText, QColor(0x8e, 0x8e, 0x93));
        pal.setColor(QPalette::Mid,             QColor(0xd1, 0xd1, 0xd6));
        pal.setColor(QPalette::Dark,            QColor(0xe5, 0xe5, 0xea));
        pal.setColor(QPalette::Light,           QColor(0xff, 0xff, 0xff));
    }
    return pal;
}

QString styleSheet(Mode mode)
{
    const bool dark = (mode == Mode::Dark);
    struct Token { const char *key; QString value; };
    const QVector<Token> tokens = {
        { "BG",        dark ? "#2c2c2e" : "#f5f5f7" },
        { "BGDEEP",    dark ? "#1f1f21" : "#ececee" },
        { "PANEL",     dark ? "#323234" : "#ffffff" },
        { "PANELALT",  dark ? "#3a3a3c" : "#ffffff" },
        { "BORDER",    dark ? "#4a4a4c" : "#d1d1d6" },
        { "BORDERSUB", dark ? "#3d3d3f" : "#e5e5ea" },
        { "TEXT",      dark ? "#f2f2f7" : "#1d1d1f" },
        { "TEXTDIM",   dark ? "#aeaeb2" : "#6e6e73" },
        { "ACCENT",    dark ? "#0a84ff" : "#007aff" },
        { "ACCENTDIM", dark ? "#2d4f73" : "#dcebff" },
        { "HOVER",     dark ? "#3f3f42" : "#e9e9ec" },
        { "ACCENTHI",  dark ? "#409cff" : "#0062cc" },
        { "INPUT",     dark ? "#1c1c1e" : "#ffffff" },
        { "TABBAR",    dark ? "#262628" : "#e9e9eb" },
        { "TABSEL",    dark ? "#3a3a3c" : "#ffffff" },
    };

    QString s = QStringLiteral(R"(
QMainWindow, QDialog { background: @BG; color: @TEXT; }
QWidget { color: @TEXT; font-size: 13px; }
QToolTip { background: @PANEL; color: @TEXT; border: 1px solid @BORDER; padding: 5px 8px; border-radius: 6px; }

QMenuBar { background: @BG; color: @TEXT; border: none; border-bottom: 1px solid @BORDERSUB; padding: 3px 6px; }
QMenuBar::item { background: transparent; padding: 5px 10px; border-radius: 6px; margin: 1px 2px; }
QMenuBar::item:selected { background: @HOVER; }
QMenuBar::item:pressed { background: @ACCENT; color: #ffffff; }

QMenu { background: @PANEL; color: @TEXT; border: 1px solid @BORDER; border-radius: 8px; padding: 6px; }
QMenu::item { padding: 6px 28px 6px 18px; border-radius: 5px; margin: 1px 2px; }
QMenu::item:selected { background: @ACCENT; color: #ffffff; }
QMenu::item:disabled { color: @TEXTDIM; }
QMenu::separator { height: 1px; background: @BORDERSUB; margin: 6px 10px; }
QMenu::icon { padding-left: 8px; }

QToolBar { background: @BG; border: none; border-bottom: 1px solid @BORDERSUB; spacing: 4px; padding: 6px 10px; }
QToolBar::separator { width: 1px; background: @BORDERSUB; margin: 4px 8px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 6px; padding: 4px 10px; color: @TEXT; }
QToolButton:hover { background: @HOVER; border-color: @BORDERSUB; }
QToolButton:pressed { background: @ACCENTDIM; }
QToolButton:checked { background: @ACCENTDIM; color: @ACCENT; border-color: @ACCENT; }
QToolButton#SidebarIconButton { padding: 2px; border-radius: 6px; color: @TEXTDIM; font-weight: 600; }
QToolButton#SidebarIconButton:hover { background: @HOVER; color: @TEXT; border-color: transparent; }
QToolButton#SidebarIconButton:pressed { background: @ACCENTDIM; color: @TEXT; }

QStatusBar { background: @BG; color: @TEXTDIM; border-top: 1px solid @BORDERSUB; padding: 2px 6px; }
QStatusBar::item { border: none; }
QStatusBar QLabel { color: @TEXTDIM; font-size: 12px; padding: 2px 4px; }

QLineEdit { background: @INPUT; color: @TEXT; border: 1px solid @BORDER; border-radius: 6px;
            padding: 7px 10px; selection-background-color: @ACCENT; selection-color: #ffffff; }
QLineEdit:focus { border: 1px solid @ACCENT; }
QPlainTextEdit, QTextEdit { background: @INPUT; color: @TEXT; border: 1px solid @BORDER; border-radius: 6px; padding: 4px; selection-background-color: @ACCENT; selection-color: #ffffff; }
QComboBox { background: @INPUT; color: @TEXT; border: 1px solid @BORDER; border-radius: 6px; padding: 6px 10px; min-height: 20px; }
QComboBox:hover { border: 1px solid @TEXTDIM; }
QComboBox:focus { border: 1px solid @ACCENT; }
QComboBox::drop-down { border: none; width: 24px; subcontrol-origin: padding; subcontrol-position: top right; }
QComboBox QAbstractItemView { background: @PANEL; color: @TEXT; border: 1px solid @BORDER; border-radius: 6px;
    selection-background-color: @ACCENT; selection-color: #ffffff; outline: none; padding: 4px; }
QSpinBox { background: @INPUT; color: @TEXT; border: 1px solid @BORDER; border-radius: 6px; padding: 5px 8px; }
QSpinBox:focus { border: 1px solid @ACCENT; }

QCheckBox { spacing: 8px; color: @TEXT; }
QCheckBox::indicator { width: 16px; height: 16px; border: 1px solid @BORDER; border-radius: 4px; background: @INPUT; }
QCheckBox::indicator:hover { border-color: @TEXTDIM; }
QCheckBox::indicator:checked { background: @ACCENT; border-color: @ACCENT; }

QGroupBox { border: 1px solid @BORDERSUB; border-radius: 8px; margin-top: 14px; padding: 14px 10px 10px 10px; font-weight: 600; }
QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; color: @TEXTDIM; background: @BG; }

QPushButton { background: @PANEL; color: @TEXT; border: 1px solid @BORDER; border-radius: 6px; padding: 6px 16px; min-height: 20px; }
QPushButton:hover { background: @HOVER; }
QPushButton:pressed { background: @ACCENTDIM; }
QPushButton:default { background: @ACCENT; color: #ffffff; border: 1px solid @ACCENT; font-weight: 600; }
QPushButton:default:hover { background: @ACCENTHI; border-color: @ACCENTHI; }
QPushButton:default:pressed { background: @ACCENT; }
QPushButton:disabled { color: @TEXTDIM; background: @BGDEEP; border-color: @BORDERSUB; }

QTabWidget::pane { border: none; border-top: 1px solid @BORDERSUB; background: @BGDEEP; top: -1px; }
QTabBar { background: @TABBAR; qproperty-drawBase: 0; border-bottom: 1px solid @BORDERSUB; }
QTabBar::tab { background: transparent; color: @TEXTDIM; border: 1px solid transparent; border-bottom: none;
               padding: 6px 14px; margin: 5px 1px 0 1px; border-top-left-radius: 6px; border-top-right-radius: 6px;
               min-width: 88px; }
QTabBar::tab:hover { background: @HOVER; color: @TEXT; }
QTabBar::tab:selected { background: @TABSEL; color: @TEXT; border-color: @BORDERSUB; margin-bottom: -1px; padding-bottom: 7px; }
QTabBar QToolButton { background: transparent; border: none; border-radius: 6px; padding: 4px 8px; margin: 4px 6px 2px 2px; color: @TEXTDIM; }
QTabBar QToolButton:hover { background: @HOVER; color: @TEXT; }
QTabBar QToolButton:pressed { background: @ACCENTDIM; }

QSplitter::handle { background: @BORDERSUB; }
QSplitter::handle:horizontal { width: 1px; }
QSplitter::handle:vertical { height: 1px; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: @BORDER; min-height: 28px; border-radius: 5px; }
QScrollBar::handle:vertical:hover { background: @TEXTDIM; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; width: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle:horizontal { background: @BORDER; min-width: 28px; border-radius: 5px; }
QScrollBar::handle:horizontal:hover { background: @TEXTDIM; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { height: 0; width: 0; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }

QTreeWidget { background: transparent; color: @TEXT; border: none; outline: none; }
QTreeWidget::item { padding: 6px 4px; border-radius: 6px; margin: 1px 4px; }
QTreeWidget::item:hover { background: @HOVER; }
QTreeWidget::item:selected { background: @ACCENT; color: #ffffff; }
QTreeWidget::branch { background: transparent; }

QHeaderView::section { background: @PANEL; color: @TEXTDIM; border: none; border-bottom: 1px solid @BORDERSUB; padding: 6px 8px; font-weight: 600; }

QLabel#SidebarTitle { color: @TEXTDIM; font-size: 11px; font-weight: 700; letter-spacing: 0.5px; }
QLabel#Hint { color: @TEXTDIM; }
QLabel#Link { color: @ACCENT; }
QLabel#Brand { color: @TEXT; font-weight: 700; }

QWidget#Sidebar { background: @PANEL; border-right: 1px solid @BORDERSUB; }
QFrame#SearchBar { background: @BG; border-bottom: 1px solid @BORDERSUB; }
QWidget#Welcome { background: @BG; }
QToolButton#SidebarAction { background: @PANELALT; border: 1px solid @BORDER; border-radius: 6px;
                            padding: 5px 8px; color: @TEXT; }
QToolButton#SidebarAction:hover { background: @HOVER; }
QToolButton#SidebarPrimary { background: @ACCENT; border: 1px solid @ACCENT; border-radius: 6px;
                             padding: 5px 8px; color: #ffffff; font-weight: 600; }
QToolButton#SidebarPrimary:hover { background: @ACCENTHI; border-color: @ACCENTHI; }
QFrame#TopBar { background: @BG; border-bottom: 1px solid @BORDERSUB; }
QWidget#TerminalHost { background: @BGDEEP; }
QLabel#PaneBadge { background: @ACCENTDIM; color: @ACCENT; border-radius: 4px; padding: 2px 6px; font-size: 10px; }
QWidget#PaneHeader { background: @BG; border-bottom: 1px solid @BORDERSUB; }
QDialog QLabel { color: @TEXT; }
)");

    // Placeholders are written as "@KEY" in the template above. Replace the
    // longest keys first so "@ACCENT" cannot damage "@ACCENTDIM"/"@ACCENTHI".
    QVector<Token> ordered = tokens;
    std::sort(ordered.begin(), ordered.end(), [](const Token &a, const Token &b) {
        return std::strlen(a.key) > std::strlen(b.key);
    });
    for (const Token &t : ordered)
        s.replace(QLatin1Char('@') + QLatin1String(t.key), t.value);
    return s;
}

} // namespace Theme
