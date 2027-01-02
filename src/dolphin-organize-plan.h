// SPDX-License-Identifier: GPL-2.0-or-later
// Explicit, one-level local sorting. Never follow a destination link, never
// overwrite on a conflict, and only undo a move if its identity still matches.
namespace Organize {
struct Identity {
    dev_t device{};
    ino_t inode{};
    bool operator==(const Identity &) const = default;
};
struct Entry {
    QString name;
    Identity id;
    qint64 size{};
    qint64 mtime{};
};
struct Folder {
    Identity id;
    QSet<QString> names;
};
struct Snapshot {
    QString path;
    Identity id;
    QList<Entry> files;
    QHash<QString, Folder> folders;
    QSet<QString> occupied;
    bool valid=false;
};
struct Rule {
    QString category, name, icon;
    QStringList suffixes;
    bool enabled;
};
struct Move {
    Entry original;
    QString directory, destination;
    Identity parent;
    bool skip=false;
};
struct Plan {
    QList<Move> moves;
    QList<int> count;
    QList<qint64> sizes;
    QString blocked;
    int conflicts=0;
    int active=0;
    qint64 total=0;
};
static bool safe(const QString &name)
{
    return !name.isEmpty() && !name.startsWith('.') && !name.contains('/') && !name.contains(QChar::Null)
        && QFile::decodeName(QFile::encodeName(name))==name;
}
static bool available(const Snapshot &s,const QString &name)
{
    return safe(name) && (!s.occupied.contains(name) || s.folders.contains(name));
}
struct Dir {
    int fd;
    explicit Dir(int fd):fd(fd){}
    Dir(const Dir &)=delete;
    ~Dir(){ if (fd>=0) ::close(fd); }
    Identity id() const {
        struct stat st{};
        return fd>=0 && !::fstat(fd,&st) ? Identity{st.st_dev,st.st_ino} : Identity{};
    }
    int child(const QByteArray &name) const {
        return ::openat(fd,name.constData(),O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    }
};
static Snapshot read(const QString &path)
{
    Snapshot s;
    if (!QDir::isAbsolutePath(path) || path=="/") return s;
    s.path=path;
    Dir root(::open(QFile::encodeName(path).constData(),O_DIRECTORY|O_RDONLY|O_CLOEXEC));
    if (root.fd<0) return s;
    s.id=root.id();
    QDirIterator entries(path,QDir::Files|QDir::Dirs|QDir::System|QDir::NoDotAndDotDot);
    while (entries.hasNext()) {
        entries.next();
        auto name=entries.fileName();
        if (!safe(name)) continue;
        const auto key=QFile::encodeName(name);
        struct stat st{};
        if (::fstatat(root.fd,key.constData(),&st,AT_SYMLINK_NOFOLLOW)) continue;
        s.occupied.insert(name);
        if (S_ISDIR(st.st_mode))
            s.folders.insert(name,Folder{{st.st_dev,st.st_ino},{}});
        if (S_ISREG(st.st_mode) && !name.endsWith(".part") && !name.endsWith(".crdownload"))
            s.files.append(Entry{name,{st.st_dev,st.st_ino},st.st_size,st.st_mtim.tv_sec});
    }
    s.valid=true;
    return s;
}
static Plan plan(const Snapshot &s,const QList<Rule> &rules,bool skip,bool preview)
{
    Plan plan;
    plan.count.fill(0,rules.size());
    plan.sizes.fill(0,rules.size());
    QHash<QString,int> group;
    for (int i=0;i<rules.size();++i)
        for (const auto &ext:rules[i].suffixes) group.insert(ext,i);
    QHash<QString,QSet<QString>> seen;
    for (const auto &f:s.files) {
        const int index=group.value(QFileInfo(f.name).suffix().toLower(),int(rules.size()-1));
        const auto &rule=rules.at(index);
        ++plan.count[index];
        plan.sizes[index]+=f.size;
        if (!rule.enabled) continue;
        const auto &target=rule.name;
        if (!available(s,target)) {
            plan.blocked=target;
            continue;
        }
        if (!preview) {
            ++plan.active;
            plan.total+=f.size;
            continue;
        }
        Move move{f,target,f.name,s.folders.value(target).id};
        if (s.folders.contains(target)) {
            auto &used=seen[target];
            const auto directory=s.path+'/'+target+'/';
            auto occupied=[&](const QString &name){
                if (used.contains(name)) return true;
                const QFileInfo info(directory+name);
                return info.exists() || info.isSymLink();
            };
            if (occupied(f.name)) {
                ++plan.conflicts;
                move.skip=skip;
                if (!skip) {
                    const int dot=f.name.lastIndexOf('.');
                    const QString stem=dot>0?f.name.left(dot):f.name;
                    const QString ext=dot>0?f.name.mid(dot):QString();
                    int number=0;
                    do {
                        move.destination=stem+" ("+QString::number(++number)+")"+ext;
                        if(number>10000){plan.blocked=target;return plan;}
                    } while(occupied(move.destination));
                }
            }
            if (!move.skip) used.insert(move.destination);
        }
        if (!move.skip) {++plan.active;plan.total+=f.size;}
        plan.moves.append(move);
    }
    return plan;
}
struct Result {
    QList<Move> completed;
    QHash<QString,Identity> created;
    int failed=0;
};
static Result execute(const Snapshot &s,const QList<Move> &moves,bool undo=false,QHash<QString,Identity> made={})
{
    Result r;
    Dir root(::open(QFile::encodeName(s.path).constData(),O_DIRECTORY|O_RDONLY|O_CLOEXEC));
    if (!s.valid || root.fd<0 || root.id()!=s.id){r.failed=moves.size();return r;}
    for (auto move:moves) {
        if (move.skip) continue;
        ++r.failed;
        if (!safe(move.directory)||!safe(move.original.name)||!safe(move.destination)) continue;
        const auto directory=QFile::encodeName(move.directory);
        const auto before=QFile::encodeName(move.original.name),after=QFile::encodeName(move.destination);
        const bool fresh=!undo && move.parent==Identity{} && !made.contains(move.directory);
        if (fresh && ::mkdirat(root.fd,directory.constData(),0777)) continue;
        Dir target(root.child(directory));
        if (target.fd<0) continue;
        if (fresh) made[move.directory]=target.id();
        if (move.parent==Identity{}) move.parent=made.value(move.directory);
        if (target.id()!=move.parent) continue;
        const int from=undo?target.fd:root.fd, to=undo?root.fd:target.fd;
        const auto &source=undo?after:before;
        struct stat st{};
        if (::fstatat(from,source.constData(),&st,AT_SYMLINK_NOFOLLOW) || !S_ISREG(st.st_mode)
            || Identity{st.st_dev,st.st_ino}!=move.original.id || st.st_size!=move.original.size
            || st.st_mtim.tv_sec!=move.original.mtime) continue;
        if (::renameat2(from,source.constData(),to,(undo?before:after).constData(),RENAME_NOREPLACE)!=0) continue;
        --r.failed;
        r.completed.append(move);
    }
    for (auto it=made.cbegin();it!=made.cend();++it) {
        const auto key=QFile::encodeName(it.key());
        Dir dir(root.child(key));
        if(dir.fd>=0 && dir.id()==it.value() && (undo || r.failed))
            ::unlinkat(root.fd,key.constData(),AT_REMOVEDIR); // empty directories only
    }
    r.created=made;
    return r;
}
}
