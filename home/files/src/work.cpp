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

Work::Work(Network *network, QObject *parent) : QObject(parent), m_network(network)
{
    m_pool.setMaxThreadCount(1);
    m_look.setInterval(300);
    connect(&m_look, &QTimer::timeout, this, &Work::look);
    // Only one copy of this app runs, so whatever is there is from one that was cut off.
    m_pool.start([] { disk::clean(); });
}

Work::~Work()
{
    if (m_meter)
        m_meter->stop = true;
    if (m_job)
        m_job->kill();
    if (!m_part.isEmpty()) {
        // Not longer, as the computer may be switched off by now.
        QEventLoop wait;
        QTimer::singleShot(4000, &wait, &QEventLoop::quit);
        connect(this, &Work::cleared, &wait, &QEventLoop::quit);
        clearAway(m_part);
        wait.exec();
    }
    m_pool.waitForDone();
    if (!m_shop.isEmpty())
        disk::leave(m_shop);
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
        : m_now->what == What::Remove || m_now->what == What::Erase ? tr("Deleting") : tr("One moment");
    m_look.start();
    Q_EMIT changed();
    if (m_now->what != What::Copy && m_now->what != What::Move) {
        one();
        return;
    }
    // How much it is, and whether there is room for it, before anything is touched.
    m_pool.start([this, meter = m_meter, items = m_now->items, folder = m_now->folder, moves = m_now->what == What::Move] {
        qint64 total = 0;
        bool fits = true;
        if (std::none_of(items.cbegin(), items.cend(), names::isNet)) {
            total = disk::weigh(items, meter->stop);
            // Moving on one disk needs no room. If it turns out to be another one, look() sees it.
            fits = names::isNet(folder) || moves || total <= disk::room(folder);
        }
        QMetaObject::invokeMethod(this, [this, total, fits] {
            m_now->total = names::isNet(m_now->folder) ? 0 : total;
            if (fits)
                one();
            else
                finish(sentence({Why::Full, m_now->items.first(), {}}));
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

void Work::follow(KJob *job, const std::function<void()> &then)
{
    Network::quietly(qobject_cast<KIO::Job *>(job));
    m_job = job;
    connect(job, &KJob::percentChanged, this, [this](KJob *, unsigned long percent) { m_percent = int(percent); });
    connect(job, &KJob::result, this, [this, then](KJob *job) {
        m_job = nullptr;
        if (!job->error()) {
            m_part.clear();
            then();
            return;
        }
        clearAway(std::exchange(m_part, QUrl()));
        const QString address = names::isNet(m_now->folder) ? m_now->folder : m_now->items.value(m_now->at);
        const Why why = m_meter->stop ? Why::Stopped : job->error() == KIO::ERR_DISK_FULL ? Why::Full : Why::Other;
        if (!m_shop.isEmpty()) {
            const QString shop = std::exchange(m_shop, QString());
            m_pool.start([shop] { disk::leave(shop); });
        }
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
                return disk::rename(step.made, was.fileName());
            Result back = disk::move(step.made, was.path(), *meter);
            if (back && QFileInfo(back.path).fileName() != was.fileName())
                if (const Result named = disk::rename(back.path, was.fileName()); named)
                    return named;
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
            if (m_shop.isEmpty()) {
                ended({Why::NotAllowed, folder, {}});
                return;
            }
            follow(KIO::copy(from, QUrl::fromLocalFile(m_shop + u'/'), KIO::HideProgressInfo), [this, folder] {
                here([shop = std::exchange(m_shop, QString()), folder] {
                    const auto made = disk::list(shop, true);
                    const Result result = made.isEmpty() ? Result{Why::Gone, folder, {}} : disk::land(made.first().path, folder);
                    disk::leave(shop);
                    return result;
                });
            });
            return;
        }
        auto *job = KIO::copy(from, m_network->full(folder), KIO::HideProgressInfo);
        job->setAutoRename(true); // Nothing is ever replaced.
        const auto made = std::make_shared<QString>();
        connect(job, &KIO::CopyJob::copying, this, [this](KIO::Job *, const QUrl &, QUrl to) {
            to.setPath(to.path() + ".part"_L1);
            m_part = to;
        });
        connect(job, &KIO::CopyJob::copyingDone, this, [made, shown](KIO::Job *, const QUrl &, const QUrl &to) { if (made->isEmpty()) *made = shown(to); });
        follow(job, [this, item, made, moves = m_now->what == What::Move && !names::isNet(item)] {
            if (!moves) {
                ended({Why::Fine, *made, {}});
                return;
            }
            here([item] { return disk::toBin(item); });
        });
        return;
    }
    case What::Remove:
        follow(KIO::del(from, KIO::HideProgressInfo), [this] { ended({}); });
        return;
    case What::Rename:
    case What::MakeFolder: {
        if (disk::nameFits(m_now->name) != Why::Fine) {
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
        // The way back is still there for those that were done before.
        finish(result.why == Why::Stopped && !m_full ? tr("Stopped") : !said.isEmpty() && result.why == Why::Other ? said : sentence(m_full ? Result{Why::Full, result.path, {}} : result));
        return;
    }
    const QString item = m_now->items[m_now->at];
    // On the network nothing is taken back: there is no bin to put it in. What came from there can go
    // into the one here.
    if (!names::isNet(m_now->folder) && (!names::isNet(item) || m_now->what == What::Copy)) {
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
    }
    QString said = trouble;
    if (said.isEmpty()) {
        const QString to = names::of(task.folder);
        switch (task.what) {
        case What::Copy: said = tr("Copied to %1").arg(to); break;
        case What::Move: said = task.steps.isEmpty() ? tr("It is there already") : tr("Moved to %1").arg(to); break;
        case What::Remove: said = task.steps.isEmpty() ? tr("Deleted") : tr("Deleted. You can undo it at the top."); break;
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

/// What KIO had written of one file on another computer when it was stopped. It leaves that there to
/// go on with later, which nobody here would. The computer may hold on to it for a moment.
void Work::clearAway(const QUrl &part, int again)
{
    if (part.isEmpty())
        return;
    auto *job = KIO::file_delete(part, KIO::HideProgressInfo);
    Network::quietly(job);
    connect(job, &KJob::result, this, [this, part, again](KJob *job) {
        if (job->error() && job->error() != KIO::ERR_DOES_NOT_EXIST && again > 0) {
            QTimer::singleShot(1000, this, [this, part, again] { clearAway(part, again - 1); });
        } else {
            Q_EMIT cleared();
        }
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
