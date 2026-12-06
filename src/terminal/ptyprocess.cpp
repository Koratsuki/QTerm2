#include "terminal/ptyprocess.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

#ifdef _WIN32
#include <QSocketNotifier>
#include <QTimer>
#include <QProcessEnvironment>
#include <windows.h>

namespace {

// Quotes one argument using the CommandLineToArgvW rules.  QProcess would do
// this for us, but this class needs the child's pipe handles for its Windows
// PTY substitute.  Ad-hoc quoting previously left the closing quote out and
// allowed arguments like `a" /c calc "` to inject new arguments.
QString quoteWindowsArg(const QString &arg)
{
    bool needsQuotes = arg.isEmpty();
    for (QChar c : arg) {
        if (c == QLatin1Char(' ') || c == QLatin1Char('\t')
            || c == QLatin1Char('"')) {
            needsQuotes = true;
            break;
        }
    }
    if (!needsQuotes)
        return arg;

    // MSVC does not implicitly convert QLatin1Char to QString (GCC does), so
    // construct the QString explicitly for portable Windows builds.
    QString out(QLatin1Char('"'));
    int backslashes = 0;
    for (QChar c : arg) {
        if (c == QLatin1Char('\\')) {
            ++backslashes;
            continue;
        }
        if (c == QLatin1Char('"')) {
            out += QString(backslashes * 2 + 1, QLatin1Char('\\'));
            out += QLatin1Char('"');
            backslashes = 0;
        } else {
            if (backslashes > 0) {
                out += QString(backslashes, QLatin1Char('\\'));
                backslashes = 0;
            }
            out += c;
        }
    }
    out += QString(backslashes * 2, QLatin1Char('\\'));
    out += QLatin1Char('"');
    return out;
}

} // namespace

PtyProcess::PtyProcess(QObject *parent) : QObject(parent)
{
}

PtyProcess::~PtyProcess()
{
    terminateProcess();
}

bool PtyProcess::start(const QString &program, const QStringList &args,
                       int cols, int rows, const QString &workDir,
                       const QProcessEnvironment &env)
{
    Q_UNUSED(cols);
    Q_UNUSED(rows);
    Q_UNUSED(env);
    terminateProcess();

    if (program.trimmed().isEmpty())
        return false;

    QString cmd = quoteWindowsArg(program);
    for (const QString &arg : args)
        cmd += QLatin1Char(' ') + quoteWindowsArg(arg);

    SECURITY_ATTRIBUTES saAttr;
    saAttr.nLength = sizeof(SECURITY_ATTRIBUTES);
    saAttr.bInheritHandle = TRUE;
    saAttr.lpSecurityDescriptor = NULL;

    HANDLE hStdInR, hStdInW, hStdOutR, hStdOutW;
    if (!CreatePipe(&hStdOutR, &hStdOutW, &saAttr, 0))
        return false;
    if (!SetHandleInformation(hStdOutR, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(hStdOutR);
        CloseHandle(hStdOutW);
        return false;
    }
    if (!CreatePipe(&hStdInR, &hStdInW, &saAttr, 0)) {
        CloseHandle(hStdOutR);
        CloseHandle(hStdOutW);
        return false;
    }
    if (!SetHandleInformation(hStdInW, HANDLE_FLAG_INHERIT, 0)) {
        CloseHandle(hStdOutR);
        CloseHandle(hStdOutW);
        CloseHandle(hStdInR);
        CloseHandle(hStdInW);
        return false;
    }

    STARTUPINFO siStartInfo;
    ZeroMemory(&siStartInfo, sizeof(STARTUPINFO));
    siStartInfo.cb = sizeof(STARTUPINFO);
    siStartInfo.hStdError = hStdOutW;
    siStartInfo.hStdOutput = hStdOutW;
    siStartInfo.hStdInput = hStdInR;
    siStartInfo.dwFlags |= STARTF_USESTDHANDLES;

    PROCESS_INFORMATION piProcInfo;
    ZeroMemory(&piProcInfo, sizeof(PROCESS_INFORMATION));

    std::wstring appW = program.toStdWString();
    std::wstring cmdW = cmd.toStdWString();
    std::wstring dirW = workDir.toStdWString();

    // Naming the executable explicitly prevents `program` from being parsed as
    // several tokens (e.g. "cmd.exe /c calc.exe") by CreateProcessW.
    LPCWSTR appLine = appW.empty() ? NULL : appW.c_str();
    LPWSTR cmdLine = cmdW.empty() ? NULL : &cmdW[0];
    LPCWSTR dirLine = dirW.empty() ? NULL : dirW.c_str();

    BOOL bSuccess = CreateProcessW(appLine,
        cmdLine,
        NULL,
        NULL,
        TRUE,
        CREATE_NO_WINDOW,
        NULL,
        dirLine,
        &siStartInfo,
        &piProcInfo);

    if (!bSuccess) {
        CloseHandle(hStdOutR);
        CloseHandle(hStdOutW);
        CloseHandle(hStdInR);
        CloseHandle(hStdInW);
        return false;
    }

    m_pid = piProcInfo.dwProcessId;
    CloseHandle(piProcInfo.hThread);
    CloseHandle(hStdOutW);
    CloseHandle(hStdInR);
    m_hProcess = piProcInfo.hProcess;
    m_hPipeRead = hStdOutR;
    m_hPipeWrite = hStdInW;
    m_fd = -1;
    m_notifier = nullptr;

    return true;
}

bool PtyProcess::startShell(const QString &shell, int cols, int rows, const QString &workDir)
{
    QString sh = shell.trimmed();
    if (sh.isEmpty())
        sh = "cmd.exe";
    return start(sh, QStringList(), cols, rows, workDir, QProcessEnvironment::systemEnvironment());
}

void PtyProcess::write(const QByteArray &data)
{
    if (!m_hPipeWrite || data.isEmpty())
        return;
    DWORD written = 0;
    WriteFile(m_hPipeWrite, data.constData(), (DWORD)data.size(), &written, NULL);
}

void PtyProcess::resize(int cols, int rows)
{
    Q_UNUSED(cols);
    Q_UNUSED(rows);
}

void PtyProcess::terminateProcess()
{
    closePty();
}

void PtyProcess::closePty()
{
    if (m_hPipeRead) {
        CloseHandle(m_hPipeRead);
        m_hPipeRead = nullptr;
    }
    if (m_hPipeWrite) {
        CloseHandle(m_hPipeWrite);
        m_hPipeWrite = nullptr;
    }
    if (m_hProcess) {
        TerminateProcess(m_hProcess, 0);
        CloseHandle(m_hProcess);
        m_hProcess = nullptr;
    }
    m_pid = 0;
    m_fd = -1;
}

void PtyProcess::reapChild()
{
    if (!m_hProcess)
        return;
    DWORD exitCode = 0;
    if (GetExitCodeProcess(m_hProcess, &exitCode)) {
        if (exitCode != STILL_ACTIVE) {
            emit exited((int)exitCode);
            closePty();
        }
    }
}

void PtyProcess::onActivated()
{
    if (!m_hPipeRead)
        return;
    char buf[4096];
    DWORD bytesRead = 0;
    if (ReadFile(m_hPipeRead, buf, sizeof(buf), &bytesRead, NULL) && bytesRead > 0) {
        emit dataReceived(QByteArray(buf, (int)bytesRead));
    }
    reapChild();
}

#else // Unix implementation

#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <QFileInfo>
#include <QSocketNotifier>
#include <QVector>

namespace {

// execve() does not search PATH and execvp() is not async-signal-safe, so the
// executable is resolved in the parent *before* fork().
QByteArray resolveProgram(const QString &program, const QProcessEnvironment &env)
{
    if (program.contains(QLatin1Char('/')))
        return program.toLocal8Bit();
    const QString path = env.contains(QStringLiteral("PATH"))
                             ? env.value(QStringLiteral("PATH"))
                             : QString::fromLocal8Bit(qgetenv("PATH"));
    const QStringList dirs = path.split(QLatin1Char(':'), Qt::SkipEmptyParts);
    for (const QString &dir : dirs) {
        const QString candidate = dir + QLatin1Char('/') + program;
        const QFileInfo info(candidate);
        if (info.isFile() && info.isExecutable())
            return candidate.toLocal8Bit();
    }
    return program.toLocal8Bit(); // execve fails with ENOENT; child exits 127
}

} // namespace

PtyProcess::PtyProcess(QObject *parent) : QObject(parent)
{
    // SIGPIPE is ignored once in main(); it is process-wide, not per-object.
}

PtyProcess::~PtyProcess()
{
    terminateProcess();
}

bool PtyProcess::start(const QString &program, const QStringList &args,
                       int cols, int rows, const QString &workDir,
                       const QProcessEnvironment &env)
{
    terminateProcess();

    if (program.trimmed().isEmpty())
        return false;

    // Everything the child needs is converted to raw C data *before* fork().
    // Between fork() and execve() we only call chdir() and execve(), both
    // async-signal-safe: no malloc-backed putenv()/setenv()/execvp().
    const QByteArray dirBytes = workDir.toLocal8Bit();

    QProcessEnvironment childEnv = env;
    if (!childEnv.contains(QStringLiteral("TERM")))
        childEnv.insert(QStringLiteral("TERM"), QStringLiteral("xterm-256color"));
    const QStringList envKeys = childEnv.keys();
    QVector<QByteArray> envStorage;
    envStorage.reserve(envKeys.size());
    for (const QString &key : envKeys)
        envStorage.append(key.toLocal8Bit() + '=' + childEnv.value(key).toLocal8Bit());

    QVector<QByteArray> argStorage;
    argStorage.reserve(args.size() + 1);
    argStorage.append(resolveProgram(program, childEnv));
    for (const QString &arg : args)
        argStorage.append(arg.toLocal8Bit());

    QVector<char *> argPtrs;
    argPtrs.reserve(argStorage.size() + 1);
    for (QByteArray &arg : argStorage)
        argPtrs.append(arg.data());
    argPtrs.append(nullptr);

    QVector<char *> envPtrs;
    envPtrs.reserve(envStorage.size() + 1);
    for (QByteArray &entry : envStorage)
        envPtrs.append(entry.data());
    envPtrs.append(nullptr); // execve() requires a null-terminated envp

    struct winsize ws;
    std::memset(&ws, 0, sizeof(ws));
    ws.ws_row = static_cast<unsigned short>(qMax(1, rows));
    ws.ws_col = static_cast<unsigned short>(qMax(1, cols));

    int fd = -1;
    const pid_t pid = forkpty(&fd, nullptr, nullptr, &ws);
    if (pid < 0)
        return false;

    if (pid == 0) {
        // ------------------------------------------------------------ child
        if (!dirBytes.isEmpty()) {
            if (chdir(dirBytes.constData()) != 0) {
                // best effort: continue even if changing directory fails
            }
        }
        // envp/argv were built in the parent; execve() is async-signal-safe.
        execve(argPtrs[0], argPtrs.data(), envPtrs.data());
        _exit(127);
    }

    // ------------------------------------------------------------ parent
    m_pid = pid;
    m_fd = fd;
    // Make non-blocking for QSocketNotifier/read().
    int flags = fcntl(m_fd, F_GETFL, 0);
    if (flags >= 0)
        fcntl(m_fd, F_SETFL, flags | O_NONBLOCK);

    m_notifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &PtyProcess::onActivated);
    return true;
}

#ifndef _WIN32
static QString ensureBashInputRc(const QString &existingInputrc)
{
    const QString dir = QDir::homePath() + QStringLiteral("/.cache/qterm2");
    QDir().mkpath(dir);
    const QString path = dir + QStringLiteral("/inputrc");
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        QTextStream out(&f);
        if (!existingInputrc.isEmpty() && existingInputrc != path
            && QFileInfo::exists(existingInputrc)) {
            out << "$include " << existingInputrc << "\n";
        } else {
            out << "$include /etc/inputrc\n";
            const QString user = QDir::homePath() + QStringLiteral("/.inputrc");
            if (QFileInfo::exists(user))
                out << "$include " << user << "\n";
        }
        // Show command completions on first Tab even on an empty prompt.
        out << "set show-all-if-ambiguous on\n";
        out << "set show-all-if-unmodified on\n";
        out << "set completion-query-items 999999\n";
        out << "set page-completions off\n";
        out << "TAB: complete\n";
    }
    return path;
}
#endif

bool PtyProcess::startShell(const QString &shell, int cols, int rows, const QString &workDir)
{
    QString sh = shell.trimmed();
    if (sh.isEmpty()) {
        const QByteArray envShell = ::getenv("SHELL");
        if (!envShell.isEmpty())
            sh = QString::fromLocal8Bit(envShell);
        else
            sh = QStringLiteral("/bin/bash");
    }

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
#ifndef _WIN32
    const QString base = QFileInfo(sh).fileName();
    const bool isBashLike = (base == QStringLiteral("bash") || base == QStringLiteral("sh"));
    if (isBashLike) {
        // Keep user bash config, but make Tab completion show options on first press
        // (including empty prompt), matching typical Linux console behavior.
        env.insert(QStringLiteral("INPUTRC"), ensureBashInputRc(env.value(QStringLiteral("INPUTRC"))));
    } else if (base == QStringLiteral("zsh")) {
        // zsh inserts a literal tab on an empty buffer by default. Show command
        // completions instead (like a typical Linux console with completion).
        const QString dir = QDir::homePath() + QStringLiteral("/.cache/qterm2");
        QDir().mkpath(dir);
        const QString zdot = dir + QStringLiteral("/zsh");
        QDir().mkpath(zdot);
        const QString rc = zdot + QStringLiteral("/.zshrc");
        QFile f(rc);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            QTextStream out(&f);
            const QString orig = env.value(QStringLiteral("ZDOTDIR"), QDir::homePath());
            const QString origEsc = QString(orig).replace("'", "'\\''");
            out << "_qterm2_orig_zdotdir='" << origEsc << "'\n";
            out << "[[ -f \"$_qterm2_orig_zdotdir/.zshenv\" ]] && source \"$_qterm2_orig_zdotdir/.zshenv\"\n";
            out << "[[ -f \"$_qterm2_orig_zdotdir/.zprofile\" ]] && source \"$_qterm2_orig_zdotdir/.zprofile\"\n";
            out << "[[ -f \"$_qterm2_orig_zdotdir/.zshrc\" ]] && source \"$_qterm2_orig_zdotdir/.zshrc\"\n";
            out << "export ZDOTDIR=\"$_qterm2_orig_zdotdir\"\n";
            out << "autoload -Uz compinit && compinit -C 2>/dev/null\n";
            out << "setopt AUTO_LIST LIST_AMBIGUOUS NO_MENU_COMPLETE\n";
            out << "function _qterm2_empty_tab() {\n";
            out << "  if [[ -z $LBUFFER && -z $RBUFFER ]]; then\n";
            out << "    local -a _qcmds\n";
            out << "    _qcmds=(${(ko)commands})\n";
            out << "    print\n";
            out << "    print -rl -- \"${_qcmds[@]}\" | column 2>/dev/null || print -rl -- \"${_qcmds[@]}\"\n";
            out << "    zle reset-prompt\n";
            out << "  else\n";
            out << "    zle expand-or-complete\n";
            out << "  fi\n";
            out << "}\n";
            out << "zle -N _qterm2_empty_tab\n";
            out << "bindkey '^I' _qterm2_empty_tab\n";
        }
        env.insert(QStringLiteral("ZDOTDIR"), zdot);
    }
#else
    Q_UNUSED(env);
#endif
    return start(sh, QStringList(), cols, rows, workDir, env);
}

void PtyProcess::write(const QByteArray &data)
{
    if (m_fd < 0 || data.isEmpty())
        return;
    const char *ptr = data.constData();
    qint64 left = data.size();
    while (left > 0) {
        ssize_t n = ::write(m_fd, ptr, static_cast<size_t>(left));
        if (n < 0) {
            if (errno == EINTR)
                continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            break;
        }
        ptr += n;
        left -= n;
    }
}

void PtyProcess::resize(int cols, int rows)
{
    if (m_fd < 0)
        return;
    struct winsize ws;
    ws.ws_col = static_cast<unsigned short>(qMax(1, cols));
    ws.ws_row = static_cast<unsigned short>(qMax(1, rows));
    ws.ws_xpixel = 0;
    ws.ws_ypixel = 0;
    ::ioctl(m_fd, TIOCSWINSZ, &ws);
}

void PtyProcess::terminateProcess()
{
    if (m_pid > 0) {
        const pid_t pid = m_pid;
        ::kill(pid, SIGHUP);
        // A single waitpid(WNOHANG) returns 0 while the child is still alive
        // (very likely right after SIGHUP, or if it ignores the signal).
        // Dropping the PID there leaks a zombie and leaves an orphan running.
        for (int i = 0; i < 20; ++i) {
            int status = 0;
            const pid_t reaped = ::waitpid(pid, &status, WNOHANG);
            if (reaped == pid || reaped < 0) {
                m_pid = -1;
                closePty();
                return;
            }
            (void)::poll(nullptr, 0, 50); // 50 ms, ~1 s grace period total
        }
        ::kill(pid, SIGKILL);
        int status = 0;
        pid_t reaped;
        do {
            reaped = ::waitpid(pid, &status, 0);
        } while (reaped < 0 && errno == EINTR);
        m_pid = -1; // reaped (or already gone): never lose track of the child
    }
    closePty();
}

void PtyProcess::closePty()
{
    if (m_notifier) {
        m_notifier->setEnabled(false);
        m_notifier->deleteLater();
        m_notifier = nullptr;
    }
    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
    // Reaping is terminateProcess()/reapChild()'s job; closing the fd must not
    // discard a PID we may still need to wait() for.
}

void PtyProcess::reapChild()
{
    if (m_pid <= 0)
        return;
    int status = 0;
    pid_t r = ::waitpid(m_pid, &status, WNOHANG);
    if (r == m_pid) {
        m_pid = -1;
        emit exited(WIFEXITED(status) ? WEXITSTATUS(status) : status);
        closePty();
    }
}

void PtyProcess::onActivated()
{
    if (m_fd < 0)
        return;
    char buf[4096];
    for (;;) {
        ssize_t n = ::read(m_fd, buf, sizeof(buf));
        if (n < 0) {
            if (errno == EINTR)
                continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            // error
            break;
        }
        if (n == 0)
            break;
        emit dataReceived(QByteArray(buf, static_cast<int>(n)));
    }
    reapChild();
}

#endif
