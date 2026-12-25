// =================================================================
// tests/tst_slice_apf.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/radio.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
// =================================================================

//=================================================================
// radio.cs
//=================================================================
// PowerSDR is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2020  Doug Wigley
// Copyright (C) 2019-2026  Richard Samphire
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//=================================================================
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

#include <QtTest/QtTest>
#include "models/SliceModel.h"

using namespace NereusSDR;

class TestSliceApf : public QObject {
    Q_OBJECT

private slots:
    // ── apfEnabled ───────────────────────────────────────────────────────────

    void apfEnabledDefaultIsFalse() {
        // From Thetis radio.cs:1910 — rx_apf_run default = false
        SliceModel s;
        QCOMPARE(s.apfEnabled(), false);
    }

    void setApfEnabledStoresValue() {
        SliceModel s;
        s.setApfEnabled(true);
        QCOMPARE(s.apfEnabled(), true);
    }

    void setApfEnabledEmitsSignal() {
        SliceModel s;
        QSignalSpy spy(&s, &SliceModel::apfEnabledChanged);
        s.setApfEnabled(true);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toBool(), true);
    }

    void setApfEnabledNoSignalOnSameValue() {
        SliceModel s;
        s.setApfEnabled(true);
        QSignalSpy spy(&s, &SliceModel::apfEnabledChanged);
        s.setApfEnabled(true);  // same value — no signal
        QCOMPARE(spy.count(), 0);
    }

    void setApfEnabledToggleRoundTrip() {
        SliceModel s;
        s.setApfEnabled(true);
        s.setApfEnabled(false);
        QCOMPARE(s.apfEnabled(), false);
    }

    // ── apfTuneHz ────────────────────────────────────────────────────────────

    void apfTuneHzDefaultIsZero() {
        // Neutral default — zero tune offset (no CW pitch shift)
        SliceModel s;
        QCOMPARE(s.apfTuneHz(), 0);
    }

    void setApfTuneHzStoresValue() {
        SliceModel s;
        s.setApfTuneHz(100);
        QCOMPARE(s.apfTuneHz(), 100);
    }

    void setApfTuneHzEmitsSignal() {
        SliceModel s;
        QSignalSpy spy(&s, &SliceModel::apfTuneHzChanged);
        s.setApfTuneHz(50);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toInt(), 50);
    }

    void setApfTuneHzNoSignalOnSameValue() {
        SliceModel s;
        s.setApfTuneHz(100);
        QSignalSpy spy(&s, &SliceModel::apfTuneHzChanged);
        s.setApfTuneHz(100);  // same value — no signal
        QCOMPARE(spy.count(), 0);
    }

    // ── apfType, apfBandwidthHz, apfGain ─────────────────────────────────────

    void apfFilterDefaults() {
        const SliceModel s;
        QCOMPARE(s.apfType(), ControlRanges::kApfTypeGaussian);
        QCOMPARE(s.apfBandwidthHz(), 150);
        QCOMPARE(s.apfGain(), 0);
    }

    void apfValuesAreHeldToThetisRanges() {
        SliceModel s;
        s.setApfTuneHz(900);
        QCOMPARE(s.apfTuneHz(), 250);
        s.setApfBandwidthHz(600);
        QCOMPARE(s.apfBandwidthHz(), 150);
        s.setApfBandwidthHz(1);
        QCOMPARE(s.apfBandwidthHz(), 10);
        s.setApfType(9);
        QCOMPARE(s.apfType(), 3);
        s.setApfGain(-5);
        QCOMPARE(s.apfGain(), 0);
        s.setApfGain(500);
        QCOMPARE(s.apfGain(), 100);
    }
};

QTEST_MAIN(TestSliceApf)
#include "tst_slice_apf.moc"
