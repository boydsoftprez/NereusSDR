// no-port-check: WDSP upstream header (TAPR v1.29) carrying the
// NR0V / G0ORX/N6LYT copyright line.  Vendored verbatim with only the
// cross-platform shim macro tweaks documented in the modification
// history below; not a Thetis port, attribution already lives in the
// preserved header copyright block.
//
// NereusSDR modification history:
//   2026-09-23 - Declare the thread-start hook (WDSPSetThreadStartHook) and
//                the thread kinds it reports, so the application can name,
//                place and prioritise each channel's worker and flush
//                threads as they start (R-R3-41). J.J. Boyd (KG4VCF), with
//                AI assistance from Anthropic Claude Code.
//   2026-09-23 - WDSP_THREAD_WORKER_EXIT: the hook also hears from a channel
//                worker just before it ends, so the application forgets
//                its thread ID (R-R3-41). J.J. Boyd (KG4VCF), with AI
//                assistance from Anthropic Claude Code.

/*  linux_port.h

This file is part of a program that implements a Software-Defined Radio.

Copyright (C) 2013 Warren Pratt, NR0V and John Melton, G0ORX/N6LYT

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at  

warren@wpratt.com
john.d.melton@googlemail.com

*/

// Modification history (NereusSDR):
//   2026-12-20 - J.J. Boyd (KG4VCF), with OpenAI Codex assistance.
//   Integrated with TAPR WDSP 2.2.0 [@92e842f]. See WDSP-PROVENANCE.md.

#pragma once
#include "wdsp_platform.h"

// NereusSDR: the kinds of WDSP thread wdsp_beginthread reports to the
// thread-start hook. A channel's worker (wdspmain) is reported by the
// channel's type (1 = TX, anything else = RX); flushChannel is the channel's
// flush thread. Other WDSP threads are named but not reported. Macros, like
// the rest of this header, because it has no include guard.
#define WDSP_THREAD_RX_MAIN 1
#define WDSP_THREAD_TX_MAIN 2
#define WDSP_THREAD_FLUSH 3
// NereusSDR: a channel worker reports this kind, on itself, just after its
// start routine returns and before the thread ends.
#define WDSP_THREAD_WORKER_EXIT 4

// NereusSDR: install (or, with 0, remove) a function each reported WDSP
// thread calls once on itself, before its start routine runs, with its kind
// and channel; a channel worker calls it once more, with
// WDSP_THREAD_WORKER_EXIT, after its start routine returns. The hook runs on the new thread; it must not wait for the
// thread that created it. Not built on Windows, where WDSP threads start
// through the platform _beginthread.
void WDSPSetThreadStartHook (void (*hook)(int kind, int channel));

void WdspRunThread (void (*fn)(void*), void* arg);
