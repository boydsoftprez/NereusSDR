// tests/tst_about_dialog.cpp
#include <QtTest/QtTest>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include "gui/AboutDialog.h"
#ifdef HAVE_WDSP
#include "core/wdsp_api.h"
#endif

using namespace NereusSDR;

class TstAboutDialog : public QObject
{
    Q_OBJECT

private slots:
    void dialogInstantiates()
    {
        AboutDialog dlg;
        QCOMPARE(dlg.windowTitle(), QStringLiteral("About NereusSDR"));
    }

    void hasAuthorCredit()
    {
        AboutDialog dlg;
        bool found = false;
        const auto labels = dlg.findChildren<QLabel*>();
        for (const auto* lbl : labels) {
            if (lbl->text().contains(QStringLiteral("JJ Boyd"))) {
                found = true;
                break;
            }
        }
        QVERIFY2(found, "Expected a QLabel containing 'JJ Boyd'");
    }

    void creditsSigiInBothProjects()
    {
        AboutDialog dlg;
        const QListWidget* roster = dlg.findChild<QListWidget*>();
        QVERIFY(roster);
        bool inNereus = false;
        bool upstream = false;
        bool direct = false;
        for (int row = 0; row < roster->count(); ++row) {
            const QString entry = roster->item(row)->text().trimmed();
            if (entry == QStringLiteral("NereusSDR:")) {
                inNereus = true;
            } else if (entry.startsWith(QStringLiteral("DH1KLM, Sigi "))) {
                if (inNereus) {
                    direct = true;
                } else {
                    upstream = true;
                }
            }
        }
        QVERIFY(upstream);
        QVERIFY(direct);
    }

    void hasContributorLinks()
    {
        AboutDialog dlg;
        const auto labels = dlg.findChildren<QLabel*>();

        QStringList expected = {
            QStringLiteral("ramdor/Thetis"),
            QStringLiteral("ten9876/AetherSDR"),
            QStringLiteral("mi0bot/OpenHPSDR-Thetis"),
            QStringLiteral("TAPR/OpenHPSDR-wdsp"),
            QStringLiteral("g0orx/wdsp"),
        };

        for (const auto& slug : expected) {
            bool found = false;
            for (const auto* lbl : labels) {
                if (lbl->text().contains(slug)) {
                    found = true;
                    break;
                }
            }
            QVERIFY2(found, qPrintable(QStringLiteral("Missing link for %1").arg(slug)));
        }
    }

    static QString wdspName()
    {
#ifdef HAVE_WDSP
        char info[128] = {};
        GetWDSPBuildInfo(info, sizeof(info));
        return QString::fromUtf8(info).section(QLatin1Char(' '), 0, 1);
#else
        return QStringLiteral("WDSP");
#endif
    }

    void hasLibraryCards()
    {
        AboutDialog dlg;
        const auto labels = dlg.findChildren<QLabel*>();

        QStringList libs = {
            QStringLiteral("Qt 6"),
            QStringLiteral("FFTW3"),
            // "WDSP 2.2.0", as WDSP's own build line begins.
            wdspName(),
        };

        for (const auto& lib : libs) {
            bool found = false;
            for (const auto* lbl : labels) {
                if (lbl->text().contains(lib)) {
                    found = true;
                    break;
                }
            }
            QVERIFY2(found, qPrintable(QStringLiteral("Missing library card: %1").arg(lib)));
        }
    }

    // R-DV-15
    void creditsTheDigitalVoiceLibraries()
    {
        AboutDialog dlg;
        QString text;
        for (const auto* lbl : dlg.findChildren<QLabel*>()) {
            text += lbl->text() + QLatin1Char('\n');
        }
        for (const char* credit : {"NORA by Pieter Ibelings (N4IP)", "PACE by Pieter Ibelings (N4IP)",
                                   "MONDRIAN by Pieter Ibelings (N4IP)"}) {
            QVERIFY2(text.contains(QLatin1String(credit)), credit);
        }
    }

    void okButtonCloses()
    {
        AboutDialog dlg;
        auto* okBtn = dlg.findChild<QPushButton*>();
        QVERIFY(okBtn);
        QCOMPARE(okBtn->text(), QStringLiteral("OK"));

        QTest::mouseClick(okBtn, Qt::LeftButton);
        QCOMPARE(dlg.result(), static_cast<int>(QDialog::Accepted));
    }
};

QTEST_MAIN(TstAboutDialog)
#include "tst_about_dialog.moc"
