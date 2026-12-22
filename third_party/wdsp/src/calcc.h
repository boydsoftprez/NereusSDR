// =================================================================
// Historical PureSignal 2 provenance record retained by NereusSDR
// =================================================================
//
// The block below describes the retired calcc.h predecessor imported from
// Thetis v2.10.3.13 in May 2026.  On 2026-09-22 it was superseded by the
// pinned TAPR OpenHPSDR WDSP 2.10 baseline at
// b02d5bac675dd2f33ec2bab2b339f79a597c47dd.  The current implementation and
// its Nereus compatibility/cancellation changes begin after this historical
// record; the old provenance and notices remain here for attribution only.
// =================================================================

// =================================================================
// third_party/wdsp/src/calcc.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/wdsp/calcc.h @ v2.10.3.13 (commit 501e3f5)
//   Verbatim vendor alongside calcc.c (Phase 3M-4 Task 2).  No
//   NereusSDR-level edits.  Original NR0V GPLv2-or-later license
//   header preserved verbatim below.
// =================================================================

/*  calcc.h

This file is part of a program that implements a Software-Defined Radio.

Copyright (C) 2013, 2016, 2023 Warren Pratt, NR0V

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

*/

// =================================================================
// Modification history (NereusSDR):
//   2026-05-06 — Phase 3M-4 Task 2: vendored verbatim from Thetis
//                v2.10.3.13 @501e3f51 by J.J. Boyd (KG4VCF), with
//                AI-assisted source-first protocol via Anthropic
//                Claude Code. No source-level modifications.
//                Cross-platform compatibility via existing
//                third_party/wdsp/src/linux_port.h shim.
//   2026-05-06 — Phase 3M-4 Task 3 attribution fix: NereusSDR-block
//                "Ported from Thetis source" preamble added above the
//                original NR0V license header, mirroring cfcomp.h.
// =================================================================

/*  calcc.h

This file is part of a program that implements a Software-Defined Radio.

Copyright (C) 2013, 2016, 2023, 2026 Warren Pratt, NR0V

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

// NereusSDR modifications (2026-09-30 notice, J.J. Boyd KG4VCF, with Anthropic
// Claude Code; changes made between 2026-09-22 and 2026-09-30 against the
// pinned TAPR WDSP 2.10 tree at b02d5bac): includes ps3_abi.h, which declares the
// PS3 display bounds and the correction and file-operation calls defined
// in calcc.c and iqc.c.
// The "No NereusSDR-level edits" line in the historical record above
// describes the retired May 2026 Thetis vendor only, not this file.

#ifndef _calcc_h
#define _calcc_h

#include "ps3_abi.h"

typedef struct _calcc* CALCC;

extern CALCC create_calcc(int channel, int runcal, int size, int rate, double hw_scale,
	double moxdelay, double loopdelay, int mox);

extern void destroy_calcc (CALCC a);

extern void flush_calcc (CALCC a);

#include "wdsp_platform.h"

extern PORT void pscc (int channel, int size, double* tx, double* rx);

#endif

