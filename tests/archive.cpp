// SPDX-License-Identifier: GPL-2.0-or-later
// Exercise a real child process without opening archives or starting a desktop.
#include "../src/dolphin-archive.h"

#include <QCoreApplication>
#include <unistd.h>
#include <cstdio>

namespace {
void require(bool ok, const char *check)
{
    if (!ok) {
        fprintf(stderr,"Failed: %s\n",check);
        std::exit(1);
    }
}

rlim_t currentLimit()
{
    struct rlimit limits;
    require(getrlimit(RLIMIT_AS,&limits)==0,"read limit");
    return limits.rlim_cur;
}

void start(QProcess *p)
{
    p->start(QIODevice::ReadOnly);
}
}

int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    using namespace DolphinArchive;
    if (argc>1) {
        printf("%llu\n",static_cast<unsigned long long>(currentLimit()));
        return 0;
    }
    const QStringList extract{"x","/data/my folder.7Z"};
    require(supported("/usr/bin/7z",extract),"archive in a path containing spaces");
    require(supported("7za",{"e","-p-","--","/data/archive.7z.001"}),"split archive");
    require(supported("7zz",{"l","-slt","/data/test.7z"}),"list entries");
    require(supported("7z",{"t","/data/demo.7z"}),"test entries");
    require(!supported("7z",{"a","/data/test.7z"}),"leave compression unchanged");
    require(!supported("7z",{"x","/data/archive.zip","/data/entry.7z"}),"look only at the source archive");
    require(!supported("other7z",extract) && !supported("7z",{"x","-o/data/test.7z","/a/file.7z.txt"}),
            "unrelated programs and output folders");
    require(!supported("7z",{}) && !supported("7z",{"x"}),"version probe");
    require(arguments(extract)==QStringList{"x","-mmt1","/data/my folder.7Z"},"one decoder thread");
    require(arguments({"l","-slt","/a/test.7z"})==QStringList{"l","-slt","/a/test.7z"},"listing does not decode");
    const QStringList explicitOption{"x","-mmt2","/data/my folder.7Z"};
    require(arguments(explicitOption)==explicitOption,"preserve explicit thread setting");
    require(memoryBudget(0)==512*MiB && memoryBudget(64*1024)==128*MiB &&
            memoryBudget(5*1024*1024)==1024*MiB && memoryBudget(48ULL*1024*1024)==1536*MiB,"limits");

    const auto parent=currentLimit();
    QProcess process;
    process.setProgram(app.applicationFilePath());
    process.setArguments(extract);
    process.setChildProcessModifier([]{ const auto n=::write(STDERR_FILENO,"pty",3); (void)n; });
    auto check=[&](rlim_t expected) {
        require(process.waitForFinished(4500) && process.exitCode()==0 && process.exitStatus()==QProcess::NormalExit,
                "child exit");
        require(process.readAllStandardError()=="pty","PTY modifier retained exactly once");
        bool valid=false;
        const auto limit=process.readAllStandardOutput().trimmed().toULongLong(&valid);
        require(valid && limit==expected,"child address space");
        require(currentLimit()==parent,"parent unchanged");
    };
    startLimited(&process,start,320*MiB);
    check(qMin(parent,320*MiB));
    process.setArguments({"probe"});
    start(&process);
    check(parent);
    return 0;
}
