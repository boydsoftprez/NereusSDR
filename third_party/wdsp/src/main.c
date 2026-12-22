/*  main.c

This file is part of a program that implements a Software-Defined Radio.

Copyright (C) 2013, 2026 Warren Pratt, NR0V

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

warren@pratt.one

*/

// Modification history (NereusSDR):
//   2026-12-20 - J.J. Boyd (KG4VCF), with OpenAI Codex assistance.
//   Integrated with TAPR WDSP 2.2.0 [@92e842f]. See WDSP-PROVENANCE.md.
//   2026-12-21 - J.J. Boyd (KG4VCF), with OpenAI Codex assistance.
//   Publish exit after the last channel access, following Joe Torrey (WD5Y), #915.

// NereusSDR modifications (2026-09-23, J.J. Boyd KG4VCF, with Anthropic
// Claude Code): the worker takes and releases csDSP for each block through
// dsplock.c (WdspWorkerEnter/WdspWorkerLeave) so waiting control calls get a
// bounded turn. After its loop ends the worker signals channel teardown
// through dsplock.c (WdspWorkerExited), so pre_main_destroy frees nothing
// while a block is still running. A processed block starts with dsplock.c's
// test-only process delay (WdspWorkerTestProcessDelay; off by default).
// Source DSP flow and all upstream attribution are retained.

#include "comm.h"

void wdspmain (void *pargs)
{
	DWORD taskIndex = 0;
	HANDLE hTask = AvSetMmThreadCharacteristics(TEXT("Pro Audio"), &taskIndex);
	if (hTask != 0) AvSetMmThreadPriority(hTask, 2);
	else SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
	flush_to_zero_on ();

	int channel = (int)(uintptr_t)pargs;
#ifdef _WIN32
	wdsp_set_thread_name ("Wchan", channel);
#endif
	while (_InterlockedAnd (&ch[channel].run, 1))
	{
		WaitForSingleObject(ch[channel].iob.p->Sem_BuffReady,INFINITE);
		WdspWorkerEnter (channel);
		if (!_InterlockedAnd (&ch[channel].iob.p->exec_bypass, 1))
		{
			WdspWorkerTestProcessDelay (channel);
			switch (ch[channel].type)
			{
			case 0:
				if (dexchange (channel, rxa[channel].outbuff, rxa[channel].inbuff))
					xrxa (channel);
				break;
			case 1:
				if (dexchange (channel, txa[channel].outbuff, txa[channel].inbuff))
					xtxa (channel);
				break;
			case 31:

				break;
			}
		}
		WdspWorkerLeave (channel);
	}
	if (hTask != 0) AvRevertMmThreadCharacteristics (hTask);
	// WD5Y main.c:64-66 [@c018c3b]. Teardown may retire the I/O
	// buffers as soon as the counted exit is visible. Release the live
	// bit after the event so it covers every use of those buffers.
	SetEvent (ch[channel].iob.p->Evt_MainExited);
	InterlockedBitTestAndReset (&ch[channel].main_alive, 0);
	WdspWorkerExited (channel);
}

void create_main (int channel)
{
	switch (ch[channel].type)
	{
	case 0:
		create_rxa (channel);
		break;
	case 1:
		create_txa (channel);
		break;
	case 31:
		
		break;
	}
}

void destroy_main (int channel)
{
	switch (ch[channel].type)
	{
	case 0:
		destroy_rxa (channel);
		break;
	case 1:
		destroy_txa (channel);
		break;
	case 31:
		
		break;
	}
}

void flush_main (int channel)
{
	switch (ch[channel].type)
	{
	case 0:
		flush_rxa (channel);
		break;
	case 1:
		flush_txa (channel);
		break;
	case 31:
		
		break;
	}
}

void setInputSamplerate_main (int channel)
{
	switch (ch[channel].type)
	{
	case 0:
		setInputSamplerate_rxa (channel);
		break;
	case 1:
		setInputSamplerate_txa (channel);
		break;
	case 31:

		break;
	}
}

void setOutputSamplerate_main (int channel)
{
	switch (ch[channel].type)
	{
	case 0:
		setOutputSamplerate_rxa (channel);
		break;
	case 1:
		setOutputSamplerate_txa (channel);
		break;
	case 31:

		break;
	}
}

void setDSPSamplerate_main (int channel)
{
	switch (ch[channel].type)
	{
	case 0:
		setDSPSamplerate_rxa (channel);
		break;
	case 1:
		setDSPSamplerate_txa (channel);
		break;
	case 31:

		break;
	}
}

void setDSPBuffsize_main (int channel)
{
	switch (ch[channel].type)
	{
	case 0:
		setDSPBuffsize_rxa (channel);
		break;
	case 1:
		setDSPBuffsize_txa (channel);
		break;
	case 31:

		break;
	}
}

int getMinNC_main (int channel)
{
	switch (ch[channel].type)
	{
	case 0:
		return getMinNC_rxa (channel);
	case 1:
		return getMinNC_txa (channel);
	default:
		return WDSP_MAX_NC;
	}
}
