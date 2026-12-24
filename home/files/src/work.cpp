#include "work.h"
#include "names.h"
#include "network.h"
#include <KIO/CopyJob>
#include <KIO/DeleteJob>
#include <KIO/MkdirJob>
#include <KIO/SimpleJob>
#include <QEventLoop>

using namespace Qt::StringLiterals;
using disk::Result;
using disk::Why;

/// Windows takes none of these in a name, and Samba neither.
static const QString notOnNet = u"\\:*?\"<>|"_s;

Work::Work(Network *network, QObject *parent) : QObject(parent), m_network(network)
{
    m_pool.setMaxThreadCount(1);
    m_look.setInterval(300);
    connect(&m_look, &QTimer::timeout, this, &Work::look);
    // Only one copy of this app runs, so whatever is there is from one that was cut off.
    m_pool.start([] { disk::clean(); });
    // On other computers that has to wait until they are there, and the password for them is.
    connect(network, &Network::answered, this, [this](const QString &share) {
        const auto left = disk::remembered();
        for (const QString &one : left)
            if (one != m_netShop && one.startsWith(share + u'/'))
                clearAway(one, 0);
    });
}

Work::~Work()
{
    if (m_meter)
        m_meter->stop = true;
    if (m_job)
        m_job->kill();
    if (!m_netShop.isEmpty()) {
        // Not longer, as the computer may be switched off by now.
        QEventLoop wait;
        QTimer::singleShot(4000, &wait, &QEventLoop::quit);
        connect(this, &Work::cleared, &wait, &QEventLoop::quit);
        clearAway(m_netShop);
        wait.exec();
    }
    m_pool.waitForDone();
    if (m_shop)
        disk::leave(m_shop->path);
}

qreal Work::share() const
{
    if (!m_now || (m_now->what != What::Copy && m_now->what != What::Move))
        return -1;
    if (m_now->total > 0 && m_meter)
        return qBound(0.0, qreal(m_meter->bytes) / qreal(m_now->total), 1.0);
    return m_job ? (qreal(m_now->at) + m_percent / 100.0) / qreal(m_now->items.size()) : -1;
}

QString Work::undo() const
{
    if (m_undo.isEmpty() || busy())
        return {};
    switch (m_undoWhat) {
    case What::Copy: return tr("Undo copying");
    case What::Move: return tr("Undo moving");
    case What::Remove: return tr("Undo deleting");
    case What::Rename: return tr("Undo renaming");
    default: return {};
    }
}

void Work::copy(const QStringList &items, const QString &folder) { add({What::Copy, items, folder, {}}); }
void Work::move(const QStringList &items, const QString &folder) { add({What::Move, items, folder, {}}); }
void Work::remove(const QStringList &items) { add({What::Remove, items, {}, {}}); }
void Work::putBack(const QStringList &items) { add({What::PutBack, items, {}, {}}); }
void Work::erase(const QStringList &items) { add({What::Erase, items, {}, {}}); }
void Work::removeForGood(const QStringList &items) { add({What::Destroy, items, {}, {}}); }
void Work::rename(const QString &item, const QString &name) { add({What::Rename, {item}, {}, name}); }
void Work::makeFolder(const QString &folder, const QString &name) { add({What::MakeFolder, {folder}, folder, name}); }

void Work::takeBack()
{
    if (m_undo.isEmpty() || busy())
        return;
    Task task{What::Return, {}, {}, {}};
    // The last one first, as each may have made room for the one after it.
    while (!m_undo.isEmpty()) {
        task.items << m_undo.last().made;
        task.steps << m_undo.takeLast();
    }
    task.undoes = m_undoWhat;
    add(std::move(task));
}

void Work::add(Task task)
{
    if (task.items.isEmpty())
        return;
    m_waiting.enqueue(std::move(task));
    if (!m_now)
        next();
}

void Work::next()
{
    if (m_waiting.isEmpty()) {
        m_look.stop();
        m_text.clear();
        Q_EMIT changed();
        return;
    }
    m_now = std::make_unique<Task>(m_waiting.dequeue());
    m_meter = std::make_shared<disk::Meter>();
    m_percent = 0;
    m_full = false;
    m_undo.clear(); // What comes before this can no longer be taken back safely.
    const QString to = names::of(m_now->folder);
    m_text = m_now->what == What::Copy ? tr("Copying to %1").arg(to) : m_now->what == What::Move ? tr("Moving to %1").arg(to)
        : m_now->what == What::Remove || m_now->what == What::Erase || m_now->what == What::Destroy ? tr("Deleting") : tr("One moment");
    m_look.start();
    Q_EMIT changed();
    if (m_now->what != What::Copy && m_now->what != What::Move) {
        one();
        return;
    }
    // How much it is, and whether there is room for it, before anything is touched.
    m_pool.start([this, meter = m_meter, items = m_now->items, folder = m_now->folder, moves = m_now->what == What::Move] {
        qint64 total = 0;
        Result fine;
        if (std::none_of(items.cbegin(), items.cend(), names::isNet)) {
            total = disk::weigh(items, meter->stop);
            // Moving on one disk needs no room. If it turns out to be another one, look() sees it.
            if (names::isNet(folder)) {
                for (qsizetype i = 0; fine && i < items.size(); ++i)
                    fine = disk::canLeave(items[i], notOnNet, meter->stop);
            } else if (!moves && total > disk::room(folder)) {
                fine = {Why::Full, items.first(), {}};
            }
        }
        QMetaObject::invokeMethod(this, [this, total, fine] {
            m_now->total = names::isNet(m_now->folder) ? 0 : total;
            if (fine)
                one();
            else
                finish(sentence(fine));
        });
    });
}

/// Does it away from the screen, and goes on with what came of it.
void Work::here(const std::function<Result()> &does)
{
    m_pool.start([this, does] {
        const Result result = does();
        QMetaObject::invokeMethod(this, [this, result] { ended(result); });
    });
}

void Work::follow(KJob *job, const std::function<void()> &then, const std::function<bool(int)> &otherwise)
{
    Network::quietly(qobject_cast<KIO::Job *>(job));
    m_job = job;
    m_incomplete = false;
    if (qobject_cast<KIO::CopyJob *>(job)) {
        // Else it takes a "film.mkv.part" that lies beside "film.mkv" for the first half of it.
        qobject_cast<KIO::Job *>(job)->addMetaData(u"MarkPartial"_s, u"false"_s);
        connect(job, &KJob::percentChanged, this, [this](KJob *, unsigned long percent) { m_percent = int(percent); });
        // A folder that it could not read. It would go on and call that done.
        connect(job, &KJob::warning, this, [this] { m_incomplete = true; });
    }
    connect(job, &KJob::result, this, [this, then, otherwise](KJob *job) {
        m_job = nullptr;
        if (!job->error() && !m_incomplete) {
            then();
            return;
        }
        if (job->error() && !m_meter->stop && otherwise && otherwise(job->error()))
            return;
        if (!m_netShop.isEmpty())
            clearAway(std::exchange(m_netShop, QString()));
        const QString address = names::isNet(m_now->folder) ? m_now->folder : m_now->items.value(m_now->at);
        const Why why = m_meter->stop ? Why::Stopped : !job->error() ? Why::NotAllowed : job->error() == KIO::ERR_DISK_FULL ? Why::Full : Why::Other;
        if (m_shop)
            m_pool.start([shop = std::exchange(m_shop, nullptr)] { disk::leave(shop->path); });
        ended({why, m_now->items.value(m_now->at), {}}, Network::trouble(job, address));
    });
}

void Work::one()
{
    if (m_meter->stop) {
        ended({Why::Stopped, {}, {}});
        return;
    }
    if (m_now->at >= m_now->items.size()) {
        finish({});
        return;
    }
    const QString item = m_now->items[m_now->at], folder = m_now->folder, name = m_now->name;
    if (names::isNet(item) || names::isNet(folder)) {
        oneOnNet(item);
        return;
    }
    switch (m_now->what) {
    case What::Copy: here([meter = m_meter, item, folder] { return disk::copy(item, folder, *meter); }); break;
    case What::Move: here([meter = m_meter, item, folder] { return disk::move(item, folder, *meter); }); break;
    case What::Remove: here([item] { return disk::toBin(item); }); break;
    case What::PutBack: here([item] { return disk::fromBin(item); }); break;
    case What::Erase: here([item] { return disk::erase({item, {}, {}}); }); break;
    case What::Destroy: here([item] { return disk::destroy(item); }); break;
    case What::Rename: here([item, name] { return disk::rename(item, name); }); break;
    case What::MakeFolder: here([folder, name] { return disk::makeFolder(folder, name); }); break;
    case What::Return:
        here([meter = m_meter, step = m_now->steps[m_now->at], undoes = m_now->undoes] {
            if (undoes == What::Copy)
                return disk::toBin(step.made);
            if (undoes == What::Remove)
                return disk::fromBin(step.made);
            // Back into its folder, and there to its old name if nothing has that by now.
            const QFileInfo was(step.was);
            if (undoes == What::Rename)
                return disk::rename(step.made, was.fileName(), true);
            Result back = disk::move(step.made, was.path(), *meter);
            if (back && QFileInfo(back.path).fileName() != was.fileName())
                if (const Result named = disk::rename(back.path, was.fileName(), true); named)
                    back.path = named.path;
            return back;
        });
        break;
    }
}

void Work::oneOnNet(const QString &item)
{
    const QString folder = m_now->folder;
    const QUrl from = names::isNet(item) ? m_network->full(item) : QUrl::fromLocalFile(item);
    // By the name that the rest of this app knows the computer by.
    const auto shown = [host = QUrl(names::isNet(folder) ? folder : item).host()](QUrl url) {
        if (url.isLocalFile())
            return url.toLocalFile();
        url.setHost(host);
        return url.toString(QUrl::FullyEncoded | QUrl::RemoveUserInfo);
    };
    switch (m_now->what) {
    case What::Copy:
    case What::Move: {
        if (!names::isNet(folder)) { // From there to here: first beside its place, then into it.
            m_shop = disk::workshop(folder);
            if (!m_shop) {
                ended({Why::NotAllowed, folder, {}});
                return;
            }
            follow(KIO::copy(from, QUrl::fromLocalFile(m_shop->in() + u'/'), KIO::HideProgressInfo), [this, folder] {
                here([shop = std::exchange(m_shop, nullptr), folder] {
                    const auto made = disk::list(shop->in(), true);
                    const Result result = made.isEmpty() ? Result{Why::Gone, folder, {}} : disk::land(made.first().path, folder);
                    disk::leave(shop->path);
                    return result;
                });
            });
            return;
        }
        toNet(item, from);
        return;
    }
    case What::Remove:
        follow(KIO::del(from, KIO::HideProgressInfo), [this] { ended({}); });
        return;
    case What::Rename:
    case What::MakeFolder: {
        if (disk::nameFits(m_now->name, m_now->what == What::Rename ? names::of(item) : QString()) != Why::Fine || std::any_of(m_now->name.cbegin(), m_now->name.cend(), [](QChar c) { return notOnNet.contains(c); })) {
            ended({Why::BadName, m_now->name, {}});
            return;
        }
        QUrl to = from;
        if (m_now->what == What::Rename)
            to = to.adjusted(QUrl::StripTrailingSlash | QUrl::RemoveFilename);
        to.setPath((to.path().endsWith(u'/') ? to.path() : to.path() + u'/') + m_now->name, QUrl::DecodedMode);
        KIO::SimpleJob *job = m_now->what == What::Rename ? KIO::rename(from, to, KIO::HideProgressInfo) : KIO::mkdir(to);
        follow(job, [this, to, shown] { ended({Why::Fine, shown(to), {}}); });
        return;
    }
    default: // The rest is only done here.
        ended({Why::NotAllowed, item, {}});
    }
}

void Work::ended(const Result &result, const QString &said)
{
    if (!result) {
        const QStringList left = m_now->what == What::Remove && result.why == Why::Full ? m_now->items.sliced(m_now->at) : QStringList();
        // The way back is still there for those that were done before.
        finish(result.why == Why::Stopped && !m_full ? tr("Stopped") : !said.isEmpty() && result.why == Why::Other ? said : sentence(m_full ? Result{Why::Full, result.path, {}} : result));
        if (!left.isEmpty())
            Q_EMIT binFull(left, false);
        return;
    }
    const QString item = m_now->items[m_now->at];
    // On the network nothing is taken back: there is no bin to put it in. What came from there can go
    // into the one here.
    if (result.kept) {
        m_now->kept << item; // Asked about at the end. Until then it is a copy.
    } else if (!names::isNet(m_now->folder) && (!names::isNet(item) || m_now->what == What::Copy)) {
        if (m_now->what == What::Copy || m_now->what == What::Remove)
            m_now->steps << Step{result.path, {}};
        else if ((m_now->what == What::Move || m_now->what == What::Rename) && result.path != item)
            m_now->steps << Step{result.path, item};
    } else if (m_now->what == What::Move) {
        m_now->steps << Step{result.path, {}}; // The original, in the bin.
    }
    if (m_now->what == What::Rename || m_now->what == What::MakeFolder)
        m_now->name = result.path;
    ++m_now->at;
    one();
}

void Work::finish(const QString &trouble)
{
    const Task task = *m_now;
    if (task.what != What::Return) {
        m_undo = task.steps;
        m_undoWhat = task.what == What::Move && names::isNet(task.folder) ? What::Remove : task.what;
    } else {
        // One that could not be taken back is no reason to give up those after it.
        m_undo = task.steps.sliced(qMin(task.steps.size(), task.at + (m_meter->stop ? 0 : 1)));
        std::reverse(m_undo.begin(), m_undo.end());
        m_undoWhat = task.undoes;
    }
    QString said = trouble;
    if (said.isEmpty()) {
        const QString to = names::of(task.folder);
        switch (task.what) {
        case What::Copy: said = tr("Copied to %1").arg(to); break;
        case What::Move: said = !task.kept.isEmpty() ? tr("Copied to %1").arg(to) : task.steps.isEmpty() ? tr("It is there already") : tr("Moved to %1").arg(to); break;
        case What::Remove: said = task.steps.isEmpty() ? tr("Deleted") : tr("Deleted. You can undo it at the top."); break;
        case What::Destroy:
        case What::Erase: said = tr("Deleted"); break;
        case What::PutBack: said = tr("Put back"); break;
        case What::Return: said = tr("Undone"); break;
        default: break;
        }
    }
    m_now.reset();
    if (!said.isEmpty())
        Q_EMIT told(said);
    Q_EMIT done(trouble.isEmpty() && (task.what == What::Rename || task.what == What::MakeFolder) ? task.name : QString());
    if (!task.kept.isEmpty())
        Q_EMIT binFull(task.kept, true);
    next();
}

void Work::stop()
{
    m_waiting.clear();
    if (!m_now)
        return;
    m_meter->stop = true;
    if (m_job)
        m_job->kill(KJob::EmitResult);
}

/// First into a hidden folder beside its place, as on this device. By itself KIO writes "film.mkv.part"
/// there, and when it finds one from a copy that was cut off, it goes on from that without a look at
/// what is in it: half of one film and half of another.
void Work::toNet(const QString &item, const QUrl &from)
{
    const QString folder = m_now->folder;
    m_netShop = (folder.endsWith(u'/') ? folder : folder + u'/') + disk::newWorkshopName();
    disk::remember(m_netShop);
    follow(KIO::mkdir(m_network->full(m_netShop)), [this, item, from] {
        auto *job = KIO::copy(from, m_network->full(m_netShop + u'/'), KIO::HideProgressInfo);
        // "Readme" and "readme" in one folder are the same name over there: the second gets a number.
        job->setAutoRename(true);
        const auto made = std::make_shared<std::pair<QString, bool>>();
        connect(job, &KIO::CopyJob::copyingDone, this, [made](KIO::Job *, const QUrl &, const QUrl &to, const QDateTime &, bool isFolder) {
            if (made->first.isEmpty())
                *made = {to.adjusted(QUrl::StripTrailingSlash).fileName(), isFolder};
        });
        follow(job, [this, item, made] { landOnNet(item, made->first, made->second, 1); });
    });
}

void Work::landOnNet(const QString &item, const QString &name, bool isFolder, int number)
{
    const auto in = [](const QString &folder, const QString &name) {
        QUrl url(folder);
        url.setPath((url.path().endsWith(u'/') ? url.path() : url.path() + u'/') + name, QUrl::DecodedMode);
        return url.toString(QUrl::FullyEncoded);
    };
    const QString to = in(m_now->folder, number == 1 ? name : disk::numbered(name, isFolder, number));
    // It is not told to replace anything, so it says when the name is taken.
    follow(KIO::rename(m_network->full(in(m_netShop, name)), m_network->full(to), KIO::HideProgressInfo), [this, item, to] {
        clearAway(std::exchange(m_netShop, QString()));
        if (m_now->what == What::Move && !names::isNet(item))
            here([item] {
                const Result gone = disk::toBin(item);
                return gone.why == Why::Full ? Result{Why::Fine, {}, {}, true} : gone;
            });
        else
            ended({Why::Fine, to, {}});
    }, [this, item, name, isFolder, number](int error) {
        if (error != KIO::ERR_FILE_ALREADY_EXIST && error != KIO::ERR_DIR_ALREADY_EXIST)
            return false;
        landOnNet(item, name, isFolder, number + 1);
        return true;
    });
}

/// A workshop on another computer. That may hold on to it for a moment after a copy was stopped, or
/// not answer any more. Then it stays remembered, and is cleared away when the computer answers.
/// "Not there" is believed only the third time: the order to make it may still be on its way, or the
/// one file that is missing was given its name just then.
void Work::clearAway(const QString &address, int again)
{
    auto *job = KIO::del(m_network->full(address), KIO::HideProgressInfo);
    Network::quietly(job);
    connect(job, &KJob::result, this, [this, address, again](KJob *job) {
        if (!job->error() || (job->error() == KIO::ERR_DOES_NOT_EXIST && again <= 3))
            disk::forget(address);
        else if (again > 0) {
            QTimer::singleShot(1000, this, [this, address, again] { clearAway(address, again - 1); });
            return;
        }
        Q_EMIT cleared();
    });
}

void Work::look()
{
    // The device needs some room to go on working, and others may be using it up at the same time.
    if (m_now && !m_full && (m_now->what == What::Copy || (m_now->what == What::Move && (m_meter->bytes > 0 || m_job))) && !names::isNet(m_now->folder) && disk::room(m_now->folder) < 0) {
        m_full = true;
        m_waiting.clear();
        m_meter->stop = true;
        if (m_job)
            m_job->kill(KJob::EmitResult);
    }
    Q_EMIT changed();
}

QString Work::sentence(const Result &result) const
{
    const QString name = names::of(result.path);
    switch (result.why) {
    case Why::Fine: return {};
    case Why::Stopped: return tr("Stopped");
    case Why::Full: return tr("There is not enough room for it.");
    case Why::NotAllowed: return tr("“%1” cannot be changed. It is not allowed there.").arg(name);
    case Why::Gone: return tr("“%1” is not there any more.").arg(name);
    case Why::IntoItself: return tr("“%1” cannot be put into itself.").arg(name);
    case Why::BadName: return tr("“%1” cannot be a name here.").arg(result.path.startsWith(u'/') ? name : result.path); // What was typed, or a file.
    case Why::Taken: return tr("Something is called “%1” already.").arg(name);
    case Why::Other: break;
    }
    return tr("That did not work with “%1”: %2").arg(name, result.detail);
}
