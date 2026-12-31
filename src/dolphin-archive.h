// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QPointer>
#include <cerrno>
#include <sys/resource.h>

// Ark's "Extract here" plugin runs 7-Zip as a child of Dolphin. Keep Ark
// responsible for destinations, passwords, conflicts, progress and errors.
// Never edit PATH, the user's Ark configuration or Dolphin's own limits.
namespace DolphinArchive {
constexpr rlim_t MiB = 1024 * 1024;

inline bool isArchive(QStringView path)
{
    if (!path.startsWith(QLatin1Char('/'))) return false;
    // A split archive is normally opened through its first volume.
    const auto suffix = path.lastIndexOf(QLatin1Char('.'));
    if (suffix >= 0 && suffix+4 == path.size()) {
        const auto part = path.sliced(suffix+1);
        if (part[0].isDigit() && part[1].isDigit() && part[2].isDigit())
            path = path.first(suffix);
    }
    return path.endsWith(QLatin1String(".7z"),Qt::CaseInsensitive);
}

inline bool supported(const QString &program, const QStringList &args)
{
    if (args.size() < 2) return false;
    const auto name = QFileInfo(program).fileName();
    if (name != "7z" && name != "7zz" && name != "7za") return false;
    const auto &verb = args.constFirst();
    if (verb != "x" && verb != "e" && verb != "t" && verb != "l") return false;
    for (auto it = args.cbegin()+1; it != args.cend(); ++it) {
        if (it->startsWith(QLatin1Char('-')) || it->startsWith(QLatin1Char('@'))) continue;
        return isArchive(*it);
    }
    return false;
}

inline QStringList arguments(QStringList args)
{
    if (args.constFirst() == "l") return args;
    for (const auto &arg : std::as_const(args)) {
        if (arg == "--") break;
        if (arg.startsWith(QLatin1String("-mmt"),Qt::CaseInsensitive)) return args;
    }
    // A high CPU count can otherwise multiply the decoder buffers.
    args.insert(1, QStringLiteral("-mmt1"));
    return args;
}

inline rlim_t memoryBudget(quint64 availableKiB)
{
    // Reserve room for the desktop and other extractions. Bound the virtual
    // address space, including decoder buffers, not the extracted file size.
    if (!availableKiB) return 512 * MiB;
    return qBound<quint64>(128, availableKiB / (5 * 1024), 1536) * MiB;
}

inline rlim_t availableBudget()
{
    QFile info(QStringLiteral("/proc/meminfo"));
    if (info.open(QIODevice::ReadOnly)) {
        for (const auto &line : info.read(4096).split('\n')) {
            if (line.startsWith("MemAvailable:"))
                return memoryBudget(line.simplified().split(' ').value(1).toULongLong());
        }
    }
    return memoryBudget(0);
}

inline void startLimited(QProcess *process, void (*start)(QProcess *), rlim_t bytes)
{
    const auto previous = process->childProcessModifier();
    const QPointer<QProcess> guard(process);
    process->setArguments(arguments(process->arguments()));
    // Preserve KPtyProcess's existing terminal setup. All Qt work and
    // allocations occur in the parent, before fork. Respect tighter limits.
    process->setChildProcessModifier([previous, bytes, process] {
        if (previous) previous();
        struct rlimit limits;
        if (getrlimit(RLIMIT_AS,&limits) != 0)
            process->failChildProcessModifier("getrlimit", errno);
        if (limits.rlim_cur > bytes) {
            limits.rlim_cur = bytes;
            if (setrlimit(RLIMIT_AS,&limits) != 0)
                process->failChildProcessModifier("setrlimit", errno);
        }
    });
    start(process);
    // Qt has created the child by the time start returns. Do not retain
    // the limit for another operation that may reuse the process object.
    if (guard) guard->setChildProcessModifier(previous);
}
} // namespace DolphinArchive
