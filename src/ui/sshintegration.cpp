#include "ui/sshintegration.h"

#include "domain/session.h"
#include "sessions/sessionstore.h"
#include "ssh/knownhosts.h"
#include "ssh/sshagent.h"
#include "ssh/sshconfig.h"
#include "ui/knownhostsdialog.h"
#include "ui/sshagentdialog.h"
#include "ui/sshconfigdialog.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QSet>
#include <QString>

namespace qterm2::ui {

namespace {

QString sshConfigPath()
{
    return QDir::home().filePath(QStringLiteral(".ssh/config"));
}

} // namespace

void importSshConfig(QWidget *parent, SessionStore *store)
{
    if (!store)
        return;

    const QString defaultPath = sshConfigPath();
    const QString path = QFileDialog::getOpenFileName(
        parent, QObject::tr("Import SSH config"), defaultPath,
        QObject::tr("SSH config (*);;All files (*)"));
    if (path.isEmpty())
        return;

    QString error;
    const ssh::SshConfigDocument document = ssh::parseSshConfig(path, &error);
    if (document.entries.isEmpty()) {
        QMessageBox::information(
            parent, QObject::tr("No hosts importables"),
            error.isEmpty()
                ? QObject::tr("No concrete \"Host\" blocks were found in %1.").arg(path)
                : error);
        return;
    }

    QSet<QString> existing;
    for (const Session &session : store->sessions()) {
        if (!session.isLocal())
            existing.insert(session.host.trimmed().toLower());
    }

    SshConfigDialog dialog(document.entries, existing, parent);
    if (dialog.exec() != QDialog::Accepted)
        return;

    ssh::SshConfigDocument selectedDocument;
    selectedDocument.entries = dialog.selectedEntries();
    if (selectedDocument.entries.isEmpty()) {
        QMessageBox::information(parent, QObject::tr("No selection"),
                                 QObject::tr("No host was selected to import."));
        return;
    }

    int added = 0;
    for (const Session &session : ssh::sessionsFromSshConfig(selectedDocument)) {
        const QString host = session.host.trimmed().toLower();
        if (existing.contains(host))
            continue;
        if (store->addSession(session)) {
            ++added;
            existing.insert(host);
        }
    }

    if (added == 0) {
        QMessageBox::information(parent, QObject::tr("Nada importado"),
                                 QObject::tr("All selected entries already existed."));
        return;
    }

    QString message = QObject::tr("Imported %1 sessions from %2.").arg(added).arg(path);
    if (!document.warnings.isEmpty())
        message += QObject::tr("\n\nAvisos: %1")
                       .arg(document.warnings.join(QLatin1Char('\n')));
    QMessageBox::information(parent, QObject::tr("Import complete"), message);
}

void exportSshConfig(QWidget *parent, SessionStore *store)
{
    if (!store)
        return;

    const QString block = ssh::renderSshConfig(store->sessions());
    if (block.isEmpty()) {
        QMessageBox::information(
            parent, QObject::tr("Nada que exportar"),
            QObject::tr("There are no SSH sessions with a host to export."));
        return;
    }

    int count = 0;
    for (const Session &session : store->sessions()) {
        if (!session.isLocal() && !session.host.trimmed().isEmpty())
            ++count;
    }

    const QString defaultPath = sshConfigPath();
    const QString path = QFileDialog::getSaveFileName(
        parent, QObject::tr("Export SSH config"), defaultPath,
        QObject::tr("SSH config (*);;All files (*)"));
    if (path.isEmpty())
        return;

    const auto answer = QMessageBox::question(
        parent, QObject::tr("Export SSH config"),
        QObject::tr("%1 sessions will be written inside the QTerm2-managed block "
                    "en:\n%2\n\nEl contenido que ya exista fuera del bloque se conserva y "
                    "a backup of the file will be created.\n\nContinue?")
            .arg(count)
            .arg(path),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    QString error;
    if (!ssh::writeManagedSshConfig(path, block, &error)) {
        QMessageBox::warning(parent, QObject::tr("Could not export"), error);
        return;
    }

    QMessageBox::information(
        parent, QObject::tr("Export complete"),
        QObject::tr("Se exportaron %1 sesiones a %2.\n\nLos cambios se aplican a nuevas "
                    "connections de OpenSSH.")
            .arg(count)
            .arg(path));
}

void showKnownHosts(QWidget *parent)
{
    const QString path = QDir::home().filePath(QStringLiteral(".ssh/known_hosts"));
    if (!QFileInfo::exists(path)) {
        QMessageBox::information(
            parent, QObject::tr("known_hosts no encontrado"),
            QObject::tr("%1 does not exist yet. It will be created the first time you connect to "
                        "un servidor con OpenSSH.")
                .arg(path));
        return;
    }

    KnownHostsDialog dialog(path, parent);
    dialog.exec();
}

void showSshAgent(QWidget *parent)
{
    // The dialog queries ssh-add on a worker thread instead of blocking the UI.
    SshAgentDialog dialog(ssh::AgentStatus{}, parent, true);
    dialog.exec();
}

} // namespace qterm2::ui
