#include "ui/sidebar.h"

using qterm2::SessionStore;

#include "domain/session.h"
#include "sessions/sessionstore.h"
#include "ui/theme.h"
#include "ui/sessiondialog.h"
#include "ui/mainwindow.h"
#include "app/applicationcontext.h"

#include <QApplication>
#include <QDateTime>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

enum Roles {
    SessionIdRole = Qt::UserRole + 1,
    GroupRole,
    TargetRole,
    ColorRole,
    TypeRole,
    IsGroupRole,
};

class SidebarDelegate : public QStyledItemDelegate
{
public:
    explicit SidebarDelegate(QObject *parent = nullptr) : QStyledItemDelegate(parent) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        if (index.data(IsGroupRole).toBool())
            return QSize(option.rect.width(), 30);
        return QSize(option.rect.width(), 46);
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);

        const bool group = index.data(IsGroupRole).toBool();
        const bool selected = option.state & QStyle::State_Selected;
        const bool hovered = option.state & QStyle::State_MouseOver;
        const bool dark = Theme::currentMode() == Theme::Mode::Dark;

        // macOS-like source list colors (solid, no blur).
        const QColor text    = dark ? QColor(0xf2, 0xf2, 0xf7) : QColor(0x1d, 0x1d, 0x1f);
        const QColor dim     = dark ? QColor(0xae, 0xae, 0xb2) : QColor(0x6e, 0x6e, 0x73);
        const QColor accent  = dark ? QColor(0x0a, 0x84, 0xff) : QColor(0x00, 0x7a, 0xff);
        const QColor hoverBg = dark ? QColor(0x3f, 0x3f, 0x42) : QColor(0xe9, 0xe9, 0xec);

        const QRect r = option.rect.adjusted(6, 2, -6, -2);

        if (group) {
            QFont f = option.font;
            f.setPointSize(8);
            f.setBold(true);
            f.setLetterSpacing(QFont::AbsoluteSpacing, 0.9);
            p->setFont(f);
            p->setPen(dim);
            // macOS source-list section labels: small, muted, not forced uppercase.
            p->drawText(r.adjusted(6, 6, -18, -4),
                        Qt::AlignLeft | Qt::AlignVCenter,
                        index.data(Qt::DisplayRole).toString());

            if (index.model()->hasChildren(index)) {
                const QTreeView *view = qobject_cast<const QTreeView *>(option.widget);
                const bool expanded = view ? view->isExpanded(index) : true;
                p->setPen(dim);
                p->drawText(r.adjusted(0, 5, -6, -5),
                            Qt::AlignRight | Qt::AlignVCenter,
                            expanded ? QStringLiteral("\u25be") : QStringLiteral("\u25b8"));
            }
            p->restore();
            return;
        }

        if (selected || hovered) {
            p->setPen(Qt::NoPen);
            p->setBrush(selected ? accent : hoverBg);
            p->drawRoundedRect(r, 6, 6);
        }

        const QColor dot(index.data(ColorRole).toString());
        if (dot.isValid()) {
            p->setPen(Qt::NoPen);
            p->setBrush(dot);
            p->drawEllipse(QPointF(r.left() + 13, r.top() + 15), 4.0, 4.0);
        }

        QFont nameFont = option.font;
        nameFont.setPointSize(10);
        nameFont.setWeight(QFont::DemiBold);
        p->setFont(nameFont);
        p->setPen(selected ? QColor(Qt::white) : text);
        const QRect nameRect(r.left() + 25, r.top() + 5, r.width() - 33, 18);
        const QString name = index.data(Qt::DisplayRole).toString();
        p->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetrics(nameFont).elidedText(name, Qt::ElideRight, nameRect.width()));

        QFont targetFont = option.font;
        targetFont.setPointSize(8);
        p->setFont(targetFont);
        p->setPen(selected ? QColor(255, 255, 255, 200) : dim);
        const QString target = index.data(TargetRole).toString();
        const QRect targetRect(r.left() + 25, r.top() + 23, r.width() - 33, 15);
        p->drawText(targetRect, Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetrics(targetFont).elidedText(target, Qt::ElideRight, targetRect.width()));

        const bool local = index.data(TypeRole).toInt() == int(Session::Type::Local);
        if (local) {
            p->setPen(QColor(selected ? QColor(255, 255, 255, 180) : dim));
            QFont badge = option.font;
            badge.setPointSize(7);
            badge.setBold(true);
            p->setFont(badge);
            p->drawText(r.adjusted(0, 4, -8, 0), Qt::AlignRight | Qt::AlignTop,
                        QStringLiteral("LOCAL"));
        }

        p->restore();
    }
};

} // namespace

Sidebar::Sidebar(SessionStore *store, QWidget *parent)
    : QWidget(parent)
    , m_store(store)
{
    setObjectName(QStringLiteral("Sidebar"));
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumWidth(210);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 12, 10, 10);
    layout->setSpacing(8);

    auto *header = new QHBoxLayout;
    header->setContentsMargins(2, 0, 0, 0);
    auto *title = new QLabel(tr("SESSIONS"), this);
    title->setObjectName(QStringLiteral("SidebarTitle"));
    header->addWidget(title);
    header->addStretch(1);

    auto *addButton = new QToolButton(this);
    addButton->setObjectName(QStringLiteral("SidebarIconButton"));
    addButton->setText(QStringLiteral("+"));
    addButton->setToolTip(tr("Add connection or local terminal"));
    addButton->setPopupMode(QToolButton::InstantPopup);
    addButton->setAutoRaise(true);
    addButton->setFixedSize(26, 24);
    auto *addMenu = new QMenu(addButton);
    // Sidebar "+" menu: local terminal or a new remote connection (SSH/Telnet).
    QAction *localAction = addMenu->addAction(tr("New terminal"));
    auto *connMenu = addMenu->addMenu(tr("New connection"));
    QAction *sshAction = connMenu->addAction(tr("SSH"));
    QAction *telnetAction = connMenu->addAction(tr("Telnet"));
    addButton->setMenu(addMenu);
    header->addWidget(addButton);

    auto *hideButton = new QToolButton(this);
    hideButton->setObjectName(QStringLiteral("SidebarIconButton"));
    hideButton->setText(QStringLiteral("\u2039"));
    hideButton->setToolTip(tr("Hide sessions panel (Ctrl+B)"));
    hideButton->setAutoRaise(true);
    hideButton->setFixedSize(26, 24);
    header->addWidget(hideButton);
    layout->addLayout(header);

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(tr("Search server, user…"));
    m_filter->setClearButtonEnabled(true);
    layout->addWidget(m_filter);

    m_tree = new QTreeWidget(this);
    m_tree->setHeaderHidden(true);
    m_tree->setColumnCount(1);
    m_tree->setIndentation(8);
    m_tree->setRootIsDecorated(false);
    m_tree->setUniformRowHeights(false);
    m_tree->setMouseTracking(true);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setItemDelegate(new SidebarDelegate(m_tree));
    m_tree->setFrameShape(QFrame::NoFrame);
    layout->addWidget(m_tree, 1);

    auto *footer = new QHBoxLayout;
    footer->setSpacing(6);
    m_count = new QLabel(this);
    m_count->setObjectName(QStringLiteral("Hint"));
    footer->addWidget(m_count, 1);
    layout->addLayout(footer);

    connect(m_filter, &QLineEdit::textChanged, this, [this] { updateFilter(); });
    connect(hideButton, &QToolButton::clicked, this, &Sidebar::hideRequested);
    connect(addButton->menu(), &QMenu::triggered, this, [this, sshAction, localAction, telnetAction](QAction *a) {
        if (a == sshAction)
            emit newSshRequested();
        else if (a == localAction)
            emit newLocalRequested();
        else if (a == telnetAction) {
            if (auto *mw = qobject_cast<MainWindow*>(window())) {
                Session s = Session::makeLocal();
                s.type = Session::Type::Telnet;
                s.name = tr("Telnet");
                s.port = 23;
                SessionDialog dlg(s, m_store ? m_store->groups() : QStringList(), mw);
                if (dlg.exec() == QDialog::Accepted && m_store) {
                    Session result = dlg.resultSession();
                    if (m_store->addSession(result))
                        emit connectRequested(result.id);
                }
            }
        }
    });

    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
        if (!item)
            return;
        if (item->data(0, IsGroupRole).toBool()) {
            item->setExpanded(!item->isExpanded());
            return;
        }
        const QString id = item->data(0, SessionIdRole).toString();
        if (!id.isEmpty())
            emit connectRequested(id);
    });
    connect(m_tree, &QTreeWidget::currentItemChanged, this,
            [this](QTreeWidgetItem *current, QTreeWidgetItem *) {
        if (!current)
            return;
        if (!current->data(0, IsGroupRole).toBool())
            m_selectedId = current->data(0, SessionIdRole).toString();
    });
    connect(m_tree, &QTreeWidget::customContextMenuRequested,
            this, &Sidebar::showContextMenu);

    if (m_store)
        connect(m_store, &SessionStore::changed, this, &Sidebar::refresh);

    refresh();
}

void Sidebar::refresh()
{
    m_expandedGroups.clear();
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem *item = m_tree->topLevelItem(i);
        if (item->isExpanded())
            m_expandedGroups.insert(item->text(0).section(QStringLiteral("  ·"), 0, 0));
    }

    const QString keep = m_selectedId;
    buildTree();
    if (!keep.isEmpty())
        selectSession(keep);
    updateFilter();
}

QTreeWidgetItem *Sidebar::itemForSession(const QString &id) const
{
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem *group = m_tree->topLevelItem(i);
        for (int j = 0; j < group->childCount(); ++j) {
            QTreeWidgetItem *child = group->child(j);
            if (child->data(0, SessionIdRole).toString() == id)
                return child;
        }
    }
    return nullptr;
}

void Sidebar::buildTree()
{
    m_tree->clear();
    if (!m_store)
        return;

    QVector<Session> sessions = m_store->sessions();
    std::sort(sessions.begin(), sessions.end(), [](const Session &a, const Session &b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });

    const auto groupNameFor = [](const Session &s) {
        return s.group.trimmed().isEmpty() ? QStringLiteral("Servers")
                                           : s.group.trimmed();
    };

    const auto addSession = [this](QTreeWidgetItem *parent, const Session &s,
                                   const QString &groupName) {
        auto *item = new QTreeWidgetItem(parent);
        item->setText(0, s.name);
        item->setData(0, SessionIdRole, s.id);
        item->setData(0, GroupRole, groupName);
        item->setData(0, TypeRole, int(s.type));
        item->setData(0, ColorRole, Session::colorForTag(s.colorTag));
        item->setData(0, TargetRole,
                      s.isLocal() ? tr("Local terminal") : s.displayTarget());
        item->setToolTip(0, QStringLiteral("%1\n%2\nAuthentication: %3")
                                .arg(s.name,  s.isLocal() ? s.shell : s.displayTarget(),
                                     s.isLocal() ? tr("—") : Session::authName(s.auth)));
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    };

    const auto addGroup = [this, &addSession](const QString &title,
                                              const QVector<Session> &list) {
        if (list.isEmpty())
            return;

        auto *groupItem = new QTreeWidgetItem(m_tree);
        groupItem->setText(0, QStringLiteral("%1  · %2").arg(title).arg(list.size()));
        groupItem->setData(0, IsGroupRole, true);
        groupItem->setFlags(Qt::ItemIsEnabled);
        QFont gf = groupItem->font(0);
        gf.setBold(true);
        groupItem->setFont(0, gf);
        groupItem->setFirstColumnSpanned(true);

        for (const Session &s : list)
            addSession(groupItem, s, s.group.trimmed().isEmpty()
                                         ? QStringLiteral("Servers")
                                         : s.group.trimmed());

        const bool expand = m_expandedGroups.isEmpty()
                            || m_expandedGroups.contains(title)
                            || title == QLatin1String("Favorites")
                            || title == QLatin1String("Recent")
                            || title == QLatin1String("Servers")
                            || title == QLatin1String("Local");
        groupItem->setExpanded(expand);
    };

    QVector<Session> favorites;
    for (const Session &s : sessions) {
        if (s.favorite)
            favorites.append(s);
    }
    addGroup(tr("Favorites"), favorites);

    QVector<Session> recents;
    for (const Session &s : sessions) {
        if (s.lastUsedAt.isValid())
            recents.append(s);
    }
    std::sort(recents.begin(), recents.end(), [](const Session &a, const Session &b) {
        return a.lastUsedAt > b.lastUsedAt;
    });
    if (recents.size() > 15)
        recents.resize(15);
    addGroup(tr("Recent"), recents);

    QStringList groups;
    for (const Session &s : sessions) {
        const QString g = groupNameFor(s);
        if (!groups.contains(g))
            groups.append(g);
    }
    std::sort(groups.begin(), groups.end(), [](const QString &a, const QString &b) {
        if (a == QLatin1String("Local")) return true;
        if (b == QLatin1String("Local")) return false;
        if (a == QLatin1String("Servers")) return true;
        if (b == QLatin1String("Servers")) return false;
        return a.localeAwareCompare(b) < 0;
    });

    for (const QString &groupName : groups) {
        QVector<Session> members;
        for (const Session &s : sessions) {
            if (groupNameFor(s) == groupName)
                members.append(s);
        }
        addGroup(groupName, members);
    }

    updateCount();
}

void Sidebar::updateFilter()
{
    const QString needle = m_filter ? m_filter->text().trimmed() : QString();

    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem *group = m_tree->topLevelItem(i);
        bool anyVisible = false;
        for (int j = 0; j < group->childCount(); ++j) {
            QTreeWidgetItem *child = group->child(j);
            const bool matches = needle.isEmpty()
                                 || child->text(0).contains(needle, Qt::CaseInsensitive)
                                 || child->data(0, TargetRole).toString().contains(needle, Qt::CaseInsensitive)
                                 || child->data(0, GroupRole).toString().contains(needle, Qt::CaseInsensitive);
            child->setHidden(!matches);
            anyVisible = anyVisible || matches;
        }
        if (group->childCount() == 0)
            anyVisible = needle.isEmpty();
        group->setHidden(!anyVisible);
        if (!needle.isEmpty() && anyVisible)
            group->setExpanded(true);
    }
}

void Sidebar::updateCount()
{
    if (!m_store) {
        m_count->setText(QString());
        return;
    }
    int servers = 0;
    int locals = 0;
    for (const Session &s : m_store->sessions())
        (s.isLocal() ? locals : servers)++;
    m_count->setText(tr("%1 servers · %2 local").arg(servers).arg(locals));
}

void Sidebar::selectSession(const QString &id)
{
    QTreeWidgetItem *item = itemForSession(id);
    if (!item)
        return;
    m_selectedId = id;
    if (item->parent())
        item->parent()->setExpanded(true);
    m_tree->setCurrentItem(item);
    m_tree->scrollToItem(item);
}

void Sidebar::showContextMenu(const QPoint &pos)
{
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    if (!item || item->data(0, IsGroupRole).toBool()) {
        QMenu menu(this);
        auto *connMenu = menu.addMenu(tr("New connection"));
        connMenu->addAction(tr("SSH"), this, &Sidebar::newSshRequested);
        connMenu->addAction(tr("Telnet"), this, &Sidebar::newTelnetRequested);
        menu.addAction(tr("New terminal"), this, &Sidebar::newLocalRequested);
        menu.exec(m_tree->viewport()->mapToGlobal(pos));
        return;
    }

    const QString id = item->data(0, SessionIdRole).toString();
    if (!m_store || !m_store->contains(id))
        return;
    const Session s = m_store->sessionById(id);
    const QString groupName = item->parent() ? item->parent()->text(0).split("  ·").first() : QString();

    QMenu menu(this);
    QAction *connectAction = menu.addAction(tr("Connect"));
    QAction *editAction = menu.addAction(tr("Edit…"));
    QAction *favoriteAction = menu.addAction(
        s.favorite ? tr("Remove from favorites") : tr("Add to favorites"));
    QAction *duplicateAction = menu.addAction(tr("Duplicate"));
    menu.addSeparator();
    QAction *keyAction = nullptr;
    QAction *copyCommandAction = nullptr;
    if (!s.isLocal()) {
        keyAction = menu.addAction(tr("Install public key on server…"));
        copyCommandAction = menu.addAction(tr("Copy SSH command"));
        menu.addSeparator();
    }
    if (groupName == tr("Recent") || groupName == QStringLiteral("Recent")) {
        QAction *removeFromRecent = menu.addAction(tr("Remove from recent"));
        QAction *chosen2 = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (!chosen2)
            return;
        if (chosen2 == connectAction)        emit connectRequested(id);
        else if (chosen2 == editAction)      emit editRequested(id);
        else if (chosen2 == favoriteAction)  emit favoriteToggleRequested(id);
        else if (chosen2 == duplicateAction) emit duplicateRequested(id);
        else if (chosen2 == keyAction)       emit installKeyRequested(id);
        else if (chosen2 == copyCommandAction) emit copyCommandRequested(id);
        else if (chosen2 == removeFromRecent && m_store) {
            Session sess = m_store->sessionById(id);
            sess.lastUsedAt = QDateTime();
            m_store->updateSession(sess);
            return;
        }
        return;
    }
    QAction *deleteAction = menu.addAction(tr("Delete…"));

    QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
    if (!chosen)
        return;
    if (chosen == connectAction)        emit connectRequested(id);
    else if (chosen == editAction)      emit editRequested(id);
    else if (chosen == favoriteAction)  emit favoriteToggleRequested(id);
    else if (chosen == duplicateAction) emit duplicateRequested(id);
    else if (chosen == keyAction)       emit installKeyRequested(id);
    else if (chosen == copyCommandAction) emit copyCommandRequested(id);
    else if (chosen == deleteAction)    emit deleteRequested(id);
}

void Sidebar::repaintItems()
{
    m_tree->viewport()->update();
}
