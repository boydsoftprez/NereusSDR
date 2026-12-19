// no-port-check: NereusSDR-original atomic layout transactions; no radio/model access.
// Modification history (NereusSDR):
//   2026-12-17 - popOutOntoCanvasDraft: on a Blank Canvas, an applet opened
//                 from the hidden Main Panel pops out alone, Place Free,
//                 instead of bringing the whole Main Panel over the canvas.
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-16 - ANAN insets, RX and TX modes, peak hold and face choices.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-13 - Per-meter ANAN menu and focused settings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-05 - On a Blank Canvas, items returned to a hidden container
//                 leave it hidden. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-26 - Final review fix wave (I5): a duplicated LED or web image
//                 gets its own guid. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-02 â€” J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-08 - Workspace preview only: the header's hide button hides the
//                 entry or container (Containers > Hidden brings it back).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-08 - Workspace preview only: setEntryConfig commits an entry's
//                 own settings. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-11 - A pop-out shell takes its default place through
//                 ContainerManager::defaultWindowRect, so two shells never
//                 open on one spot. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-11 - A pop-out shell is saved with the monitor its place is on.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include "ContainerArrangeController.h"
#include "ContainerWorkspaceStore.h"
#include "ContainerManager.h"
#include "ContainerDocumentCodec.h"
#include "ContainerContentRegistry.h"
#include "gui/meters/MeterItem.h"
#include "gui/meters/MeterPoller.h"
#include "gui/meters/presets/AnanDialOptions.h"
#include <QJsonArray>
#include <memory>
#include <cmath>
#include <QUuid>
#include <QJsonDocument>
#include <QJsonArray>
#include <QElapsedTimer>
#include <QLoggingCategory>
#include <algorithm>
Q_LOGGING_CATEGORY(lcArrange, "nereus.container.arrange")
namespace NereusSDR
{
namespace
{
QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
int containerIndex(const WorkspaceDocument& d, const QString& id)
{
    for (int i = 0; i < d.containers.size(); ++i) {
        if (d.containers[i].id == id) {
            return i;
        }
    }
    return -1;
}
std::pair<int, int> locate(const WorkspaceDocument& d, const QString& id)
{
    for (int c = 0; c < d.containers.size(); ++c) {
        for (int e = 0; e < d.containers[c].contents.size(); ++e) {
            if (d.containers[c].contents[e].id == id) {
                return {c, e};
            }
        }
    }
    return {-1, -1};
}
ArrangeResult failure(const QString& error) { return {false, error}; }
void remember(ContentEntry& entry, const ContainerDocument& source, int index)
{
    // Temporary shell hops never replace a known normal home. Unknown fields
    // remain on the complete record, even after the known anchors are refreshed.
    if (source.popOutShell) {
        return;
    }
    QJsonObject extensions =
        entry.returnLocation ? entry.returnLocation->extensions : QJsonObject();
    entry.returnLocation = ReturnLocation{
        source.id, index > 0 ? source.contents[index - 1].id : QString(),
        index + 1 < source.contents.size() ? source.contents[index + 1].id : QString(), extensions};
}
// A pop-out shell holding the entry at `index` of `source`, which remembers
// where it came from. Not yet given a place, nor taken out of `source`.
ContainerDocument shellFor(const ContainerDocument& source, int index, DockMode mode)
{
    auto entry = source.contents[index];
    remember(entry, source, index);
    ContainerDocument shell;
    shell.id = newId();
    shell.name = entry.name;
    shell.layout = ContentLayout::VerticalStack;
    shell.dockMode = mode;
    shell.popOutShell = true;
    shell.autoHeight = true;
    // Preserve effective source defaults for inherited entries without changing
    // their explicit/inherited context choice. Ordinary Move still inherits its
    // destination; a newly created shell begins with its source's defaults.
    for (const QString& axis :
         {QStringLiteral("sessionId"), QStringLiteral("sliceId"), QStringLiteral("rxSource")}) {
        if (source.config.contains(axis)) {
            shell.config[axis] = source.config[axis];
        }
    }
    shell.contents = {entry};
    return shell;
}
// Stable neighbor evidence forms a small precedence graph. Survivors are a hard
// chain, return links precede historical live anchors, and stale cycles relax
// with diagnostics. Gap preference keeps linked returns adjacent when feasible.
QVector<ContentEntry> mergeReturns(const QVector<ContentEntry>& survivors,
                                   const QVector<ContentEntry>& returns, const QString& destination)
{
    QVector<ContentEntry> nodes = survivors;
    nodes += returns;
    const int count = nodes.size(), live = survivors.size();
    QVector<QVector<bool>> edges(count, QVector<bool>(count, false));
    QHash<QString, int> ids;
    for (int i = 0; i < count; ++i) {
        ids[nodes[i].id] = i;
    }
    const auto reachable = [&](int a, int b) {
        QVector<bool> seen(count, false);
        QVector<int> todo{a};
        while (!todo.isEmpty()) {
            int n = todo.takeLast();
            if (n == b) {
                return true;
            }
            if (seen[n]) {
                continue;
            }
            seen[n] = true;
            for (int j = 0; j < count; ++j) {
                if (edges[n][j]) {
                    todo.append(j);
                }
            }
        }
        return false;
    };
    const auto sameSource = [&](int a, int b) {
        return nodes[a].returnLocation && nodes[b].returnLocation &&
               nodes[a].returnLocation->containerId == nodes[b].returnLocation->containerId;
    };
    for (int i = live; i < count; ++i) {
        if (!nodes[i].returnLocation) {
            continue;
        }
        const auto& r = *nodes[i].returnLocation;
        const int pre = ids.value(r.beforeId, -1), post = ids.value(r.afterId, -1);
        if (pre == i || post == i) {
            qCWarning(lcArrange) << "Self return anchor ignored for" << nodes[i].id;
        }
        if ((pre < 0 && !r.beforeId.isEmpty()) || (post < 0 && !r.afterId.isEmpty())) {
            qCWarning(lcArrange) << "Missing return anchors ignored for" << nodes[i].id;
        }
        if (pre >= live && pre != i && sameSource(pre, i)) {
            edges[pre][i] = true;
        }
        if (post >= live && post != i && sameSource(post, i)) {
            edges[i][post] = true;
        }
    }
    // Cyclic linked histories cannot be chronological evidence. Linearize each
    // strongly connected component by stable identity while retaining outsiders.
    QVector<bool> handled(count, false);
    for (int i = live; i < count; ++i) {
        if (handled[i]) {
            continue;
        }
        QVector<int> component{i};
        for (int j = i + 1; j < count; ++j) {
            if (reachable(i, j) && reachable(j, i)) {
                component.append(j);
            }
        }
        for (int n : component) {
            handled[n] = true;
        }
        if (component.size() < 2) {
            continue;
        }
        qCWarning(lcArrange) << "Cyclic return anchors recovered in" << destination;
        std::sort(component.begin(), component.end(),
                  [&](int a, int b) { return nodes[a].id < nodes[b].id; });
        for (int a : component) {
            for (int b : component) {
                edges[a][b] = false;
            }
        }
        for (int j = 1; j < component.size(); ++j) {
            edges[component[j - 1]][component[j]] = true;
        }
    }
    // New shell entries have no historical ordering source; their shell order
    // is the user's current order and is retained when appending to main.
    int previousNew = -1;
    for (int i = live; i < count; ++i) {
        if (!nodes[i].returnLocation) {
            if (previousNew >= 0) {
                edges[previousNew][i] = true;
            }
            previousNew = i;
        }
    }
    for (int i = 1; i < live; ++i) {
        edges[i - 1][i] = true;
    }
    QVector<int> stable;
    for (int i = live; i < count; ++i) {
        stable.append(i);
    }
    std::sort(stable.begin(), stable.end(),
              [&](int a, int b) { return nodes[a].id < nodes[b].id; });
    const auto add = [&](int a, int b) {
        if (a == b || reachable(b, a)) {
            qCWarning(lcArrange) << "Relaxed stale return anchor" << nodes[a].id << nodes[b].id;
            return;
        }
        edges[a][b] = true;
    };
    for (bool predecessor : {true, false}) {
        for (int i : stable) {
            if (!nodes[i].returnLocation) {
                continue;
            }
            const auto& r = *nodes[i].returnLocation;
            // Surviving anchors are meaningful only in the remembered source.
            if (r.containerId != destination) {
                continue;
            }
            const int anchor = ids.value(predecessor ? r.beforeId : r.afterId, -1);
            if (anchor >= 0 && anchor < live) {
                if (predecessor) {
                    add(anchor, i);
                } else {
                    add(i, anchor);
                }
            }
        }
    }
    QVector<int> lower(count, 0), upper(count, live), gap(count, live);
    for (int i = live; i < count; ++i) {
        for (int j = 0; j < live; ++j) {
            if (reachable(j, i)) {
                lower[i] = qMax(lower[i], j + 1);
            }
            if (reachable(i, j)) {
                upper[i] = qMin(upper[i], j);
            }
        }
    }
    QVector<bool> grouped(count, false);
    QVector<QString> key(count);
    for (int i = live; i < count; ++i) {
        if (grouped[i]) {
            continue;
        }
        QVector<int> component, todo{i};
        while (!todo.isEmpty()) {
            int n = todo.takeLast();
            if (grouped[n]) {
                continue;
            }
            grouped[n] = true;
            component.append(n);
            for (int j = live; j < count; ++j) {
                if (edges[n][j] || edges[j][n]) {
                    todo.append(j);
                }
            }
        }
        int lo = 0, hi = live;
        QString smallest = nodes[i].id;
        bool hasPre = false, hasPost = false;
        for (int n : component) {
            lo = qMax(lo, lower[n]);
            hi = qMin(hi, upper[n]);
            smallest = qMin(smallest, nodes[n].id);
            hasPre |= lower[n] > 0;
            hasPost |= upper[n] < live;
        }
        for (int n : component) {
            key[n] = smallest;
            gap[n] = lo <= hi ? (hasPost ? hi : (hasPre ? lo : live))
                              : (upper[n] < live ? upper[n] : (lower[n] > 0 ? lower[n] : live));
        }
    }
    QVector<int> indegree(count, 0);
    for (int a = 0; a < count; ++a) {
        for (int b = 0; b < count; ++b) {
            if (edges[a][b]) {
                ++indegree[b];
            }
        }
    }
    QVector<ContentEntry> result;
    QVector<bool> used(count, false);
    for (int step = 0; step < count; ++step) {
        int best = -1;
        const auto rank = [&](int n) { return n < live ? 2 * n + 1 : 2 * gap[n]; };
        for (int i = 0; i < count; ++i) {
            if (used[i] || indegree[i]) {
                continue;
            }
            if (best < 0 || rank(i) < rank(best) ||
                (rank(i) == rank(best) &&
                 (key[i] < key[best] || (key[i] == key[best] && nodes[i].id < nodes[best].id)))) {
                best = i;
            }
        }
        Q_ASSERT(best >= 0);
        if (best < 0) {
            return {};
        }
        used[best] = true;
        result.append(nodes[best]);
        for (int j = 0; j < count; ++j) {
            if (edges[best][j]) {
                --indegree[j];
            }
        }
    }
    return result;
}
} // namespace
ContainerArrangeController::ContainerArrangeController(ContainerWorkspaceStore& store,
                                                       ContainerManager* manager, QObject* parent)
    : QObject(parent), m_store(store), m_manager(manager), m_identity(newId())
{
}
ArrangeResult ContainerArrangeController::commit(const WorkspaceDocument& document)
{
    const QString error = ContainerDocumentCodec::validate(document);
    if (!error.isEmpty()) {
        return failure(error);
    }
    const CommitResult result = m_manager ? m_manager->commitWorkspace(document, document.revision)
                                          : m_store.commit(document, document.revision);
    return {result.status == CommitStatus::Saved, result.error};
}
ArrangeResult ContainerArrangeController::moveDraft(WorkspaceDocument& d, const QString& id, const QString& destination,
                                               int insertion)
{
    const auto [source, index] = locate(d, id);
    const int target = containerIndex(d, destination);
    if (source < 0 || target < 0) {
        return failure(tr("Entry or destination is unavailable"));
    }
    if (d.containers[source].locked || d.containers[target].locked) {
        return failure(tr("Arrangement is locked"));
    }
    // Thetis's Lock items: reordering within a container is a position change.
    if (source == target && d.containers[source].lockItemPositions) {
        return failure(tr("Item positions are locked"));
    }
    if (insertion < 0 || insertion > d.containers[target].contents.size()) {
        return failure(tr("Invalid insertion position"));
    }
    auto entry = d.containers[source].contents[index];
    if (source != target && d.containers[target].popOutShell) {
        remember(entry, d.containers[source], index);
    }
    d.containers[source].contents.removeAt(index);
    if (source == target && insertion > index) {
        --insertion;
    }
    d.containers[target].contents.insert(insertion, entry);
    d.containers[target].visible = true;
    return {true,{}};
}
ArrangeResult ContainerArrangeController::placeFreeCanvas(const QString& entryId,const QRectF& rect,const QRectF& original)
{
    auto document=m_store.snapshot();const auto [c,e]=locate(document,entryId);
    if(c<0 || document.containers[c].layout!=ContentLayout::FreeCanvas) {return failure(tr("The free Canvas placement is no longer available."));}
    auto& container=document.containers[c];auto& entry=container.contents[e];
    if(container.lockItemPositions) {return failure(tr("Item positions are locked."));}
    if(entry.freeCanvasRect().has_value() && entry.freeCanvasRect().value()!=original) {return failure(tr("The object placement changed during this gesture."));}
    if(!std::isfinite(rect.x()) || !std::isfinite(rect.y()) || !std::isfinite(rect.width()) || !std::isfinite(rect.height()) || rect.width()<0 || rect.height()<0) {return failure(tr("Invalid object geometry."));}
    entry.setFreeCanvasRect(rect);return commit(document);
}
ArrangeResult ContainerArrangeController::move(const QString& id,const QString& destination,int insertion)
{
    auto d=m_store.snapshot();const auto result=moveDraft(d,id,destination,insertion);
    return result.ok?commit(d):result;
}
ArrangeResult ContainerArrangeController::popOut(const QString& id)
{
    auto d = m_store.snapshot();
    const auto [source, index] = locate(d, id);
    if (source < 0) {
        return failure(tr("Entry is unavailable"));
    }
    if (d.containers[source].locked) {
        return failure(tr("Arrangement is locked"));
    }
    ContainerDocument shell = shellFor(d.containers[source], index, DockMode::Floating);
    // The shell's usual spot, or the next one down and right when another
    // container already has it.
    constexpr QRect kPopOutShellRect(140, 140, 360, 300);
    shell.geometry = m_manager ? m_manager->defaultWindowRect(kPopOutShellRect) : kPopOutShellRect;
    if (m_manager) {
        // Saved with its monitor, so the next start puts it there again.
        shell.screen = m_manager->screenForNewWindow(shell.geometry);
    }
    d.containers[source].contents.removeAt(index);
    d.containers.append(shell);
    return commit(d);
}
ArrangeResult ContainerArrangeController::popOutOntoCanvasDraft(WorkspaceDocument& d,
                                                                const QString& id) const
{
    const auto [source, index] = locate(d, id);
    if (source < 0) {
        return failure(tr("Entry is unavailable"));
    }
    if (d.containers[source].locked) {
        return failure(tr("Arrangement is locked"));
    }
    // Place Free, the Blank Canvas default for a new container (W4KZO
    // 2026-12-05), at the usual pop-out shell size.
    constexpr QSize kCanvasShellSize(360, 300);
    ContainerDocument shell = shellFor(d.containers[source], index, DockMode::OverlayDocked);
    shell.geometry = QRect(QPoint(), kCanvasShellSize);
    const QString shellId = shell.id;
    d.containers[source].contents.removeAt(index);
    d.containers.append(shell);
    if (m_manager) {
        m_manager->placeNewCanvasPanel(d, shellId);
    }
    return {true, {}};
}
ArrangeResult ContainerArrangeController::returnBatch(WorkspaceDocument& d, int source,
                                                      const QVector<ContentEntry>& entries)
{
    QHash<int, QVector<ContentEntry>> batches;
    const int main = containerIndex(d, d.mainContainerId);
    if (main < 0) {
        return failure(tr("Main return destination is unavailable"));
    }
    for (const auto& entry : entries) {
        int target =
            entry.returnLocation ? containerIndex(d, entry.returnLocation->containerId) : -1;
        if (target < 0 || target == source || d.containers[target].popOutShell) {
            if (entry.returnLocation) {
                qCWarning(lcArrange)
                    << "Return destination unavailable; recovering" << entry.id << "to main";
            }
            target = main;
        }
        if (d.containers[target].locked) {
            return failure(tr("Return destination is locked"));
        }
        batches[target].append(entry);
    }
    for (auto it = batches.cbegin(); it != batches.cend(); ++it) {
        auto& destination = d.containers[it.key()];
        destination.contents = mergeReturns(destination.contents, it.value(), destination.id);
        // Shown so the operator sees where the items went -- except on a
        // Blank Canvas (main pan area off), where a hidden home stays
        // hidden: deleting a container popped out of the hidden Main Panel
        // brought the whole Main Panel back over the canvas (bench report
        // 2026-12-05). The items are back in place either way.
        if (!d.arrangement.panAreaHidden) {
            destination.visible = true;
        }
    }
    return {true, {}};
}
ArrangeResult ContainerArrangeController::returnEntry(const QString& id)
{
    auto d = m_store.snapshot();
    const auto [source, index] = locate(d, id);
    if (source < 0) {
        return failure(tr("Entry is unavailable"));
    }
    if (d.containers[source].locked) {
        return failure(tr("Arrangement is locked"));
    }
    const auto entry = d.containers[source].contents[index];
    if (entry.returnLocation && entry.returnLocation->containerId == d.containers[source].id) {
        return {true, {}};
    }
    const int remembered =
        entry.returnLocation ? containerIndex(d, entry.returnLocation->containerId) : -1;
    if (d.containers[source].id == d.mainContainerId &&
        (remembered < 0 || d.containers[remembered].popOutShell)) {
        return {true, {}};
    }
    d.containers[source].contents.removeAt(index);
    const auto result = returnBatch(d, source, {entry});
    if (!result.ok) {
        return result;
    }
    if (d.containers[source].popOutShell && d.containers[source].contents.isEmpty()) {
        d.containers.removeAt(source);
    }
    return commit(d);
}
ArrangeResult ContainerArrangeController::setEntryVisible(const QString& id, bool visible)
{
    auto d = m_store.snapshot();
    const auto [source, index] = locate(d, id);
    if (source < 0) {
        return failure(tr("Entry is unavailable"));
    }
    auto& container = d.containers[source];
    if (!visible && container.locked) {
        return failure(tr("Arrangement is locked"));
    }
    container.contents[index].visible = visible;
    if (visible) {
        container.visible = true;
        container.config["enabled"] = true;
    }
    return commit(d);
}
ArrangeResult ContainerArrangeController::setStackOption(const QString& id, const QString& key, bool enabled)
{
    auto document = m_store.snapshot();
    for (auto& container : document.containers) {
        if (container.id != id) { continue; }
        const bool fit = key == "autoFit";
        if (container.locked || container.layout != ContentLayout::VerticalStack
            || (fit ? container.dockMode != DockMode::PanelDocked : key != "tabbedApplets")) {
            return failure(tr("This layout option is unavailable"));
        }
        if (enabled == fit) { container.extensions.remove(key); }
        else { container.extensions.insert(key, enabled); }
        return commit(document);
    }
    return failure(tr("Container is unavailable"));
}

ArrangeResult ContainerArrangeController::setEntryConfig(const QString& id, const QJsonObject& config)
{
    auto d = m_store.snapshot();
    const auto [source, index] = locate(d, id);
    if (source < 0) {
        return failure(tr("Entry is unavailable"));
    }
    if (d.containers[source].contents[index].config == config) {
        return {true, {}};
    }
    d.containers[source].contents[index].config = config;
    return commit(d);
}
ArrangeResult ContainerArrangeController::setEntryCanvasRect(const QString& id, const QRectF& rect)
{
    auto d = m_store.snapshot();
    const auto [source, index] = locate(d, id);
    if (source < 0) {
        return failure(tr("Entry is unavailable"));
    }
    d.containers[source].contents[index].canvasRect = rect;
    return commit(d);
}

namespace {
// Where a block sat before it was first moved: the position "reset" returns
// it to. Recorded once, on the first drag, and kept with the entry so it
// survives restarts and a move between containers.
constexpr auto kInitialRectKey = "_initialCanvasRect";

QJsonArray rectArray(const QRectF& rect)
{
    return QJsonArray{rect.x(), rect.y(), rect.width(), rect.height()};
}

std::optional<QRectF> rectFromArray(const QJsonValue& value)
{
    const QJsonArray array = value.toArray();
    if (array.size() != 4) { return std::nullopt; }
    return QRectF(array.at(0).toDouble(), array.at(1).toDouble(),
                  array.at(2).toDouble(), array.at(3).toDouble());
}

// The one mutation a legacy drag makes, shared by the single and grouped
// forms so both produce exactly the same entry.
void applyLegacyGeometry(ContentEntry& entry, const QRectF& canvasRect, const QString& legacyRecord,
                         bool rememberInitial)
{
    if (rememberInitial && !entry.extensions.contains(QLatin1String(kInitialRectKey))
        && !entry.canvasRect.isNull()) {
        entry.extensions.insert(QLatin1String(kInitialRectKey), rectArray(entry.canvasRect));
    }
    entry.canvasRect = canvasRect;
    entry.config.insert(QStringLiteral("legacyRecord"), legacyRecord);
    // A composite/face keeps its own rectangle in the saved configuration,
    // which the renderer applies as well. Leaving it stale would put the
    // block back where it was when the surface is next built.
    if (QJsonDocument::fromJson(legacyRecord.toUtf8()).isObject()
        && entry.config.contains(QStringLiteral("properties"))) {
        QJsonObject properties = entry.config.value(QStringLiteral("properties")).toObject();
        if (properties.contains(QStringLiteral("x")) && properties.contains(QStringLiteral("w"))) {
            properties[QStringLiteral("x")] = canvasRect.x();
            properties[QStringLiteral("y")] = canvasRect.y();
            properties[QStringLiteral("w")] = canvasRect.width();
            properties[QStringLiteral("h")] = canvasRect.height();
            entry.config[QStringLiteral("properties")] = properties;
        }
    }
}
} // namespace

ArrangeResult ContainerArrangeController::setLegacyItem(const QString& id,
                                                        const QRectF& canvasRect,
                                                        const QString& legacyRecord)
{
    auto d = m_store.snapshot();
    const auto [source, index] = locate(d, id);
    if (source < 0) {
        return failure(tr("Entry is unavailable"));
    }
    applyLegacyGeometry(d.containers[source].contents[index], canvasRect, legacyRecord, true);
    QElapsedTimer clock; clock.start();
    const ArrangeResult outcome = commit(d);
    qCInfo(lcArrange) << "setLegacyItem" << id << canvasRect << (outcome.ok ? "ok" : "FAILED")
                      << outcome.error << clock.elapsed() << "ms";
    return outcome;
}

ArrangeResult ContainerArrangeController::setLegacyItems(const QVector<LegacyItemRect>& items)
{
    if (items.isEmpty()) { return {true, {}}; }
    auto d = m_store.snapshot();
    for (const auto& item : items) {
        bool found = false;
        for (auto& container : d.containers) {
            for (auto& entry : container.contents) {
                if (entry.id != item.entryId) { continue; }
                applyLegacyGeometry(entry, item.rect, item.record, true);
                found = true;
                break;
            }
            if (found) { break; }
        }
        if (!found) { return failure(tr("Entry is unavailable")); }
    }
    QElapsedTimer clock; clock.start();
    const ArrangeResult outcome = commit(d);
    qCInfo(lcArrange) << "setLegacyItems" << items.size() << "blocks"
                      << (outcome.ok ? "ok" : "FAILED") << outcome.error << clock.elapsed() << "ms";
    return outcome;
}

ArrangeResult ContainerArrangeController::resetEntryPosition(const QString& id)
{
    auto d = m_store.snapshot();
    const auto [source, index] = locate(d, id);
    if (source < 0) { return failure(tr("Entry is unavailable")); }
    auto& entry = d.containers[source].contents[index];
    const auto rect = rectFromArray(entry.extensions.value(QLatin1String(kInitialRectKey)));
    if (!rect) { return failure(tr("No initial position is remembered for this block")); }
    applyLegacyGeometry(entry, *rect, entry.config.value(QStringLiteral("legacyRecord")).toString(), false);
    return commit(d);
}

ArrangeResult ContainerArrangeController::resetContainerPositions(const QString& containerId)
{
    auto d = m_store.snapshot();
    const int source = containerIndex(d, containerId);
    if (source < 0) { return failure(tr("Container is unavailable")); }
    int count = 0;
    for (auto& entry : d.containers[source].contents) {
        const auto rect = rectFromArray(entry.extensions.value(QLatin1String(kInitialRectKey)));
        if (!rect) { continue; }
        applyLegacyGeometry(entry, *rect, entry.config.value(QStringLiteral("legacyRecord")).toString(), false);
        ++count;
    }
    if (count == 0) { return failure(tr("No block in this container has a remembered position")); }
    return commit(d);
}

ArrangeResult ContainerArrangeController::rememberContainerPositions(const QString& containerId)
{
    auto d = m_store.snapshot();
    const int source = containerIndex(d, containerId);
    if (source < 0) { return failure(tr("Container is unavailable")); }
    int count = 0;
    for (auto& entry : d.containers[source].contents) {
        if (entry.canvasRect.isNull()) { continue; }
        entry.extensions.insert(QLatin1String(kInitialRectKey), rectArray(entry.canvasRect));
        ++count;
    }
    if (count == 0) { return failure(tr("This container has no blocks to remember")); }
    return commit(d);
}

ArrangeResult ContainerArrangeController::setMoveLink(const QString& id, const QString& withId,
                                                      bool linked)
{
    auto d = m_store.snapshot();
    const auto [source, index] = locate(d, id);
    if (source < 0) {
        return failure(tr("Entry is unavailable"));
    }
    auto& container = d.containers[source];
    if (linked) {
        const auto [otherSource, otherIndex] = locate(d, withId);
        if (otherSource != source) {
            return failure(tr("Both items must be in the same container"));
        }
        if (otherIndex == index) {
            return failure(tr("Choose a different item"));
        }
        // A move group: several blocks move as one gesture (a cross meter and
        // its readouts). Linking joins both blocks' groups into this one.
        QString group = container.contents[index].extensions.value(QStringLiteral("moveGroup")).toString();
        const QString otherGroup = container.contents[otherIndex].extensions.value(QStringLiteral("moveGroup")).toString();
        if (group.isEmpty()) { group = otherGroup; }
        if (group.isEmpty()) { group = QUuid::createUuid().toString(QUuid::WithoutBraces); }
        if (!otherGroup.isEmpty() && otherGroup != group) {
            for (auto& entry : container.contents) {
                if (entry.extensions.value(QStringLiteral("moveGroup")).toString() == otherGroup) {
                    entry.extensions[QStringLiteral("moveGroup")] = group;
                }
            }
        }
        container.contents[index].extensions[QStringLiteral("moveGroup")] = group;
        container.contents[otherIndex].extensions[QStringLiteral("moveGroup")] = group;
        // The older pairwise link is redundant once the group exists.
        container.contents[index].extensions.remove(QStringLiteral("moveWith"));
        container.contents[otherIndex].extensions.remove(QStringLiteral("moveWith"));
    } else {
        const auto [otherSource, otherIndex] = locate(d, withId);
        if (otherSource == source && otherIndex >= 0 && otherIndex < container.contents.size()) {
            container.contents[otherIndex].extensions.remove(QStringLiteral("moveGroup"));
        }
        for (auto& entry : container.contents) {
            if (entry.extensions.value(QStringLiteral("moveWith")).toString() == id) {
                entry.extensions.remove(QStringLiteral("moveWith"));
            }
        }
    }
    return commit(d);
}

// Patch the current document by ID. The on-screen item has projected geometry
// and can disappear in the middle of a menu, so never serialize it back here.
ArrangeResult ContainerArrangeController::setAnanOption(const QString& id, const QString& key,
                                                        const QJsonValue& value)
{
    auto document = m_store.snapshot();
    const auto [source, index] = locate(document, id);
    if (source < 0) { return failure(tr("Meter is unavailable")); }
    auto& entry = document.containers[source].contents[index];
    if (entry.typeId != "meter.ananMulti") { return failure(tr("Meter changed")); }
    auto properties = entry.config.value("properties").toObject();
    // Instantaneous Signal and Signal Peak read the same source. Save
    // both the binding and the presentation choice in one transaction.
    const bool peak = key == "signalPeak";
    const QString field = peak ? QStringLiteral("bindingId") : key;
    if (field == "bindingId") {
        const int binding = value.toInt(-1);
        if (peak && binding != MeterBinding::SignalPeak) { return failure(tr("Unknown peak source")); }
        properties["signalPeak"] = peak;
        if (binding != MeterBinding::SignalAvg && binding != MeterBinding::SignalPeak
            && binding != MeterBinding::SignalMaxBin) {
            return failure(tr("Unknown signal source"));
        }
        // Context takes precedence over the channel on imported meters.
        const auto variable = entry.context.value("mmioVariable").toString();
        if (!QUuid(entry.context.value("mmioGuid").toString()).isNull()
            && !variable.isEmpty() && variable != "--DEFAULT--") {
            return failure(tr("Change the MMIO source in Meter settings"));
        }
        if (entry.context.contains(field)) { entry.context[field] = value; }
        auto channels = properties.value("channels").toArray();
        if (!channels.isEmpty()) {
            auto signal = channels.first().toObject();
            signal[field] = value;
            channels[0] = signal;
            properties["channels"] = channels;
        }
    } else if (key == "displayGroup") {
        if (value.toInt(-1) < 0 || value.toInt() > 4) { return failure(tr("Unknown TX group")); }
    } else if (key == "txInset") {
        if (!AnanDial::txChoice(value.toInt(-1))) { return failure(tr("Unknown TX reading")); }
        properties["showInsets"] = true;
    } else if (key == "peakDecay") {
        if (!AnanDial::validDecay(value.toInt())) { return failure(tr("Unknown peak decay")); }
    } else if (key == "dialTheme") {
        const int theme = value.toInt(-3);
        if (!AnanDial::validTheme(theme)) { return failure(tr("Unknown meter face")); }
    } else if ((key != "smoothNeedles" && key != "showReadout" && key != "showInsets"
                && key != "rxPeakHold") || !value.isBool()) {
        return failure(tr("Unknown meter option"));
    }
    properties[field] = value;
    entry.config["properties"] = properties;
    return commit(document);
}

ArrangeResult ContainerArrangeController::closeContainer(const QString& id)
{
    auto d = m_store.snapshot();
    const int source = containerIndex(d, id);
    if (source < 0) {
        return failure(tr("Container is unavailable"));
    }
    if (d.containers[source].popOutShell && d.containers[source].locked) {
        return failure(tr("Arrangement is locked"));
    }
    if (!d.containers[source].popOutShell) {
        d.containers[source].visible = false;
        return commit(d);
    }
    const auto result = returnBatch(d, source, d.containers[source].contents);
    if (!result.ok) {
        return result;
    }
    d.containers.removeAt(source);
    return commit(d);
}
ArrangeResult ContainerArrangeController::removeContainer(const QString& id)
{
    auto d = m_store.snapshot();
    const int source = containerIndex(d, id);
    if (source < 0 || id == d.mainContainerId) {
        return failure(tr("Cannot remove the main container"));
    }
    if (d.containers[source].locked) {
        return failure(tr("Arrangement is locked"));
    }
    // Preserve opaque entries too: deletion must never discard unavailable data.
    const auto result = returnBatch(d, source, d.containers[source].contents);
    if (!result.ok) {
        return result;
    }
    // A removed group host releases its children; they become top-level
    // containers (their group parent no longer exists).
    for (auto& other : d.containers) {
        if (other.groupParentId == id) {
            other.groupParentId.clear();
            other.dockMode = DockMode::PanelDocked;
        }
    }
    d.containers.removeAt(source);
    return commit(d);
}
ArrangeResult ContainerArrangeController::duplicateEntry(const QString& id,
                                                         const QString& destination, int insertion)
{
    auto d = m_store.snapshot();
    const auto [source, index] = locate(d, id);
    const int target = containerIndex(d, destination);
    if (source < 0 || target < 0) {
        return failure(tr("Entry or destination is unavailable"));
    }
    if (d.containers[source].locked || d.containers[target].locked) {
        return failure(tr("Arrangement is locked"));
    }
    auto entry = d.containers[source].contents[index];
    if (!canDuplicate(entry)) {
        return failure(tr("Singleton and unavailable objects cannot be duplicated"));
    }
    if (insertion < 0 || insertion > d.containers[target].contents.size()) {
        return failure(tr("Invalid insertion position"));
    }
    // A copied LED or web image gets its own 4-char ID.
    entry = ContainerContentRegistry().withNewItemIdentity(entry);
    entry.id = newId();
    entry.returnLocation.reset();
    d.containers[target].contents.insert(insertion, entry);
    return commit(d);
}
bool ContainerArrangeController::canDuplicate(const ContentEntry& entry) const
{
    ContainerContentRegistry registry;
    for (const auto& descriptor : registry.descriptors()) {
        if (descriptor.typeId == entry.typeId && descriptor.singleton) {
            return false;
        }
    }
    const std::unique_ptr<MeterItem> item(
        registry.createMeterItem(entry, nullptr, ContentRenderMode::Validation));
    return bool(item);
}
WorkspaceDocument ContainerArrangeController::workspaceSnapshot() const
{
    return m_store.snapshot();
}
QByteArray ContainerArrangeController::mimeData(const QString& id) const
{
    return QJsonDocument(QJsonObject{{"workspace", m_identity},
                                     {"revision", QString::number(m_store.snapshot().revision)},
                                     {"entry", id}})
        .toJson(QJsonDocument::Compact);
}
ArrangeResult ContainerArrangeController::validateDrop(const QByteArray& data,
                                                       const QString& destination) const
{
    const auto object = QJsonDocument::fromJson(data).object();
    const auto d = m_store.snapshot();
    if (object.value("workspace").toString() != m_identity ||
        object.value("revision").toString() != QString::number(d.revision)) {
        return failure(tr("Stale or foreign workspace drag"));
    }
    const auto [source, index] = locate(d, object.value("entry").toString());
    Q_UNUSED(index);
    const int target = containerIndex(d, destination);
    if (source < 0 || target < 0) {
        return failure(tr("Entry or destination is unavailable"));
    }
    if (d.containers[source].locked || d.containers[target].locked) {
        return failure(tr("Arrangement is locked"));
    }
    return {true, {}};
}
ArrangeResult ContainerArrangeController::drop(const QByteArray& data, const QString& destination,
                                               int insertion)
{
    const auto result = validateDrop(data, destination);
    if (!result.ok) {
        return result;
    }
    return move(QJsonDocument::fromJson(data).object().value("entry").toString(), destination,
                insertion);
}
} // namespace NereusSDR
