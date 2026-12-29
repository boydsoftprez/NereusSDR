// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook window.
#include "LogMenus.h"

#include "LogChanger.h"
#include "LogExporter.h"
#include "LogbookLinks.h"
#include "LogbookLook.h"
#include "PanelArea.h"
#include "core/LogbookStore.h"
#include "core/logbook/Contests.h"
#include "core/logbook/LogbookWorker.h"
#include "models/logbook/LogbookAccess.h"
#include "panels/CabrilloDialog.h"
#include "panels/ImportPreview.h"
#include "panels/LogTablePanel.h"

#include <QFileDialog>
#include <QInputDialog>
#include <QLayout>
#include <QMenu>
#include <QMessageBox>
#include <QUuid>

#include <algorithm>

namespace NereusSDR {

using namespace LogbookLook;

LogMenus::LogMenus(LogbookAccess* logbook, PanelArea* panels, LogbookLinks* links, QWidget* bar)
    : QObject(bar), m_logbook(logbook), m_panels(panels), m_links(links), m_bar(bar)
{
    QPushButton* const views = makeButton(QStringLiteral("logbookViews"), tr("Views"), bar);
    m_viewsMenu = new QMenu(views);
    m_viewsMenu->setObjectName(QStringLiteral("logbookViewsMenu"));
    connect(m_viewsMenu, &QMenu::aboutToShow, this, &LogMenus::fillViews);
    views->setMenu(m_viewsMenu);
    bar->layout()->addWidget(views);
    m_import = makeButton(QStringLiteral("logbookImport"), tr("Import…"), bar);
    connect(m_import, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(m_bar->window(), tr("Import contacts"), {},
                                                          tr("ADIF files (*.adi *.adif *.ADI *.ADIF);;All files (*)"));
        if (!path.isEmpty()) { importFile(path); }
    });
    bar->layout()->addWidget(m_import);
    QPushButton* const exports = makeButton(QStringLiteral("logbookExport"), tr("Export"), bar);
    m_exportMenu = new QMenu(exports);
    m_exportMenu->setObjectName(QStringLiteral("logbookExportMenu"));
    connect(m_exportMenu, &QMenu::aboutToShow, this, &LogMenus::fillExport);
    exports->setMenu(m_exportMenu);
    bar->layout()->addWidget(exports);

    const auto follow = [this] {
        const bool log = m_logbook && m_logbook->log();
        m_import->setEnabled(log);
        m_import->setToolTip(log ? QString() : tr("There is no logbook here. Connect to the Core to see it."));
        readViews();
    };
    if (logbook) { connect(logbook, &LogbookAccess::stateChanged, this, follow); }
    follow();
}

LogTablePanel* LogMenus::panel() const
{
    const QString id = QStringLiteral("log");
    return m_panels->isInUse(id) ? dynamic_cast<LogTablePanel*>(m_panels->panel(id)) : m_links->logPanel(m_bar);
}

void LogMenus::tell(const QString& words, const QUuid& group)
{
    if (LogTablePanel* const log = panel()) {
        log->say(words, group);
        return;
    }
    auto* box = new QMessageBox(QMessageBox::NoIcon, tr("Logbook"), words, QMessageBox::Ok, m_bar->window());
    box->setTextFormat(Qt::PlainText);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

// ---- views ----------------------------------------------------------------

void LogMenus::readViews()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        m_views.clear();
        m_contest.clear();
        return;
    }
    log->ask<QString>(this, [](LogbookStore& store) {
        return ContestBook::latest(store).value_or(ContestSession()).contest;
    }, [this](const QString& contest) { m_contest = contest; });
    log->ask<QVector<QJsonObject>>(this, [](LogbookStore& store) { return store.views(); }, [this](const QVector<QJsonObject>& views) {
        m_views = views;
        std::sort(m_views.begin(), m_views.end(), [](const QJsonObject& a, const QJsonObject& b) {
            return a.value("name").toString().compare(b.value("name").toString(), Qt::CaseInsensitive) < 0;
        });
    });
}

void LogMenus::fillViews()
{
    m_viewsMenu->clear();
    const auto add = [this](const QString& name, const QString& words, const LogFilter& filter) {
        QAction* const action = m_viewsMenu->addAction(words);
        action->setObjectName(name);
        connect(action, &QAction::triggered, this, [this, filter] { m_links->showInLog(filter); });
    };
    add(QStringLiteral("viewWholeLog"), tr("Whole log"), {});
    LogFilter filter;
    filter.confirmed = 0;
    add(QStringLiteral("viewNotConfirmed"), tr("Not confirmed"), filter);
    filter = {};
    filter.modeGroups = {QStringLiteral("PHONE")};
    add(QStringLiteral("viewVoice"), tr("Voice contacts"), filter);
    for (const auto& [first, words] : {std::pair{"country", tr("New countries")}, {"band", tr("New on band")},
                                       {"state", tr("New states")}}) {
        filter = {};
        filter.first = QString::fromLatin1(first);
        add(QStringLiteral("viewFirst_") + filter.first, words, filter);
    }
    if (!m_views.isEmpty()) { m_viewsMenu->addSeparator(); }
    for (const QJsonObject& view : std::as_const(m_views)) {
        const QString name = view.value("name").toString();
        QAction* const action = m_viewsMenu->addAction(QString(name).replace(u'&', QStringLiteral("&&")));
        action->setObjectName(QStringLiteral("view_") + name);
        connect(action, &QAction::triggered, this, [this, view] {
            m_links->showInLog(LogFilter::fromJson(view.value("filter").toObject()));
            const QJsonObject sort = view.value("sort").toObject();
            if (LogTablePanel* const log = panel(); log && !sort.isEmpty()) {
                log->sortBy(sort.value("column").toString(), sort.value("descending").toBool());
            }
        });
    }
    m_viewsMenu->addSeparator();
    const LogTablePanel* const log = panel();
    const bool filters = log && !log->isWholeLog();
    QAction* const save = m_viewsMenu->addAction(filters ? tr("Save these filters as a view…")
                                                 : log   ? tr("Save these filters as a view (no filter is set)")
                                                         : tr("Save these filters as a view (the Log panel is not open)"));
    save->setObjectName(QStringLiteral("viewSave"));
    save->setEnabled(filters);
    connect(save, &QAction::triggered, this, [this] {
        auto* ask = new QInputDialog(m_bar->window());
        ask->setAttribute(Qt::WA_DeleteOnClose);
        ask->setWindowTitle(tr("Save a view"));
        ask->setLabelText(tr("Name of this view"));
        connect(ask, &QInputDialog::textValueSelected, this, &LogMenus::saveView);
        ask->open();
    });
    if (!m_views.isEmpty()) {
        QMenu* const remove = m_viewsMenu->addMenu(tr("Remove a view"));
        for (const QJsonObject& view : std::as_const(m_views)) {
            QAction* const action = remove->addAction(view.value("name").toString().replace(u'&', QStringLiteral("&&")));
            connect(action, &QAction::triggered, this, [this, id = view.value("id").toString()] { removeView(id); });
        }
    }
}

void LogMenus::saveView(const QString& typed)
{
    const LogTablePanel* const from = panel();
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    const QString name = typed.trimmed();
    if (!from || !log || name.isEmpty()) { return; }
    QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    for (const QJsonObject& view : std::as_const(m_views)) {
        if (view.value("name").toString().compare(name, Qt::CaseInsensitive) == 0) { id = view.value("id").toString(); }
    }
    const LogSort sort = from->sort();
    const QJsonObject view{{"id", id}, {"name", name}, {"filter", from->filter().toJson()},
                           {"sort", QJsonObject{{"column", sort.column}, {"descending", sort.descending}}}};
    log->ask<QString>(this, [view](LogbookStore& store) { return store.saveView(view) ? QString() : store.error(); },
                      [this, name](const QString& problem) {
        tell(problem.isEmpty() ? tr("Saved the view %1.").arg(name) : tr("The view was not saved. %1").arg(problem));
        readViews();
    });
}

void LogMenus::removeView(const QString& id)
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) { return; }
    log->ask<QString>(this, [id](LogbookStore& store) { return store.removeView(id) ? QString() : store.error(); },
                      [this](const QString& problem) {
        if (!problem.isEmpty()) { tell(tr("The view was not removed. %1").arg(problem)); }
        readViews();
    });
}

// ---- files ----------------------------------------------------------------

void LogMenus::importFile(const QString& path)
{
    auto* preview = new ImportPreview(m_logbook, m_bar->window());
    preview->setAttribute(Qt::WA_DeleteOnClose);
    connect(preview, &ImportPreview::added, this, &LogMenus::tell);
    preview->start(path);
}

void LogMenus::fillExport()
{
    m_exportMenu->clear();
    const LogTablePanel* const log = panel();
    const bool here = m_logbook && m_logbook->log();
    const bool shown = log && !log->isWholeLog() && log->shownCount() > 0;
    const qsizetype selected = log ? log->selected().size() : 0;
    const QString closed = tr("the Log panel is not open");
    const auto add = [this](const char* name, const QString& words, bool on, What what) {
        QAction* const action = m_exportMenu->addAction(words);
        action->setObjectName(QString::fromLatin1(name));
        action->setEnabled(on);
        connect(action, &QAction::triggered, this, [this, what] { chooseFile(what); });
    };
    const qint64 all = log && log->isWholeLog() ? log->shownCount() : 0;
    add("exportAll", all > 0 ? tr("ADIF, all %1").arg(contactsInWords(all)) : tr("ADIF, all contacts"), here, What::All);
    add("exportShown", shown ? tr("ADIF, the %1 shown").arg(contactsInWords(log->shownCount()))
                             : tr("ADIF, the contacts shown (%1)").arg(!log ? closed : log->isWholeLog() ? tr("no filter is set") : tr("there are none")),
        shown, What::Shown);
    add("exportSelected", selected > 0 ? tr("ADIF, the %1 selected").arg(contactsInWords(selected))
                                       : tr("ADIF, the contacts selected (%1)").arg(log ? tr("none are") : closed),
        selected > 0, What::Selected);
    m_exportMenu->addSeparator();
    const bool table = log && log->shownCount() > 0;
    add("exportTable", table ? tr("CSV table, the %1 shown").arg(contactsInWords(log->shownCount()))
                             : tr("CSV table, the contacts shown (%1)").arg(log ? tr("there are none") : closed),
        table, What::Table);
    // The contest that runs, or the last one.
    const QString contest = m_logbook ? Contests::nameOf(m_logbook->document().value("contest").toObject().value("contest").toString())
                                      : QString();
    const QString known = contest.isEmpty() && here ? Contests::nameOf(m_contest) : contest;
    QAction* const cabrillo = m_exportMenu->addAction(known.isEmpty()
        ? tr("Cabrillo for contests (start one in the Contest panel)") : tr("Cabrillo, %1…").arg(known));
    cabrillo->setObjectName(QStringLiteral("exportCabrillo"));
    cabrillo->setEnabled(here && !known.isEmpty());
    connect(cabrillo, &QAction::triggered, this, [this] {
        CabrilloDialog* const dialog = CabrilloDialog::open(
            m_logbook, ContestSession::fromJson(m_logbook->document().value("contest").toObject()), m_bar->window());
        connect(dialog, &CabrilloDialog::exported, this, [this](const QString& words) { tell(words); });
    });
}

void LogMenus::chooseFile(What what)
{
    const bool table = what == What::Table;
    const QString path = QFileDialog::getSaveFileName(m_bar->window(), tr("Export contacts"),
                                                      table ? QStringLiteral("logbook.csv") : QStringLiteral("logbook.adi"),
                                                      table ? tr("CSV tables (*.csv)") : tr("ADIF files (*.adi *.adif)"));
    if (!path.isEmpty()) { exportTo(path, what); }
}

void LogMenus::exportTo(const QString& path, What what)
{
    const LogTablePanel* const log = panel();
    LogExporter::Job job;
    job.path = path;
    if (what != What::All) {
        if (!log) { return; }
        job.filter = log->filter();
        job.sort = log->sort();
    }
    if (what == What::Selected) {
        job.picked = true;
        job.contacts = log->selected();
    }
    if (what == What::Table) { job.csvColumns = log->shownColumns(); }
    LogExporter::run(m_logbook, this, job, [this](bool, const QString& words) { tell(words); });
}

} // namespace NereusSDR
