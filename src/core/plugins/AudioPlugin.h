// src/core/plugins/AudioPlugin.h

// --- From src/core/strip/AudioPlugin.h ---
// =================================================================
// src/core/strip/AudioPlugin.h  (Longpath)
// =================================================================
//
// Longpath-original.
//
// Ein fremdes Effektgeraet in unserer Kette -- als ZUSATZ, nie als
// Weg.
//
// Die Ansage des Betreibers am 2026-10-09, und sie steht hier, damit
// sie niemand aufweicht: „will das unabhaengig machen [...] plugins
// koennen nur als option zusaetzlich gelten, wenn gewollt. ist nicht
// der standard."
//
// Daraus folgen drei Regeln, die jede spaetere Aenderung einhalten
// muss:
//
//   1. Leer ist der Normalfall. Wer nie einen Einschub befuellt,
//      merkt von alledem nichts -- kein Suchlauf beim Start, kein
//      Reiter, der sich aufdraengt, keine Rechenzeit. Die acht
//      eigenen Stufen bleiben, was Longpath kann.
//   2. Ein fehlendes Plugin ist kein Fehler. Wird eine Einstellung
//      auf einem Rechner geoeffnet, auf dem das Plugin nicht
//      installiert ist, bleibt der Einschub eben leer und die Kette
//      klingt wie ohne ihn. Keine Warnung beim Start, keine Sperre.
//   3. Fremder Code steht unter demselben Verdacht wie der Mikrofon-
//      eingang. StripChain prueft nach jeder Stufe auf Werte, die
//      keine Zahlen sind, und setzt die Stufe zurueck, wenn sie
//      welche liefert. Fuer ein Plugin gilt das erst recht: es ist
//      das einzige Stueck in dieser Kette, das wir nicht gelesen
//      haben.
//
// Diese Schnittstelle ist bewusst winzig. Sie kennt keine Fenster und
// keine Zeichenflaechen: die Parameter werden ausgelesen und in
// unseren eigenen Reglern dargestellt. Das ist kein Notbehelf,
// sondern die Entscheidung -- es haelt den Hausstil, es laeuft
// plattformgleich, und es umgeht das Einbetten fremder Ansichten in
// Qt, an dem solche Vorhaben ueblicherweise scheitern. Der Preis ist
// ehrlich zu nennen: ein Plugin, dessen Koennen in seiner Oberflaeche
// steckt -- ein gezeichneter Entzerrerverlauf etwa --, ist hier eine
// Liste von Zahlen.
//
// =================================================================
// Modification history (Longpath):
//   2026-10-09 — Created in C++20/Qt6, AI-assisted via Anthropic
//                 Claude (Claude Code), operator Martin Fischer.
// =================================================================

// =================================================================
// src/core/plugins/AudioPlugin.h  (NereusSDR)
// =================================================================
//
// Ported from Longpath source:
//   src/core/strip/AudioPlugin.h
//   at revision bb9f675c1904cc791b32a907de6cb3b554ac31ea,
//   https://github.com/oe5sos/Longpath, primary author Martin Fischer
//   (OE5SOS). The upstream banner is copied above.
//
//   Upstream source has no top-of-file copyright or GPL header; the
//   project-level LICENSE (GPLv3) applies.
//
//   Namespace Longpath becomes NereusSDR. Longpath runs the interface
//   in its transmit chain, in mono; NereusSDR runs it on receive, after
//   WDSP, in stereo (docs/architecture/2026-12-19-rx-vst3-plugins-design.md).
//   Every upstream comment is kept as it is; the line marked [en] under
//   each is a NereusSDR translation, not upstream text. Members marked
//   NereusSDR are additions.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-19 - Ported in C++20/Qt6 for NereusSDR by Brian Sutton
//                 (W4KZO), AI-assisted via Anthropic Claude Code.
//                 Added processStereo (with a mono fallback), the
//                 plugin's own window as a native view the GUI attaches
//                 (editorSize, attachEditor, detachEditor), parameter
//                 display text, PluginDescriptor::path and pumpMainThread.
// =================================================================

#pragma once

#include <QByteArray>
#include <QSize>
#include <QString>
#include <QVector>

#include <functional>
#include <memory>

namespace NereusSDR {

// From Longpath src/core/strip/AudioPlugin.h:59-67 [@bb9f675c]
// Was auf diesem Rechner zu haben ist. Der Bezeichner ist das, was in
// die Einstellungen geschrieben wird; er muss einen Neustart und ein
// Programmupdate ueberleben, also ist es nicht der Anzeigename.
// [en] What this computer has. The identifier is what goes into the
// [en] settings; it must survive a restart and an update, so it is not
// [en] the display name. NereusSDR: "vst3:<class id>".
struct PluginDescriptor {
    QString identifier;    // z. B. "au:aufx:dely:appl"
    QString name;          // "AUDelay"
    QString vendor;        // "Apple"
    QString format;        // "AU"
    QString path;          // NereusSDR: the module on disk, for loading
};

// From Longpath src/core/strip/AudioPlugin.h:69-78 [@bb9f675c]
// Ein Regler des Plugins, so wie es ihn selbst beschreibt.
// [en] One of the plugin's controls, as the plugin describes it.
// NereusSDR: values are the plugin's normalized 0..1 (minValue 0,
// maxValue 1); parameterText() gives the plugin's own words for one.
struct PluginParameter {
    quint32 id{0};
    QString name;
    QString unit;          // leer, wenn das Plugin keine nennt
    float   minValue{0.0f};
    float   maxValue{1.0f};
    float   defaultValue{0.0f};
    bool    isSwitch{false};   // an/aus statt Regler
    int     stepCount{0};      // NereusSDR: 0 continuous, n discrete steps
};

// From Longpath src/core/strip/AudioPlugin.h:80-130 [@bb9f675c]
class AudioPlugin {
public:
    virtual ~AudioPlugin() = default;

    virtual PluginDescriptor descriptor() const = 0;

    // Hauptfaden. Vor dem ersten process(), und bei jeder
    // Ratenaenderung. false heisst: dieses Plugin laeuft hier nicht
    // (falsche Kanalzahl, abgelehnte Rate) -- der Einschub bleibt
    // dann leer, und das ist kein Fehler.
    // [en] Main thread. Before the first process(), and on every rate
    // [en] change. false means this plugin does not run here (wrong
    // [en] channel count, rate refused): the slot stays empty, and that
    // [en] is not an error.
    virtual bool prepare(double sampleRate, int maxBlockFrames) = 0;

    // Audiofaden. Einkanalig, an Ort und Stelle. Darf blockieren so
    // wenig wie jede andere Stufe -- was ein fremdes Plugin daraus
    // macht, koennen wir nicht erzwingen, nur ueberwachen.
    // [en] Audio thread. One channel, in place. May block as little as
    // [en] any other stage: what a foreign plugin does with that we
    // [en] cannot enforce, only watch.
    virtual void processMono(float* samples, int frames) noexcept = 0;

    // NereusSDR: audio thread, two channels in place. The default is for
    // a plugin that runs in mono only (prefersMono): L and R are mixed
    // into left, processed, and the result written to both, as DFNR does
    // (src/core/DeepFilterFilter.h:56-60). No allocation.
    virtual void processStereo(float* left, float* right, int frames) noexcept
    {
        for (int i = 0; i < frames; ++i) {
            left[i] = 0.5f * (left[i] + right[i]);
        }
        processMono(left, frames);
        for (int i = 0; i < frames; ++i) {
            right[i] = left[i];
        }
    }

    // NereusSDR: true when prepare() settled on one channel.
    virtual bool prefersMono() const { return true; }

    // NereusSDR: main thread only. A VST3 plugin is reset through
    // setActive, which is not for the audio thread (plan, corrections).
    virtual void reset() noexcept = 0;

    virtual QVector<PluginParameter> parameters() const = 0;
    virtual float parameterValue(quint32 id) const = 0;
    virtual void  setParameterValue(quint32 id, float value) = 0;

    // NereusSDR: the plugin's own words for a value ("12.0 dB").
    virtual QString parameterText(quint32 /*id*/, float value) const
    {
        return QString::number(static_cast<double>(value), 'f', 2);
    }

    // Der ganze Zustand des Plugins, zum Mitspeichern im Profil.
    // Leer, wenn das Plugin keinen hergibt -- dann werden beim
    // Wiederherstellen die einzelnen Parameter gesetzt, was fuer fast
    // alles reicht.
    // [en] The plugin's whole state, saved with the profile. Empty when
    // [en] the plugin gives none; then restoring sets the parameters one
    // [en] by one, which is enough for almost everything.
    virtual QByteArray saveState() const { return {}; }
    virtual bool restoreState(const QByteArray&) { return false; }

    // ── Die eigene Oberflaeche des Plugins ──────────────────────────
    //
    // Nachgereicht am 2026-10-09: „haette gehofft, dass die plugins
    // ev. graphisch vorhanden sind." Der Einwand ist berechtigt --
    // bei einem Entzerrer steckt das halbe Werkzeug in der
    // Zeichnung.
    //
    // Die Entscheidung oben bleibt trotzdem stehen: unsere eigenen
    // Regler sind nicht das schlechtere Fenster, sondern das, was
    // auch dann noch da ist, wenn ein Plugin keine Oberflaeche
    // mitbringt -- und das Einzige, was spaeter auf Windows und
    // Linux gleich aussieht. Das Fenster kommt DANEBEN, nicht an
    // ihre Stelle.
    // [en] The plugin's own window. Added 2026-10-09 after the operator
    // [en] hoped the plugins would show graphically; fair, since half an
    // [en] equalizer is its drawing. The decision above stands: our own
    // [en] controls are what is still there when a plugin has no window,
    // [en] and the only thing that looks the same on every platform. The
    // [en] window comes BESIDE them, not instead of them.
    virtual bool hasEditor() const { return false; }
    virtual bool showEditor(const QString& /*title*/) { return false; }
    virtual void closeEditor() {}

    // NereusSDR: the window is opened by the GUI (Rule R1: no GUI header
    // here). It asks for the view's size, makes a native window, and
    // attaches the view to its native handle (NSView*, HWND or an X11
    // window id). onResize is called when the plugin asks to change size.
    virtual QSize editorSize() const { return {}; }
    virtual bool attachEditor(void* /*nativeParent*/,
                              std::function<void(QSize)> /*onResize*/)
    {
        return false;
    }
    virtual void detachEditor() {}

    // NereusSDR: main thread, called about every 50 ms while the plugin is
    // loaded. Hands the plugin's own output parameter changes (meters,
    // values it moved itself) to its controller and to our controls.
    virtual void pumpMainThread() {}

    // Wie viele Rahmen Verzoegerung das Plugin meldet. Beim Senden
    // belanglos, beim Mithoeren nicht -- deshalb wird es angezeigt.
    // [en] How many frames of delay the plugin reports. Irrelevant when
    // [en] sending, not when listening, so it is shown.
    virtual int latencyFrames() const { return 0; }
};

// From Longpath src/core/strip/AudioPlugin.h:132-151 [@bb9f675c]
// Der Suchlauf. Laeuft NICHT beim Programmstart, sondern erst, wenn
// jemand die Einschubseite aufmacht oder ein gespeichertes Plugin
// gesucht wird (Regel 1).
// [en] The scan. It does NOT run at startup, only when someone opens
// [en] the plugin page or a saved plugin is looked for (rule 1).
// NereusSDR: implemented in PluginHost.cpp, through the scan helper.
namespace PluginHost {

// Alle Effekte, die dieser Rechner anbietet, nach Namen sortiert.
// Auf Windows und Linux heute leer: dort fehlt der Wirt noch, und
// eine leere Liste ist die ehrliche Antwort darauf.
// [en] Every effect this computer offers, sorted by name. Empty today
// [en] on Windows and Linux: the host is missing there, and an empty
// [en] list is the honest answer. (NereusSDR: VST3 on all three.)
QVector<PluginDescriptor> scan();

// Lade eines. Gibt nullptr zurueck, wenn es nicht da ist -- siehe
// Regel 2, das ist der Normalfall auf einem anderen Rechner.
// [en] Load one. Returns nullptr when it is not there; see rule 2,
// [en] that is the normal case on another computer.
std::unique_ptr<AudioPlugin> load(const QString& identifier);

// Ob auf dieser Plattform ueberhaupt ein Wirt eingebaut ist. Die
// Oberflaeche sagt damit „hier gibt es das nicht" statt „hier ist
// nichts installiert" -- zwei verschiedene Tatsachen.
// [en] Whether this platform has a host built in at all. The UI then
// [en] says "not here" rather than "nothing installed": two different
// [en] facts.
bool available();

} // namespace PluginHost

} // namespace NereusSDR
