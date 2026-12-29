// =================================================================
// src/core/plugins/PluginHost.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See PluginHost.h.
//
// Modification history (NereusSDR):
//   2026-12-27 - missingFolder.
//                 J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-27 - The folder search has a time limit too. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-23 - See PluginHost.h. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 6). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-20 - load() says which file it loads, and warns when more
//                 than one installed file carries the plugin. Brian Sutton
//                 (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-21 - Receive plugins phase 2: PluginCatalog is a PluginListSource.
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#include "core/plugins/PluginHost.h"

#include "core/AppSettings.h"
#include "core/plugins/PluginLog.h"
#include "core/plugins/PluginScan.h"
#include "core/plugins/Vst3Plugin.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>

#include <algorithm>

namespace NereusSDR {

QString locatePluginScanHelper(const QString& applicationDir)
{
    if (applicationDir.isEmpty()) {
        return {};
    }
    const QDir appDir(applicationDir);
    QStringList candidates;
#if defined(Q_OS_MAC)
    candidates << appDir.filePath(QStringLiteral("../Helpers/nereus-plugin-scan"))
               << appDir.filePath(QStringLiteral("nereus-plugin-scan"));
    // The Core runs from Helpers/NereusStation.app/Contents/MacOS. Only a
    // folder of that name: elsewhere this would be the app's own folder.
    const QDir outer(QDir::cleanPath(appDir.filePath(QStringLiteral("../../.."))));
    if (outer.dirName() == QStringLiteral("Helpers")) {
        candidates << outer.filePath(QStringLiteral("nereus-plugin-scan"));
    }
#elif defined(Q_OS_WIN)
    candidates << appDir.filePath(QStringLiteral("nereus-plugin-scan.exe"));
#else
    candidates << appDir.filePath(QStringLiteral("nereus-plugin-scan"))
               << appDir.filePath(QStringLiteral("../lib/nereus/nereus-plugin-scan"));
#endif
    for (const QString& candidate : candidates) {
        const QFileInfo info(candidate);
        if (info.exists() && info.isFile() && info.isExecutable()) {
            return QDir::cleanPath(info.absoluteFilePath());
        }
    }
    return {};
}

PluginCatalog::PluginCatalog(QObject* parent) : PluginListSource(parent) {}

PluginCatalog::~PluginCatalog()
{
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(1000);
    }
}

PluginCatalog& PluginCatalog::instance()
{
    static PluginCatalog s_catalog;
    return s_catalog;
}

QString PluginCatalog::extraFolder() const
{
    return AppSettings::instance().value(QString::fromLatin1(kExtraFolderKey)).toString();
}

QString PluginCatalog::missingFolder() const
{
    const QString folder = extraFolder();
    return folder.isEmpty() || QFileInfo(folder).isDir() ? QString() : folder;
}

void PluginCatalog::setExtraFolder(const QString& folder)
{
    AppSettings::instance().setValue(QString::fromLatin1(kExtraFolderKey), folder);
}

QString PluginCatalog::helperPath() const
{
    return m_helperPath.isEmpty() ? locatePluginScanHelper() : m_helperPath;
}

qint64 PluginCatalog::moduleStamp(const QString& module)
{
    // A reinstall touches the bundle's files: the newest modification
    // time under it, and the module itself for a single-file module.
    qint64 newest = QFileInfo(module).lastModified().toMSecsSinceEpoch();
    QDirIterator it(module, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    int seen = 0;
    while (it.hasNext() && seen < 2000) {
        it.next();
        newest = std::max(newest, it.fileInfo().lastModified().toMSecsSinceEpoch());
        ++seen;
    }
    return newest;
}

void PluginCatalog::loadCache()
{
    if (m_cacheLoaded) {
        return;
    }
    m_cacheLoaded = true;
    const QByteArray json =
        AppSettings::instance().value(QString::fromLatin1(kCacheKey)).toString().toUtf8();
    const QJsonArray modules = QJsonDocument::fromJson(json).array();
    for (const QJsonValue& v : modules) {
        const QJsonObject o = v.toObject();
        CacheEntry e;
        e.module = o.value(QStringLiteral("module")).toString();
        e.stamp = static_cast<qint64>(o.value(QStringLiteral("stamp")).toDouble());
        e.error = o.value(QStringLiteral("error")).toString();
        for (const QJsonValue& p : o.value(QStringLiteral("plugins")).toArray()) {
            const QJsonObject po = p.toObject();
            PluginDescriptor d;
            d.identifier = po.value(QStringLiteral("identifier")).toString();
            d.name = po.value(QStringLiteral("name")).toString();
            d.vendor = po.value(QStringLiteral("vendor")).toString();
            d.format = QStringLiteral("VST3");
            d.path = e.module;
            e.plugins.push_back(d);
        }
        if (!e.module.isEmpty()) {
            m_cache.push_back(e);
        }
    }
}

void PluginCatalog::saveCache()
{
    QJsonArray modules;
    for (const CacheEntry& e : m_cache) {
        QJsonArray plugins;
        for (const PluginDescriptor& d : e.plugins) {
            plugins.append(QJsonObject{{QStringLiteral("identifier"), d.identifier},
                                       {QStringLiteral("name"), d.name},
                                       {QStringLiteral("vendor"), d.vendor}});
        }
        QJsonObject o{{QStringLiteral("module"), e.module},
                      {QStringLiteral("stamp"), static_cast<double>(e.stamp)},
                      {QStringLiteral("plugins"), plugins}};
        if (!e.error.isEmpty()) {
            o.insert(QStringLiteral("error"), e.error);
        }
        modules.append(o);
    }
    AppSettings::instance().setValue(
        QString::fromLatin1(kCacheKey),
        QString::fromUtf8(QJsonDocument(modules).toJson(QJsonDocument::Compact)));
}

void PluginCatalog::forgetForTest()
{
    m_cache.clear();
    m_cacheLoaded = false;
    m_failures.clear();
}

QVector<PluginDescriptor> PluginCatalog::plugins() const
{
    const_cast<PluginCatalog*>(this)->loadCache();
    QVector<PluginDescriptor> out;
    for (const CacheEntry& e : m_cache) {
        out += e.plugins;
    }
    std::sort(out.begin(), out.end(), [](const PluginDescriptor& a, const PluginDescriptor& b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });
    return out;
}

std::optional<PluginDescriptor> PluginCatalog::find(const QString& identifier) const
{
    for (const PluginDescriptor& d : plugins()) {
        if (d.identifier.compare(identifier, Qt::CaseInsensitive) == 0) {
            return d;
        }
    }
    return std::nullopt;
}

void PluginCatalog::startScan(bool force)
{
    if (m_scanning) {
        return;
    }
    loadCache();
    const QString helper = helperPath();
    m_failures.clear();
    if (helper.isEmpty()) {
        qCWarning(lcPlugins) << "the plugin scan helper is missing";
        loadCache();
        m_failures.push_back({QString(), tr("The plugin scan helper is missing from this install.")});
        emit scanStarted();
        emit scanFinished();
        return;
    }
    m_scanning = true;
    m_force = force;
    m_listFailed = false;
    m_next.clear();
    m_pending.clear();
    emit scanStarted();
    runList();
}

void PluginCatalog::runList()
{
    QStringList args{QStringLiteral("--list")};
    if (!m_includeStandard) {
        args << QStringLiteral("--no-standard");
    }
    const QString extra = extraFolder();
    if (!extra.isEmpty()) {
        args << QStringLiteral("--extra") << extra;
    }
    m_output.clear();
    m_process = std::make_unique<QProcess>();
    m_process->setProcessChannelMode(QProcess::SeparateChannels);
    auto* timer = new QTimer(m_process.get());
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, m_process.get(), &QProcess::kill);   // finished() follows
    connect(m_process.get(), &QProcess::readyReadStandardOutput, this,
            [this]() { m_output += m_process->readAllStandardOutput(); });
    connect(m_process.get(), &QProcess::finished, this,
            [this](int code, QProcess::ExitStatus status) {
        m_output += m_process->readAllStandardOutput();
        if (status != QProcess::NormalExit || code != 0) {
            m_failures.push_back({QString(), tr("Looking for plugins stopped unexpectedly.")});
            m_listFailed = true;
            m_output.clear();   // finishScan keeps the old list: nothing to read
        }
        for (const QByteArray& raw : m_output.split('\n')) {
            PluginScan::Line line;
            if (PluginScan::parseLine(raw, &line) && line.kind == PluginScan::Line::Kind::Module) {
                m_pending << line.module;
            }
        }
        m_process.release()->deleteLater();
        describeNext();
    });
    connect(m_process.get(), &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            m_failures.push_back({QString(), tr("The plugin scan helper did not start.")});
            m_listFailed = true;
            m_process.release()->deleteLater();
            finishScan();
        }
    });
    timer->start(m_listTimeoutMs);
    m_process->start(helperPath(), args);
}

void PluginCatalog::describeNext()
{
    while (!m_pending.isEmpty()) {
        const QString module = m_pending.takeFirst();
        const qint64 stamp = moduleStamp(module);
        if (!m_force) {
            auto cached = std::find_if(m_cache.cbegin(), m_cache.cend(), [&](const CacheEntry& e) {
                return e.module == module && e.stamp == stamp;
            });
            if (cached != m_cache.cend()) {
                m_next.push_back(*cached);
                if (!cached->error.isEmpty()) {
                    m_failures.push_back({module, cached->error});
                }
                continue;
            }
        }

        ++m_describeRuns;
        m_output.clear();
        m_process = std::make_unique<QProcess>();
        auto* timer = new QTimer(m_process.get());
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, m_process.get(), &QProcess::kill);
        connect(m_process.get(), &QProcess::readyReadStandardOutput, this,
                [this]() { m_output += m_process->readAllStandardOutput(); });
        connect(m_process.get(), &QProcess::finished, this,
                [this, module, stamp](int code, QProcess::ExitStatus status) {
            m_output += m_process->readAllStandardOutput();
            CacheEntry e;
            e.module = module;
            e.stamp = stamp;
            for (const QByteArray& raw : m_output.split('\n')) {
                PluginScan::Line line;
                if (!PluginScan::parseLine(raw, &line)) {
                    continue;
                }
                if (line.kind == PluginScan::Line::Kind::Descriptor) {
                    e.plugins.push_back(line.descriptor);
                } else if (line.kind == PluginScan::Line::Kind::Error) {
                    e.error = line.error;
                }
            }
            if (status != QProcess::NormalExit || code != 0) {
                e.plugins.clear();
                e.error = tr("This plugin stopped while it was being read.");
            }
            if (!e.error.isEmpty()) {
                m_failures.push_back({module, e.error});
                qCInfo(lcPlugins) << "plugin" << module << "not usable:" << e.error;
            }
            m_next.push_back(e);
            m_process.release()->deleteLater();
            describeNext();
        });
        connect(m_process.get(), &QProcess::errorOccurred, this,
                [this, module](QProcess::ProcessError error) {
            if (error != QProcess::FailedToStart) {
                return;   // finished() follows
            }
            m_failures.push_back({module, tr("The plugin scan helper did not start.")});
            // The plugin itself was not looked at: keep what was known of it.
            for (const CacheEntry& known : m_cache) {
                if (known.module == module) {
                    m_next.push_back(known);
                }
            }
            m_process.release()->deleteLater();
            QMetaObject::invokeMethod(this, &PluginCatalog::describeNext, Qt::QueuedConnection);
        });
        timer->start(kDescribeTimeoutMs);
        m_process->start(helperPath(), {QStringLiteral("--describe"), module});
        return;   // continued from finished()
    }
    finishScan();
}

void PluginCatalog::finishScan()
{
    if (!m_listFailed) {
        m_cache = m_next;
        saveCache();
    }
    m_next.clear();
    m_scanning = false;
    emit scanFinished();
}

bool PluginCatalog::scanBlocking(bool force, int timeoutMs)
{
    if (m_scanning) {
        return false;
    }
    QEventLoop loop;
    QTimer guard;
    guard.setSingleShot(true);
    connect(&guard, &QTimer::timeout, &loop, &QEventLoop::quit);
    connect(this, &PluginCatalog::scanFinished, &loop, &QEventLoop::quit);
    startScan(force);
    if (m_scanning) {
        guard.start(timeoutMs);
        loop.exec();
    }
    return !m_scanning;
}

namespace PluginHost {

QVector<PluginDescriptor> scan()
{
    PluginCatalog::instance().scanBlocking();
    return PluginCatalog::instance().plugins();
}

std::unique_ptr<AudioPlugin> load(const QString& identifier)
{
    const QString classId = Vst3Plugin::classIdFromIdentifier(identifier);
    if (classId.isEmpty()) {
        return nullptr;
    }
    auto found = PluginCatalog::instance().find(identifier);
    if (!found) {
        return nullptr;   // not installed here: rule 2, not an error
    }
    // Two files can carry one plugin (an install and a copy in the extra
    // folder); find() takes one of them, so say which.
    int copies = 0;
    for (const PluginDescriptor& d : PluginCatalog::instance().plugins()) {
        if (d.identifier.compare(identifier, Qt::CaseInsensitive) == 0) {
            ++copies;
        }
    }
    if (copies > 1) {
        qCWarning(lcPlugins) << copies << "installed files carry plugin" << identifier
                             << "; loading" << found->path;
    } else {
        qCInfo(lcPlugins) << "loading" << identifier << "from" << found->path;
    }
    QString error;
    auto plugin = Vst3Plugin::load(found->path, classId, &error);
    if (!plugin) {
        qCInfo(lcPlugins) << "plugin" << identifier << "did not load:" << error;
    }
    return plugin;
}

bool available()
{
    return true;   // this file is built only with HAVE_PLUGIN_HOST
}

} // namespace PluginHost

} // namespace NereusSDR
