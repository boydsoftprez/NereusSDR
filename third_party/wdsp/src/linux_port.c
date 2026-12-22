/*  linux_port.c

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

// no-port-check: Existing vendored TAPR WDSP POSIX shim, registered in
// docs/attribution/WDSP-PROVENANCE.md and checked by the WDSP header verifier.
// The local semaphore namespace repair below introduces no new Thetis port.
// NereusSDR modification history:
//   2026-09-21 — Make macOS semaphore names process-unique and unlink them
//                immediately after creation so concurrent NereusSDR/Qt test
//                processes cannot collide in the POSIX semaphore namespace.
//                J.J. Boyd (KG4VCF), with AI assistance from OpenAI Codex.
//   2026-09-23 - Keep this file's EnterCriticalSection definition the real
//                platform call: comm.h now redirects WDSP lock entry to
//                dsplock.c's WdspEnterCS, so the redirect is undefined here.
//                J.J. Boyd (KG4VCF), with AI assistance from Anthropic
//                Claude Code.
//   2026-09-23 - wdsp_beginthread starts each thread through a small
//                trampoline that names it on itself ("WDSP rx0",
//                "WDSP tx5", "WDSP flush0"; plain "WDSP" otherwise), gives a
//                channel worker user-interactive QoS on macOS, and calls the
//                application's thread-start hook (WDSPSetThreadStartHook)
//                for channel workers and flush threads before the start
//                routine runs (R-R3-41). Thread start only; no DSP change.
//                J.J. Boyd (KG4VCF), with AI assistance from Anthropic
//                Claude Code.
//   2026-09-23 - A channel worker also calls the hook with
//                WDSP_THREAD_WORKER_EXIT once its start routine returns,
//                so the application forgets a finished worker before its
//                thread ID can be reused (R-R3-41). No DSP change.
//                J.J. Boyd (KG4VCF), with AI assistance from Anthropic
//                Claude Code.

#include "linux_port.h"
#include "comm.h"

#ifdef __APPLE__
#include <pthread/qos.h>
#endif

// NereusSDR: the application's thread-start hook (0 = none). Written by
// WDSPSetThreadStartHook, read once by each new thread.
static void (*wdsp_thread_start_hook)(int kind, int channel) = 0;

PORT void WDSPSetThreadStartHook (void (*hook)(int kind, int channel))
{
	__atomic_store_n(&wdsp_thread_start_hook, hook, __ATOMIC_RELEASE);
}

void WdspRunThread (void (*fn)(void*), void* arg)
{
	int kind = 0;
	int channel = -1;
	char name[16];
	void (*hook)(int, int);

	if (fn == wdspmain) {
		channel = (int)(uintptr_t)arg;
		kind = ch[channel].type == 1 ? WDSP_THREAD_TX_MAIN : WDSP_THREAD_RX_MAIN;
		snprintf(name, sizeof(name), "WDSP %s%d",
			kind == WDSP_THREAD_TX_MAIN ? "tx" : "rx", channel);
	} else if (fn == flushChannel) {
		channel = (int)(uintptr_t)arg;
		kind = WDSP_THREAD_FLUSH;
		snprintf(name, sizeof(name), "WDSP flush%d", channel);
	} else {
		snprintf(name, sizeof(name), "WDSP");
	}
#ifdef __APPLE__
	pthread_setname_np(name);
	if (kind == WDSP_THREAD_RX_MAIN || kind == WDSP_THREAD_TX_MAIN)
		pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#else
	pthread_setname_np(pthread_self(), name);
#endif
	hook = __atomic_load_n(&wdsp_thread_start_hook, __ATOMIC_ACQUIRE);
	if (hook != 0 && kind != 0)
		hook(kind, channel);
	fn(arg);
	// NereusSDR: a worker is gone once wdspmain returns; say so while this
	// thread's ID is still its own.
	if (kind == WDSP_THREAD_RX_MAIN || kind == WDSP_THREAD_TX_MAIN)
	{
		hook = __atomic_load_n(&wdsp_thread_start_hook, __ATOMIC_ACQUIRE);
		if (hook != 0)
			hook(WDSP_THREAD_WORKER_EXIT, channel);
	}
}
