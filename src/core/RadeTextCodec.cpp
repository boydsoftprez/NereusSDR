// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/core/RadeTextCodec.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR - RadeTextCodec: encode and decode of the callsign FreeDV
// carries in a RADE end-of-over frame.
//
// Ported from freedv-gui's pipeline, now freedv-backend
// src/pipeline/rade_text.cpp [@f02e7e9]. The character set, CRC-8, bit
// packing, LDPC(112,56), interleaver, QPSK mapping, filler symbols,
// noise estimate and symbol normalisation follow upstream line for line,
// so a NereusSDR station and a FreeDV station decode each other's
// callsigns (tst_rade_text_codec checks this against vectors the upstream
// code produced).
//
// License (upstream):
//   - freedv-backend (https://github.com/tmiw/freedv-backend) is the
//     freedv-gui audio pipeline and reporting code split out of
//     freedv-gui (https://github.com/drowe67/freedv-gui), which now builds
//     it (freedv-gui cmake/BuildFreeDVBackend.cmake). Its root LICENSE is
//     BSD-2-Clause, Copyright (c) 2026, Mooneer Salem. Each file carries
//     the BSD-2-Clause-style header reproduced verbatim below per the
//     upstream redistribution clause.
//
// BSD-2-Clause is GPL-compatible by its own terms. NereusSDR ships under
// GPLv3.
//
// --- From freedv-backend src/pipeline/rade_text.cpp [@f02e7e9] ---
//==========================================================================
// Name:            rade_text.cpp
//
// Purpose:         Handles reliable text (e.g. text with FEC).
// Created:         August 15, 2021
// Authors:         Mooneer Salem
//
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions
// are met:
//
// - Redistributions of source code must retain the above copyright
// notice, this list of conditions and the following disclaimer.
//
// - Redistributions in binary form must reproduce the above copyright
// notice, this list of conditions and the following disclaimer in the
// documentation and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
// ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
// LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
// A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER
// OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
// EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
// PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
// LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
// NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
// SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
//
//==========================================================================
//
// --- From freedv-gui src/gui/util/Callsign.cpp [v3.0.0] ---
//==========================================================================
// Name:            Callsign.cpp
// Purpose:         Which callsigns reporting accepts.
//
// License:
//
//  This program is free software; you can redistribute it and/or modify
//  it under the terms of the GNU Lesser General Public License version 2.1,
//  as published by the Free Software Foundation.  This program is
//  distributed in the hope that it will be useful, but WITHOUT ANY
//  WARRANTY; without even the implied warranty of MERCHANTABILITY or
//  FITNESS FOR A PARTICULAR PURPOSE.  See the GNU Lesser General Public License
//  for more details.
//
//  You should have received a copy of the GNU Lesser General Public License
//  along with this program; if not, see <http://www.gnu.org/licenses/>.
//
//==========================================================================
//
// =================================================================
// Modification history (NereusSDR):
//   2026-09-28  J.J. Boyd / KG4VCF  RADE end-of-over callsigns. Port of
//                 rade_text.cpp [@f02e7e9] into namespace
//                 NereusSDR::radetext. NereusSDR divergences, none of
//                 which changes a symbol sent or a callsign decoded:
//                 (1) the stats path (raw and coded BER against the
//                 file-scope LastEncodedLDPC / LastLDPCAsBits of the last
//                 local transmission, and the unused-EOO bit counts) and
//                 the ulog lines are dropped, as is the RMS computed only
//                 for a log line; (2) the rade_text_t object, its callback
//                 and create/destroy are replaced by generateTxString and
//                 decodeRx (see RadeTextCodec.h); (3) received symbols are
//                 copied into a local buffer instead of the object's
//                 inbound_pending_syms / inbound_pending_amps.
//                 AI tooling: Anthropic Claude Code.
//   2026-12-13  J.J. Boyd / KG4VCF with OpenAI Codex.
//                 Treat missing payload symbols as erasures.
//   2027-01-01  J.J. Boyd / KG4VCF  RADE V2 callsigns. Port of the streamed
//                 text of rade_text.cpp [@0612054] (same header) into
//                 namespace stream, and of freedv-gui's Callsign::IsValid.
//                 RADE V1's functions are unchanged. Divergences, none of
//                 which changes a symbol sent or a text decoded: the send
//                 and receive halves of the object are two classes; the
//                 bit error counts, the log lines, the locks and the
//                 callback are left out, as is the second decode of a
//                 combined block that freedv-gui never turns on; a symbol
//                 that is not a finite number counts as one with no
//                 information. AI tooling: Anthropic Claude Code.
// =================================================================

#include "core/RadeTextCodec.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstring>

#include <QRegularExpression>

#include "core/RadeLdpc.h"

namespace NereusSDR::radetext {

namespace {

using radeldpc::LdpcComp;

// From freedv-backend src/pipeline/rade_text.cpp:55-56 [@f02e7e9]
/* Two bytes of text/CRC equal four bytes of LDPC(112,56). */
constexpr int RADE_TEXT_BYTES_PER_ENCODED_SEGMENT = 8;

// From freedv-backend src/pipeline/rade_text.cpp:111-152 [@f02e7e9]
// 6 bit character set for text field use:
// 0: ASCII null
// 1-9: ASCII 38-46
// 10-19: ASCII '0'-'9'
// 20-45: ASCII 'A'-'Z'
// 46: ASCII '/'
// 47: ASCII ' '
void convert_callsign_to_ota_string_(const char *input, char *output, int maxLength)
{
    assert(input != NULL);
    assert(output != NULL);
    assert(maxLength >= 0);

    int outidx = 0;
    for (size_t index = 0; index < (size_t)maxLength; index++)
    {
        if (input[index] == 0)
            break;

        if (input[index] >= 38 && input[index] <= 46)
        {
            output[outidx++] = input[index] - 37;
        }
        else if (input[index] == '/')
        {
            output[outidx++] = 46;
        }
        else if (input[index] >= '0' && input[index] <= '9')
        {
            output[outidx++] = input[index] - '0' + 10;
        }
        else if (input[index] >= 'A' && input[index] <= 'Z')
        {
            output[outidx++] = input[index] - 'A' + 20;
        }
        else if (input[index] >= 'a' && input[index] <= 'z')
        {
            output[outidx++] = toupper(input[index]) - 'A' + 20;
        }
    }
    output[outidx] = 0;
}

// From freedv-backend src/pipeline/rade_text.cpp:154-184 [@f02e7e9]
void convert_ota_string_to_callsign_(const char *input, char *output, int maxLength)
{
    assert(input != NULL);
    assert(output != NULL);
    assert(maxLength >= 0);

    int outidx = 0;
    for (size_t index = 0; index < (size_t)maxLength; index++)
    {
        if (input[index] == 0)
            break;

        if (input[index] >= 1 && input[index] <= 9)
        {
            output[outidx++] = input[index] + 37;
        }
        else if (input[index] >= 10 && input[index] <= 19)
        {
            output[outidx++] = input[index] - 10 + '0';
        }
        else if (input[index] >= 20 && input[index] <= 45)
        {
            output[outidx++] = input[index] - 20 + 'A';
        }
        else if (input[index] == 46)
        {
            output[outidx++] = '/';
        }
    }
    output[outidx] = 0;
}

// From freedv-backend src/pipeline/rade_text.cpp:186-219 [@f02e7e9]
char calculateCRC8_(char *input, int length)
{
    assert(input != NULL);
    assert(length >= 0);

    unsigned char generator = 0x1D;
    unsigned char crc = 0x00; /* start with 0 so first byte can be 'xored' in */

    while (length > 0)
    {
        unsigned char ch = *input++;
        length--;

        // Break out if we see a null.
        if (ch == 0)
            break;

        crc ^= ch; /* XOR-in the next input byte */

        for (int i = 0; i < 8; i++)
        {
            if ((crc & 0x80) != 0)
            {
                crc = (unsigned char)((crc << 1) ^ generator);
            }
            else
            {
                crc <<= 1;
            }
        }
    }

    return crc;
}

// From freedv-backend src/pipeline/rade_text.cpp:221-240 [@f02e7e9]
constexpr int INTERLEAVER_B = 37;
void deinterleave_comp(LdpcComp* out, const LdpcComp* in, int syms)
{
    for (int index = 0; index < syms; index++)
    {
        int newIndex = (INTERLEAVER_B * index) % syms;
        out[index].real = in[newIndex].real;
        out[index].imag = in[newIndex].imag;
    }
}

void interleave_bits(char* out, char* in, int syms)
{
    for (int index = 0; index < syms; index++)
    {
        int newIndex = (INTERLEAVER_B * index) % syms;
        out[2 * newIndex] = in[2 * index];
        out[2 * newIndex + 1] = in[2 * index + 1];
    }
}

// From freedv-backend src/pipeline/rade_text.cpp:242-323 [@f02e7e9]
//   (rade_text_ldpc_decode, less its stats and log lines)
int rade_text_ldpc_decode(const LdpcComp* pendingSyms, const float* pendingAmps,
                          char *dest, float noiseVar)
{
    assert(dest != NULL);

    float sigma2 = noiseVar;
    if (sigma2 < 1e-6f) sigma2 = 1e-6f;

    auto decodeResult = radeldpc::ldpc_decode(pendingSyms, pendingAmps, sigma2);

    if (decodeResult.converged)
    {
        memset(dest, 0, RADE_TEXT_BYTES_PER_ENCODED_SEGMENT);

        for (int bitIndex = 0; bitIndex < 8; bitIndex++)
        {
            if (decodeResult.message[bitIndex])
                dest[0] |= 1 << bitIndex;
        }
        for (int bitIndex = 8; bitIndex < (kLdpcTotalSizeBits / 2); bitIndex++)
        {
            int bitsSinceCrc = bitIndex - 8;
            if (decodeResult.message[bitIndex])
                dest[1 + (bitsSinceCrc / 6)] |= (1 << (bitsSinceCrc % 6));
        }
    }

    return decodeResult.converged;
}

}  // namespace

// From freedv-backend src/pipeline/rade_text.cpp:325-410 [@f02e7e9]
//   (rade_text_rx)
bool decodeRx(const float* syms, int symSize, std::string* text)
{
    assert(syms != NULL);
    // NereusSDR guard: upstream reads the first 56 symbols unconditionally.
    if (symSize < kLdpcTotalSizeBits / 2) {
        return false;
    }

    LdpcComp inbound_pending_syms[kLdpcTotalSizeBits / 2];
    float inbound_pending_amps[kLdpcTotalSizeBits / 2];

    // Deinterleave received bits.
    deinterleave_comp(inbound_pending_syms, reinterpret_cast<const LdpcComp*>(syms),
                      kLdpcTotalSizeBits / 2);

    // Calculate RMS of all symbols
    // NereusSDR: upstream sums the RMS of the first 56 symbols here only for
    // a log line; that sum is dropped.
    float ss = 0;
    int ssCnt = 0;
    for (int index = kLdpcTotalSizeBits / 2; index < symSize; index++)
    {
        // This is the unused part of the EOO that was filled with a known sequence.
        const float* sym = &syms[2 * index];
        float sym_amp = std::sqrt(sym[0] * sym[0] + sym[1] * sym[1]);
        if (sym_amp > 0 && std::isfinite(sym_amp))
        {
            ss += std::pow(1 - sym[0] / sym_amp, 2);
            ss += std::pow(0 - sym[1] / sym_amp, 2);
            ssCnt += 2;
        }
    }

    // Copy over symbols prior to decode.
    for (int index = 0; index < kLdpcTotalSizeBits / 2; index++)
    {
        LdpcComp *sym = &inbound_pending_syms[index];
        float sym_amp = sqrtf(sym->real * sym->real + sym->imag * sym->imag);
        // An erased symbol contributes no confidence. Avoid normalising
        // silence or passing a damaged magnitude into the block average.
        if (!(sym_amp > 0) || !std::isfinite(sym_amp)) {
            *sym = {};
            inbound_pending_amps[index] = 0.0f;
            continue;
        }
        sym->real /= sym_amp;
        sym->imag /= sym_amp;
        inbound_pending_amps[index] = sym_amp;
    }

    // We have all the bits we need, so we're ready to decode.
    char decodedStr[kRadeTextMaxRawLength + 1];
    char rawStr[kRadeTextMaxRawLength + 1];
    memset(rawStr, 0, kRadeTextMaxRawLength + 1);
    memset(decodedStr, 0, kRadeTextMaxRawLength + 1);

    float noiseVar = ss / (ssCnt - 1);
    if (rade_text_ldpc_decode(inbound_pending_syms, inbound_pending_amps, rawStr, noiseVar) != 0)
    {
        // BER is under limits.
        convert_ota_string_to_callsign_(&rawStr[kRadeTextCrcLength], &decodedStr[kRadeTextCrcLength],
                                        kRadeTextMaxLength);
        decodedStr[0] = rawStr[0]; // CRC

        // Get expected and actual CRC.
        unsigned char receivedCRC = decodedStr[0];
        unsigned char calcCRC = calculateCRC8_(&rawStr[kRadeTextCrcLength], kRadeTextMaxLength);

        if (receivedCRC == calcCRC)
        {
            // We got a valid string. Call assigned callback.
            if (text != nullptr) {
                text->assign(&decodedStr[kRadeTextCrcLength]);
            }
            return true;
        }
    }
    return false;
}

// From freedv-backend src/pipeline/rade_text.cpp:427-534 [@f02e7e9]
//   (rade_text_generate_tx_string, less its stats copy and log line)
void generateTxString(const char *str, int strlength, float *syms, int symSize)
{
    assert(str != NULL);
    assert(syms != NULL);

    char tmp[kRadeTextMaxRawLength + 1];
    memset(tmp, 0, kRadeTextMaxRawLength + 1);

    convert_callsign_to_ota_string_(str, &tmp[kRadeTextCrcLength],
                                    strlength < kRadeTextMaxLength ? strlength : kRadeTextMaxLength);

    int txt_length = strlen(&tmp[kRadeTextCrcLength]);
    if (txt_length >= kRadeTextMaxLength)
    {
        txt_length = kRadeTextMaxLength;
    }
    unsigned char crc = calculateCRC8_(&tmp[kRadeTextCrcLength], txt_length);
    tmp[0] = crc;

    // Encode block of text using LDPC(112,56).
    std::array<uint8_t, kLdpcTotalSizeBits / 2> ibits{};  // zero-initialize; bits not explicitly set below must be 0
    unsigned char pbits[kLdpcTotalSizeBits / 2];
    memset(pbits, 0, kLdpcTotalSizeBits / 2);
    for (int index = 0; index < 8; index++)
    {
        ibits[index] = 0;
        if (tmp[0] & (1 << index))
            ibits[index] = 1;
    }

    // Pack 6 bit characters into single LDPC block.
    for (int ibitsBitIndex = 8; ibitsBitIndex < (kLdpcTotalSizeBits / 2); ibitsBitIndex++)
    {
        int bitsFromCrc = ibitsBitIndex - 8;
        unsigned int byte = tmp[kRadeTextCrcLength + bitsFromCrc / 6];
        unsigned int bitToCheck = bitsFromCrc % 6;
        // fprintf(stderr, "bit index: %d, byte: %x, bit to check: %d, result:
        // %d\n", ibitsBitIndex, byte, bitToCheck, (byte & (1 << bitToCheck)) != 0);

        if (byte & (1 << bitToCheck))
        {
            ibits[ibitsBitIndex] = 1;
        }
    }

    auto totalBits = radeldpc::ldpc_encode(ibits);
    memcpy(pbits, &totalBits[kLdpcTotalSizeBits / 2], kLdpcTotalSizeBits / 2);

    // Split LDPC encoded bits into individual bits, with the first
    // RADE_TEXT_UW_LENGTH_BITS being UW.
    char tmpbits[kLdpcTotalSizeBits];
    char tx_text[kLdpcTotalSizeBits];

    memset(tx_text, 0, kLdpcTotalSizeBits);
    memcpy(&tmpbits[0], &ibits[0], kLdpcTotalSizeBits / 2);
    memcpy(&tmpbits[kLdpcTotalSizeBits / 2], &pbits[0], kLdpcTotalSizeBits / 2);

    // Interleave the bits together to enhance fading performance.
    interleave_bits(&tx_text[0], tmpbits, kLdpcTotalSizeBits / 2);

    // Generate floats based on the bits.
    for (int index = 0; index < kLdpcTotalSizeBits / 2; index++)
    {
        char *ptr = &tx_text[2 * index];
        if (*ptr == 0 && *(ptr + 1) == 0)
        {
            syms[2 * index] = 1;
            syms[2 * index + 1] = 0;
        }
        else if (*ptr == 0 && *(ptr + 1) == 1)
        {
            syms[2 * index] = 0;
            syms[2 * index + 1] = 1;
        }
        else if (*ptr == 1 && *(ptr + 1) == 0)
        {
            syms[2 * index] = 0;
            syms[2 * index + 1] = -1;
        }
        else if (*ptr == 1 && *(ptr + 1) == 1)
        {
            syms[2 * index] = -1;
            syms[2 * index + 1] = 0;
        }
    }

    if (symSize > kLdpcTotalSizeBits)
    {
        for (int index = kLdpcTotalSizeBits; index < symSize; index++)
        {
            syms[index] = index % 2 ? 0 : 1;
        }
    }
}

// ---------------------------------------------------------------------------
// RADE V2: the text streamed beside the voice, one bit a modem frame.
// Ported from freedv-backend rade_text.cpp [@0612054], whose header is the
// one above. Upstream's names are kept, so the two can be compared.
// ---------------------------------------------------------------------------
namespace stream {

// From freedv-backend src/pipeline/rade_text.cpp:57-58 [@0612054]
static constexpr int LDPC_TOTAL_SIZE_BITS = 112; // RadeTextLDPC::CODEWORD_BITS
static constexpr int LDPC_PAYLOAD_BITS = 56; // RadeTextLDPC::DATA_BITS

// From freedv-backend src/pipeline/rade_text.cpp:60-148 [@0612054]
// ---------------------------------------------------------------------------
// 56-bit LDPC payload layout
//
// [ CRC-8 (8 bits) | last_block (1 bit) | block_index (2 bits) | packed
//   characters (42 bits) | reserved (3 bits) ]
//
// A message longer than one block's RADE_TEXT_CHARS_PER_BLOCK characters
// (e.g. a compound callsign like VE3/KG6AOV/MM) is split across up to
// RADE_TEXT_MAX_BLOCKS blocks, cycled in order by the transmitter. Each
// block is still an independent LDPC(112,56) codeword -- the rotation-sweep
// sync logic in rade_text_rx_symbol() doesn't need to know or care that
// consecutive codewords now carry different payloads, since it only ever
// looks for one codeword-aligned window at a time. block_index/last_block
// let the receiver reassemble blocks that may arrive out of order (it can
// join mid-cycle), and CRC covers the framing bits as well as the
// characters so a corrupted block_index can't silently misfile content.
//
// Characters are packed as a single base-38 integer (acc = acc*38 + c)
// rather than 6 fixed bits/char: log2(38) =~ 5.25 bits/char, so 8 characters
// cost 42 bits instead of 48 -- enough to recover the character the framing
// overhead would otherwise cost, letting a single block still carry 8
// characters exactly as the original single-block design did.
// ---------------------------------------------------------------------------

// 38-symbol alphabet: 0 = null (terminator/padding), 1-10 = '0'-'9',
// 11-36 = 'A'-'Z', 37 = '/'. Restricted to what a callsign (including
// compound prefix/suffix pieces) can contain.
static constexpr int RADE_TEXT_ALPHABET_SIZE = 38;
static constexpr int RADE_TEXT_CHARS_PER_BLOCK = 8;

// ceil(log2(RADE_TEXT_ALPHABET_SIZE ^ RADE_TEXT_CHARS_PER_BLOCK)).
static constexpr int RADE_TEXT_PACKED_CHAR_BITS = 42;

static constexpr int RADE_TEXT_CRC_BITS = 8;
static constexpr int RADE_TEXT_LAST_BLOCK_BITS = 1;
static constexpr int RADE_TEXT_BLOCK_INDEX_BITS = 2;

static constexpr int RADE_TEXT_CRC_BIT_OFFSET = 0;
static constexpr int RADE_TEXT_LAST_BLOCK_BIT_OFFSET = RADE_TEXT_CRC_BIT_OFFSET + RADE_TEXT_CRC_BITS;
static constexpr int RADE_TEXT_BLOCK_INDEX_BIT_OFFSET = RADE_TEXT_LAST_BLOCK_BIT_OFFSET + RADE_TEXT_LAST_BLOCK_BITS;
static constexpr int RADE_TEXT_CHARS_BIT_OFFSET = RADE_TEXT_BLOCK_INDEX_BIT_OFFSET + RADE_TEXT_BLOCK_INDEX_BITS;

static_assert(RADE_TEXT_CHARS_BIT_OFFSET + RADE_TEXT_PACKED_CHAR_BITS <= LDPC_PAYLOAD_BITS,
              "block framing + packed characters must fit within the LDPC payload");

// 2-bit block_index supports up to 4 blocks "for free" (a 1- or 2-block
// message costs the same 2 bits as a 4-block one), so there's no reason to
// support fewer. RADE_TEXT_MAX_LENGTH (32 chars) comfortably covers any
// realistic compound callsign.
static constexpr int RADE_TEXT_MAX_BLOCKS = 4;
static constexpr int RADE_TEXT_MAX_LENGTH = RADE_TEXT_CHARS_PER_BLOCK * RADE_TEXT_MAX_BLOCKS;

// A decode is only ever accepted (see rade_text_ldpc_decode()) if it
// converges within this many belief-propagation iterations, so this also
// doubles as the max_iter passed to ldpc_decode() -- there's no point
// spending cycles on iterations beyond this that would just be discarded
// anyway. Misaligned rotation candidates dominate the exhaustive rotation
// search's cost (111 of every 112 tried in a sweep never converge at all),
// so this directly cuts that dominant cost by 3x versus ldpc_decode()'s
// default max_iter of 30.
static constexpr int MAX_CONFIDENT_ITERATIONS = 10;

// ---------------------------------------------------------------------------
// Receive combining
//
// The transmitter repeats its block cycle back to back for as long as it's
// keyed, so the symbol received at time k carries the same bit as the one
// at k + P, where P is the cycle length (LDPC_TOTAL_SIZE_BITS * number of
// blocks). Summing received symbols modulo P therefore coherently combines
// every copy heard so far: the signal adds linearly while the noise adds
// in power, for ~10log10(copies) dB of SNR gain in AWGN and considerably
// more in fading (copies fade independently).
//
// The block count isn't known until something has decoded, so one
// accumulator is kept for each possible cycle length (1..RADE_TEXT_MAX_BLOCKS
// blocks). Accumulator b's sliding window -- its most recently written
// LDPC_TOTAL_SIZE_BITS positions -- spans the same transmitted bit
// positions as the raw sliding window, so it becomes codeword-aligned at
// exactly the same moments; no separate rotation search is needed.
//
// Each position decays by RADE_TEXT_COMBINE_DECAY every time it's
// rewritten, so a changed message (or any garbage that slipped in) ages out
// rather than poisoning the sum forever. With decay a, the steady-state SNR
// gain is equivalent to (1+a)/(1-a) equally-weighted copies.
// A symbol inserted or dropped without loss of sync is followed by moving the
// write position (see "Slip tracking" below); rade_text_rx_reset() (e.g. on
// loss of modem sync, after which the cycle position is unknown) clears all
// of it.
// ---------------------------------------------------------------------------

// From freedv-backend src/pipeline/rade_text.cpp:149-159 [@0612054]
// (constants instead of #define)
static constexpr float RADE_TEXT_COMBINE_DECAY = 0.7f; // ~5.7 equivalent copies

static constexpr int RADE_TEXT_COMBINE_MAX_PERIOD = LDPC_TOTAL_SIZE_BITS * RADE_TEXT_MAX_BLOCKS;

// Combined decodes are only attempted once at least this many copies have
// been accumulated -- with just one, the combined window is identical to
// the raw one already tried.
static constexpr int RADE_TEXT_COMBINE_MIN_COPIES = 2;

// From freedv-backend src/pipeline/rade_text.cpp:160-170 [@0612054]
// Each combined window is one more decode hypothesis per symbol, each with
// CRC-8's ~1/256 chance of letting a spurious candidate through, so
// combining raises the false decode rate (~0.5/hr -> ~0.8/hr on pure noise
// in simulation).
// NereusSDR: upstream's optional second decode of a combined block
// (rade_text_enable_rx_combine_confirm) is off by default and freedv-gui
// never turns it on, so it is not here.

// From freedv-backend src/pipeline/rade_text.cpp:173-237 [@0612054]
// (constants instead of #define)
// Slip tracking. The demodulator can insert or drop a data symbol without
// losing sync (rade_c outputs one only when the frame parity it's tracking
// says so, and that can flip), after which every symbol lands one position
// off in the combining accumulators: summing it with copies of a different
// bit, until RADE_TEXT_COMBINE_DECAY ages the old copies out (a few cycles;
// near threshold, where only combining decodes, it took ~5-7 in simulation,
// against ~1.5 with this tracking). So each accumulator
// also tracks how well incoming symbols agree with what it holds at the
// position they're about to be written to, and at the positions up to
// RADE_TEXT_SLIP_MAX either side. Adjacent positions carry independent bits,
// so in step only the centre agrees; when a neighbour agrees clearly and the
// centre no longer does, symbols are arriving that many positions early or
// late, and the accumulator's write position moves to match -- keeping the
// copies it holds instead of waiting for them to decay.
//
// A slip shows as the centre's agreement falling while a neighbour's rises;
// when the transmitter changes message, all of them fall together instead,
// and the tracker unlocks (RADE_TEXT_SLIP_UNLOCK) until the new message has
// built up enough to lock on again. That also covers a change of message
// length, before the new length is known: accumulators that held the old
// message coherently but don't hold the new one unlock rather than wander.
//
// Limits: a net offset beyond RADE_TEXT_SLIP_MAX isn't followed, and after
// a move the next waits RADE_TEXT_SLIP_HOLDOFF symbols. Slips beyond either
// fall back to the decay. Two slips close together usually net out within
// the range before the averages pick up either (test 31 runs two +1s 30
// symbols apart).
static constexpr int RADE_TEXT_SLIP_MAX = 2;
static constexpr float RADE_TEXT_SLIP_ALPHA = (1.0f / 32.0f); // agreement averaging, ~32 symbols
static constexpr float RADE_TEXT_SLIP_RATIO = 0.4f;
static constexpr float RADE_TEXT_SLIP_LOCK = 0.6f;
static constexpr float RADE_TEXT_SLIP_UNLOCK = 0.1f;
static constexpr int RADE_TEXT_SLIP_HOLDOFF = 64;

struct RadeTextSlipTracker
{
    // Averaged agreement (symbol x accumulated value) at offsets
    // -RADE_TEXT_SLIP_MAX..RADE_TEXT_SLIP_MAX from the write position.
    float agree[2 * RADE_TEXT_SLIP_MAX + 1];
    // Averaged |symbol x accumulated value| at the write position: the scale
    // agreement is judged against.
    float scale;
    // Symbols until the next move may be considered.
    int holdoff;
    // Whether the centre has agreed strongly (RADE_TEXT_SLIP_LOCK) since
    // agreement last fell away everywhere (RADE_TEXT_SLIP_UNLOCK): only then
    // does the accumulator hold a signal worth moving to follow. One whose
    // period isn't the transmitter's cycle never does, nor one still full of
    // a message no longer being sent, and offsets agreeing by chance would
    // otherwise move it about.
    bool locked;
};

// From freedv-backend src/pipeline/rade_text.cpp:238-245 [@0612054]
// Fields extracted from one decoded, CRC-valid 56-bit LDPC payload.
struct RadeTextBlockFields
{
    uint8_t blockIndex;
    bool lastBlock;
    uint8_t chars[RADE_TEXT_CHARS_PER_BLOCK];
};

// From freedv-backend src/pipeline/rade_text.cpp:412-423 [@0612054]
// Number of candidate rotations tried per rade_text_rx_symbol() call while a
// sweep is in progress. A decode attempt that doesn't converge -- 111 of
// every 112 rotations tried -- runs all MAX_CONFIDENT_ITERATIONS iterations,
// which measured about 80 us at -O2 on a desktop CPU (Apple M-series, and
// similar on x86-64; about 4x that at -O0). So 8 per call adds well under
// 1 ms to a ~40ms modem-frame callback, while still completing a full
// LDPC_TOTAL_SIZE_BITS-rotation sweep in ~14 frames (~560ms) -- far faster
// than waiting for the naturally-sliding window to cover the same ground (up
// to another full ~4.48s cycle). There's room for more per call on such
// CPUs; the value leaves headroom for slower ones.
static constexpr int ROTATIONS_PER_CALL = 8;

// From freedv-backend src/pipeline/rade_text.cpp:424-627 [@0612054]
// Converts ASCII input to the 38-symbol OTA alphabet (0=null, 1-10='0'-'9',
// 11-36='A'-'Z', 37='/'), dropping any unsupported characters. Scans at most
// inputLength characters and writes at most maxOutLength symbols. Returns
// the number of symbols written.
static int convert_string_to_ota_chars_(const char *input, int inputLength, uint8_t *output, int maxOutLength)
{
    assert(input != NULL);
    assert(output != NULL);

    int outidx = 0;
    for (int index = 0; index < inputLength && outidx < maxOutLength; index++)
    {
        char c = input[index];

        // inputLength is caller-supplied and may run past the string (as
        // the strlen()-free callers allow): stop at its terminator rather
        // than read beyond it.
        if (c == '\0')
            break;

        if (c >= '0' && c <= '9')
        {
            output[outidx++] = (uint8_t)(c - '0' + 1);
        }
        else if (c >= 'A' && c <= 'Z')
        {
            output[outidx++] = (uint8_t)(c - 'A' + 11);
        }
        else if (c >= 'a' && c <= 'z')
        {
            output[outidx++] = (uint8_t)(toupper(c) - 'A' + 11);
        }
        else if (c == '/')
        {
            output[outidx++] = 37;
        }
        // Any other character is silently dropped -- not part of the
        // callsign-oriented alphabet.
    }
    return outidx;
}

// Converts up to inputLength OTA alphabet symbols back to ASCII, stopping
// at the first null (0) symbol (used as terminator/padding). output must be
// at least inputLength+1 bytes.
static void convert_ota_chars_to_string_(const uint8_t *input, int inputLength, char *output)
{
    assert(input != NULL);
    assert(output != NULL);

    int outidx = 0;
    for (int index = 0; index < inputLength; index++)
    {
        uint8_t v = input[index];
        if (v == 0)
            break;

        if (v >= 1 && v <= 10)
        {
            output[outidx++] = (char)('0' + (v - 1));
        }
        else if (v >= 11 && v <= 36)
        {
            output[outidx++] = (char)('A' + (v - 11));
        }
        else if (v == 37)
        {
            output[outidx++] = '/';
        }
    }
    output[outidx] = 0;
}

// Packs RADE_TEXT_CHARS_PER_BLOCK OTA alphabet symbols (each 0..37) into a
// single base-38 integer -- denser than fixed-width bit packing since
// log2(38) is not a whole number of bits (see payload layout comment above).
static uint64_t pack_chars_base38_(const uint8_t chars[RADE_TEXT_CHARS_PER_BLOCK])
{
    uint64_t acc = 0;
    for (int i = 0; i < RADE_TEXT_CHARS_PER_BLOCK; i++)
    {
        acc = acc * RADE_TEXT_ALPHABET_SIZE + chars[i];
    }
    return acc;
}

// Reverses pack_chars_base38_(). Well-defined for any 42-bit value, not just
// ones produced by pack_chars_base38_ -- each extracted digit comes from a
// modulo-38 operation, so it's always in range even if the packed value
// arrived via a corrupted (but CRC-accepted) decode.
static void unpack_chars_base38_(uint64_t acc, uint8_t chars[RADE_TEXT_CHARS_PER_BLOCK])
{
    for (int i = RADE_TEXT_CHARS_PER_BLOCK - 1; i >= 0; i--)
    {
        chars[i] = (uint8_t)(acc % RADE_TEXT_ALPHABET_SIZE);
        acc /= RADE_TEXT_ALPHABET_SIZE;
    }
}

// Sets numBits bits of value (LSB first) into bitArray starting at startBit.
// bitArray holds one 0/1 value per element (as used by ldpc_encode's input
// and ldpc_decode's message output), not packed bytes.
static void set_bits_lsb_first_(uint8_t *bitArray, int startBit, int numBits, uint64_t value)
{
    for (int i = 0; i < numBits; i++)
    {
        bitArray[startBit + i] = (value >> i) & 1;
    }
}

static uint64_t get_bits_lsb_first_(const uint8_t *bitArray, int startBit, int numBits)
{
    uint64_t value = 0;
    for (int i = 0; i < numBits; i++)
    {
        if (bitArray[startBit + i])
        {
            value |= (uint64_t)1 << i;
        }
    }
    return value;
}

// CRC-8 (poly 0x1D) over a block's framing (block index + last_block flag)
// and character content, so a bit error that flips block_index/last_block
// is caught rather than silently misfiling the block during reassembly.
// Unlike callsign strings, this fixed 9-byte buffer has no "stop at the
// first zero byte" terminator convention -- block_index 0 combined with
// last_block false is a legitimate all-zero framing byte, so an early exit
// on zero would wrongly skip the character bytes that follow it.
static uint8_t calculateBlockCRC_(const uint8_t chars[RADE_TEXT_CHARS_PER_BLOCK], uint8_t blockIndex, bool lastBlock)
{
    uint8_t buf[1 + RADE_TEXT_CHARS_PER_BLOCK];
    buf[0] = (uint8_t)(blockIndex | (lastBlock ? 0x4 : 0));
    memcpy(&buf[1], chars, RADE_TEXT_CHARS_PER_BLOCK);

    uint8_t generator = 0x1D;
    uint8_t crc = 0x00;

    for (size_t i = 0; i < sizeof(buf); i++)
    {
        crc ^= buf[i];
        for (int b = 0; b < 8; b++)
        {
            if ((crc & 0x80) != 0)
            {
                crc = (uint8_t)((crc << 1) ^ generator);
            }
            else
            {
                crc <<= 1;
            }
        }
    }

    return crc;
}

static void deinterleave_syms(float* out, const float* in, int syms)
{
    for (int index = 0; index < syms; index++)
    {
        int newIndex = (INTERLEAVER_B * index) % syms;
        out[index] = in[newIndex];
    }
}

static void interleave_bits(char* out, const char* in, int bits)
{
    for (int index = 0; index < bits; index++)
    {
        int newIndex = (INTERLEAVER_B * index) % bits;
        out[newIndex] = in[index];
    }
}

// Estimates AWGN noise variance from the spread of received symbol
// magnitudes around their mean. There are no known pilot/filler symbols in
// the streaming data channel (unlike the old EOO frame), so this is an
// approximation rather than a direct measurement; it only needs to be in
// the right ballpark since belief propagation is fairly tolerant of
// imprecise LLR scaling, and mis-aligned decode windows (111 out of every
// 112 attempts) fail the syndrome check regardless of noise_var.
static float rade_text_estimate_noise_var_(const float *window, int n)
{
    float meanAmp = 0.0f;
    for (int index = 0; index < n; index++)
    {
        meanAmp += std::fabs(window[index]);
    }
    meanAmp /= n;

    float var = 0.0f;
    for (int index = 0; index < n; index++)
    {
        float d = std::fabs(window[index]) - meanAmp;
        var += d * d;
    }
    var /= std::max(n - 1, 1);

    return var;
}

// From freedv-backend src/pipeline/rade_text.cpp:293-354 [@0612054]
// (RadeTextImpl, its receive half)
struct StreamReceiver::State
{
    // RX streaming state: circular buffer holding the most recent
    // LDPC_TOTAL_SIZE_BITS soft-decision symbols in arrival order. Since the
    // transmitter repeats its block sequence back-to-back with no framing
    // between codewords, this acts as a sliding decode window -- exactly one
    // out of every LDPC_TOTAL_SIZE_BITS consecutive windows is
    // codeword-aligned, so a decode is attempted on every new symbol once no
    // rotation sweep (see below) is in progress.
    float rx_circular_buf[LDPC_TOTAL_SIZE_BITS];
    int rx_write_idx;
    int rx_filled;

    // Rotation-sweep state. When the circular buffer first fills, its
    // contents are frozen into rx_sweep_snapshot and swept for a
    // codeword-aligned rotation a few candidates at a time across
    // subsequent calls, rather than testing all LDPC_TOTAL_SIZE_BITS
    // rotations in one call (see rade_text_rx_symbol()). rx_sweep_next_rot
    // == LDPC_TOTAL_SIZE_BITS means no sweep is pending or in progress.
    float rx_sweep_snapshot[LDPC_TOTAL_SIZE_BITS];
    int rx_sweep_next_rot;
    int rx_sweep_num_candidates;
    RadeTextBlockFields rx_sweep_winner;

    float inbound_pending_syms[LDPC_TOTAL_SIZE_BITS];
    float inbound_pending_amps[LDPC_TOTAL_SIZE_BITS];

    // Multi-block reassembly state for the message currently being
    // received. block_index == 0 always marks the start of a (possibly new)
    // message cycle, since that's the only signal available that a fresh
    // pass through the transmitter's cycle has begun -- so it resets this
    // state rather than merging with a previous, possibly stale, cycle.
    uint8_t rx_asm_chars[RADE_TEXT_MAX_BLOCKS][RADE_TEXT_CHARS_PER_BLOCK];
    bool rx_asm_received[RADE_TEXT_MAX_BLOCKS];
    int rx_asm_total_blocks; // -1 until a last_block-flagged block is seen
    bool rx_asm_delivered;   // whether this cycle's message has already fired the callback

    // Receive combining state (see "Receive combining" above).
    // rx_combine_acc[b] accumulates with period (b + 1) *
    // LDPC_TOTAL_SIZE_BITS; rx_combine_idx[b] is its next write position.
    // rx_total_syms counts symbols since the last reset, saturating.
    float rx_combine_acc[RADE_TEXT_MAX_BLOCKS][RADE_TEXT_COMBINE_MAX_PERIOD];
    int rx_combine_idx[RADE_TEXT_MAX_BLOCKS];
    int rx_total_syms;
    RadeTextSlipTracker rx_slip[RADE_TEXT_MAX_BLOCKS];
    // The last RADE_TEXT_SLIP_MAX symbols received, newest first: already
    // added to the accumulators, so subtracted back out to see what the
    // positions just behind the write position held before.
    float rx_recent_syms[RADE_TEXT_SLIP_MAX];
    // The transmitter's cycle length in blocks, from the last block decoded
    // with last_block set; 0 until one has been. Unlike rx_asm_total_blocks
    // it isn't cleared when a new pass through the cycle begins.
    int rx_cycle_blocks;

    // NereusSDR: the message rade_text_ingest_block_ would hand upstream's
    // callback, until the next symbol.
    char delivered[RADE_TEXT_MAX_LENGTH + 1];
    bool has_delivered;
};

// From freedv-backend src/pipeline/rade_text.cpp:628-734 [@0612054]
// (without the bit error counts and log lines)
// Attempts an LDPC decode of the current inbound_pending_syms/amps window,
// filling dest with the raw 56-bit payload (message bits, not yet
// interpreted as CRC/framing/characters) on success.
static bool rade_text_ldpc_decode(StreamReceiver::State *obj, std::array<uint8_t, LDPC_PAYLOAD_BITS> &dest, const float *window)
{
    assert(obj != NULL);
    assert(window != NULL);

    float sigma2 = rade_text_estimate_noise_var_(window, LDPC_TOTAL_SIZE_BITS);
    if (sigma2 < 1e-6f) sigma2 = 1e-6f;

    auto decodeResult = radeldpc::ldpc_decode_bpsk(obj->inbound_pending_syms, obj->inbound_pending_amps, sigma2, MAX_CONFIDENT_ITERATIONS);

    if (decodeResult.converged)
    {
        for (int index = 0; index < LDPC_PAYLOAD_BITS; index++)
        {
            dest[index] = decodeResult.message[index];
        }
    }

    // Require fast, clean convergence, not just "converged eventually".
    // A genuinely aligned codeword at workable SNR typically satisfies all
    // parity checks within a handful of belief-propagation iterations;
    // requiring this as well as CRC agreement adds a second, independent
    // filter against the exhaustive rotation search's larger hypothesis
    // count occasionally letting a spurious (misaligned or noise-induced)
    // candidate slip past CRC's ~1-in-256 false-accept rate alone. The
    // decode above is capped at MAX_CONFIDENT_ITERATIONS, so converging at
    // all means it converged within that many.
    return decodeResult.converged;
}

// From freedv-backend src/pipeline/rade_text.cpp:735-790 [@0612054]
// Attempts a decode of a single candidate 112-symbol window (in codeword
// bit order, i.e. already assumed correctly rotated). Returns true if it
// converges and passes CRC, filling outFields with the decoded block's
// index/last-block flag/characters. Does NOT touch reassembly state or
// invoke the RX callback -- callers decide whether/when to deliver.
static bool rade_text_try_decode_block_(StreamReceiver::State *obj, const float *window, RadeTextBlockFields *outFields)
{
    // Deinterleave received symbols.
    deinterleave_syms(obj->inbound_pending_syms, window, LDPC_TOTAL_SIZE_BITS);

    // Copy over symbols prior to decode.
    for (int index = 0; index < LDPC_TOTAL_SIZE_BITS; index++)
    {
        float *s = &obj->inbound_pending_syms[index];
        float sym_amp = std::fabs(*s);
        if (sym_amp == 0.0f)
        {
            // No information in this symbol: an LLR of 0, not the NaN that
            // 0/0 would give and that the decoder would then spread across
            // every message bit. Happens whenever the modem hands us a data
            // symbol it never set.
            *s = 0.0f;
        }
        else
        {
            *s /= sym_amp;
        }
        obj->inbound_pending_amps[index] = sym_amp;
    }

    std::array<uint8_t, LDPC_PAYLOAD_BITS> message{};
    if (rade_text_ldpc_decode(obj, message, window) == 0)
    {
        return false;
    }

    uint8_t crc = (uint8_t)get_bits_lsb_first_(message.data(), RADE_TEXT_CRC_BIT_OFFSET, RADE_TEXT_CRC_BITS);
    bool lastBlock = message[RADE_TEXT_LAST_BLOCK_BIT_OFFSET] != 0;
    uint8_t blockIndex = (uint8_t)get_bits_lsb_first_(message.data(), RADE_TEXT_BLOCK_INDEX_BIT_OFFSET, RADE_TEXT_BLOCK_INDEX_BITS);
    uint64_t packedChars = get_bits_lsb_first_(message.data(), RADE_TEXT_CHARS_BIT_OFFSET, RADE_TEXT_PACKED_CHAR_BITS);

    uint8_t chars[RADE_TEXT_CHARS_PER_BLOCK];
    unpack_chars_base38_(packedChars, chars);

    uint8_t calcCrc = calculateBlockCRC_(chars, blockIndex, lastBlock);
    if (crc != calcCrc)
    {
        return false;
    }

    outFields->blockIndex = blockIndex;
    outFields->lastBlock = lastBlock;
    memcpy(outFields->chars, chars, RADE_TEXT_CHARS_PER_BLOCK);
    return true;
}

// From freedv-backend src/pipeline/rade_text.cpp:791-863 [@0612054]
// Folds a newly-decoded, CRC-valid block into the in-progress multi-block
// reassembly, delivering the full message via the RX callback once every
// block up to the one flagged last_block has been seen. block_index == 0
// always (re)starts a fresh reassembly (see rx_asm_* fields' comment in
// RadeTextImpl) -- the only signal available that a new pass through the
// transmitter's cycle has begun, since blocks may otherwise arrive out of
// order when a receiver joins mid-cycle.
static void rade_text_ingest_block_(StreamReceiver::State *obj, const RadeTextBlockFields &fields)
{
    if (fields.blockIndex >= RADE_TEXT_MAX_BLOCKS)
    {
        return;
    }

    if (fields.blockIndex == 0)
    {
        memset(obj->rx_asm_received, 0, sizeof(obj->rx_asm_received));
        obj->rx_asm_total_blocks = -1;
        obj->rx_asm_delivered = false;
    }

    memcpy(obj->rx_asm_chars[fields.blockIndex], fields.chars, RADE_TEXT_CHARS_PER_BLOCK);
    obj->rx_asm_received[fields.blockIndex] = true;
    if (fields.lastBlock)
    {
        obj->rx_asm_total_blocks = fields.blockIndex + 1;
        obj->rx_cycle_blocks = fields.blockIndex + 1;
    }

    // Total block count isn't known until a last_block-flagged block has
    // been seen, and a message already delivered this cycle shouldn't
    // re-fire on every subsequent block decode within the same cycle (only
    // once per fresh pass through the cycle, triggered again by the next
    // block_index == 0 reset above).
    if (obj->rx_asm_total_blocks < 0 || obj->rx_asm_delivered)
    {
        return;
    }

    for (int b = 0; b < obj->rx_asm_total_blocks; b++)
    {
        if (!obj->rx_asm_received[b])
        {
            return;
        }
    }

    uint8_t allChars[RADE_TEXT_MAX_LENGTH];
    for (int b = 0; b < obj->rx_asm_total_blocks; b++)
    {
        memcpy(&allChars[b * RADE_TEXT_CHARS_PER_BLOCK], obj->rx_asm_chars[b], RADE_TEXT_CHARS_PER_BLOCK);
    }

    char decodedStr[RADE_TEXT_MAX_LENGTH + 1];
    convert_ota_chars_to_string_(allChars, obj->rx_asm_total_blocks * RADE_TEXT_CHARS_PER_BLOCK, decodedStr);

    obj->rx_asm_delivered = true;

    // NereusSDR: kept for rxSymbol() to return, instead of a callback.
    memcpy(obj->delivered, decodedStr, strlen(decodedStr) + 1);
    obj->has_delivered = true;
}

// From freedv-backend src/pipeline/rade_text.cpp:864-936 [@0612054]
// Tests the current, naturally-sliding window (and, where they hold enough
// copies, the combining accumulators at the same position), ingesting a block
// that decodes. Returns whether one did.
static bool rade_text_try_sliding_window_(StreamReceiver::State *obj, const float *window)
{
    RadeTextBlockFields fields;
    bool decoded = rade_text_try_decode_block_(obj, window, &fields);

    // If the raw window didn't decode, try the same window position in
    // each combining accumulator that has enough copies. All of these
    // windows are aligned at the same moments as the raw one, so
    // stopping at the first success keeps it to at most one ingest per
    // symbol (and thus one RX callback per cycle, as without
    // combining). Shorter periods go first since they've accumulated
    // more copies.
    for (int b = 0; !decoded && b < RADE_TEXT_MAX_BLOCKS; b++)
    {
        int period = (b + 1) * LDPC_TOTAL_SIZE_BITS;
        if (obj->rx_total_syms < RADE_TEXT_COMBINE_MIN_COPIES * period)
        {
            break; // longer periods have even fewer copies
        }
        if (obj->rx_cycle_blocks > 0 && ((b + 1) % obj->rx_cycle_blocks) != 0)
        {
            // Not a whole number of the transmitter's cycles, so it holds no
            // coherent signal, and decoding it would only spend real-time
            // budget (rade_text_track_slip_() skips it too). If the sender
            // switches to a message whose block count this rules out, its
            // combining waits until that message's last block decodes some
            // other way and updates rx_cycle_blocks (or sync is lost, and
            // rade_text_rx_reset() clears it).
            continue;
        }

        float combined[LDPC_TOTAL_SIZE_BITS];
        int start = obj->rx_combine_idx[b] - LDPC_TOTAL_SIZE_BITS + period;
        for (int index = 0; index < LDPC_TOTAL_SIZE_BITS; index++)
        {
            combined[index] = obj->rx_combine_acc[b][(start + index) % period];
        }
        decoded = rade_text_try_decode_block_(obj, combined, &fields);
    }

    if (decoded)
    {
        rade_text_ingest_block_(obj, fields);
    }
    return decoded;
}

// From freedv-backend src/pipeline/rade_text.cpp:937-1031 [@0612054]
// Slip tracking for accumulator b (see RadeTextSlipTracker), given the symbol
// about to be added at its write position. Moves the write position when the
// symbols have plainly slipped.
static void rade_text_track_slip_(StreamReceiver::State *obj, int b, float sym)
{
    const int period = (b + 1) * LDPC_TOTAL_SIZE_BITS;
    if (obj->rx_total_syms < RADE_TEXT_COMBINE_MIN_COPIES * period)
    {
        return; // nothing worth keeping yet
    }
    if (obj->rx_cycle_blocks > 0 && ((b + 1) % obj->rx_cycle_blocks) != 0)
    {
        // Not a whole number of the transmitter's cycles, so it holds no
        // coherent signal to follow.
        return;
    }

    RadeTextSlipTracker &t = obj->rx_slip[b];
    if (obj->rx_total_syms == RADE_TEXT_COMBINE_MIN_COPIES * period)
    {
        // First look: let the averages settle before acting on them.
        t.holdoff = RADE_TEXT_SLIP_HOLDOFF;
    }
    const float *acc = obj->rx_combine_acc[b];
    const int idx = obj->rx_combine_idx[b];
    for (int d = -RADE_TEXT_SLIP_MAX; d <= RADE_TEXT_SLIP_MAX; d++)
    {
        float held = acc[(idx + d + period) % period];
        if (d < 0)
        {
            // Already rewritten this pass, with the symbol received -d ago.
            held = (held - obj->rx_recent_syms[-d - 1]) * (1.0f / RADE_TEXT_COMBINE_DECAY);
        }
        float &a = t.agree[d + RADE_TEXT_SLIP_MAX];
        a += RADE_TEXT_SLIP_ALPHA * (sym * held - a);
        if (d == 0)
        {
            t.scale += RADE_TEXT_SLIP_ALPHA * (std::fabs(sym * held) - t.scale);
        }
    }

    if (t.holdoff > 0)
    {
        t.holdoff--;
        return;
    }
    if (t.agree[RADE_TEXT_SLIP_MAX] >= RADE_TEXT_SLIP_LOCK * t.scale)
    {
        t.locked = true;
    }
    if (!t.locked)
    {
        return;
    }

    int best = 0;
    for (int d = -RADE_TEXT_SLIP_MAX; d <= RADE_TEXT_SLIP_MAX; d++)
    {
        if (t.agree[d + RADE_TEXT_SLIP_MAX] > t.agree[best + RADE_TEXT_SLIP_MAX])
        {
            best = d;
        }
    }
    const float bestAgree = t.agree[best + RADE_TEXT_SLIP_MAX];
    const float centre = t.agree[RADE_TEXT_SLIP_MAX];
    if (centre < RADE_TEXT_SLIP_UNLOCK * t.scale && bestAgree < RADE_TEXT_SLIP_RATIO * t.scale)
    {
        // Nothing agrees any more: what it holds is no longer what's being
        // sent (a new message), rather than slipped. Stop following until
        // the new content has built up enough to lock again; left locked,
        // the averages are noise, and their excursions make a false move
        // every holdoff or so, which keeps the new message from building up.
        t.locked = false;
        return;
    }
    if (best == 0 || bestAgree < RADE_TEXT_SLIP_RATIO * t.scale || centre > 0.5f * bestAgree)
    {
        return;
    }

    // This symbol belongs `best` positions from where it was about to go:
    // write it, and the ones after it, there.
    obj->rx_combine_idx[b] = (idx + best + period) % period;
    float moved[2 * RADE_TEXT_SLIP_MAX + 1];
    for (int d = -RADE_TEXT_SLIP_MAX; d <= RADE_TEXT_SLIP_MAX; d++)
    {
        int from = d + best;
        moved[d + RADE_TEXT_SLIP_MAX] = (from >= -RADE_TEXT_SLIP_MAX && from <= RADE_TEXT_SLIP_MAX) ? t.agree[from + RADE_TEXT_SLIP_MAX] : 0.0f;
    }
    memcpy(t.agree, moved, sizeof(t.agree));
    // The positions behind the new write position weren't just rewritten
    // with the recent symbols, so give it time before looking again.
    t.holdoff = RADE_TEXT_SLIP_HOLDOFF;
}

// From freedv-backend src/pipeline/rade_text.cpp:1032-1166 [@0612054]
/* Feed one streamed soft-decision symbol from the RADE decoder. */
static void rade_text_rx_symbol(StreamReceiver::State *obj, float sym)
{

    obj->rx_circular_buf[obj->rx_write_idx] = sym;
    obj->rx_write_idx = (obj->rx_write_idx + 1) % LDPC_TOTAL_SIZE_BITS;

    for (int b = 0; b < RADE_TEXT_MAX_BLOCKS; b++)
    {
        rade_text_track_slip_(obj, b, sym);
        float &acc = obj->rx_combine_acc[b][obj->rx_combine_idx[b]];
        acc = RADE_TEXT_COMBINE_DECAY * acc + sym;
        obj->rx_combine_idx[b] = (obj->rx_combine_idx[b] + 1) % ((b + 1) * LDPC_TOTAL_SIZE_BITS);
    }
    for (int d = RADE_TEXT_SLIP_MAX - 1; d > 0; d--)
    {
        obj->rx_recent_syms[d] = obj->rx_recent_syms[d - 1];
    }
    obj->rx_recent_syms[0] = sym;
    if (obj->rx_total_syms < INT_MAX)
    {
        obj->rx_total_syms++;
    }

    // Tracks whether this call is the one that completes the buffer for
    // the first time (rx_filled reaching LDPC_TOTAL_SIZE_BITS).
    bool justFilled = false;
    if (obj->rx_filled < LDPC_TOTAL_SIZE_BITS)
    {
        obj->rx_filled++;
        justFilled = (obj->rx_filled == LDPC_TOTAL_SIZE_BITS);
    }

    if (obj->rx_filled < LDPC_TOTAL_SIZE_BITS)
    {
        // Not enough symbols accumulated yet to attempt a decode.
        return;
    }

    // Build the current decode window in arrival order. The oldest symbol
    // in the window is the one about to be overwritten next.
    float window[LDPC_TOTAL_SIZE_BITS];
    for (int index = 0; index < LDPC_TOTAL_SIZE_BITS; index++)
    {
        window[index] = obj->rx_circular_buf[(obj->rx_write_idx + index) % LDPC_TOTAL_SIZE_BITS];
    }

    if (justFilled)
    {
        // First opportunity to decode. The transmitter repeats its block sequence
        // continuously with no framing between codewords, so for a one-block
        // message this single buffer already holds the whole codeword -- a cyclic
        // rotation of it by however far into it we happened to start listening.
        // (With more blocks it holds the end of one and the start of the next,
        // which a rotation only decodes when the join is a few symbols off a
        // boundary, the rest being corrected as errors; other blocks are found by
        // the live window below as they arrive.) Freeze it and start sweeping
        // rotations a few at a time on each subsequent call (see
        // ROTATIONS_PER_CALL) instead of waiting up to another full cycle for the
        // "naturally" aligned window to slide into place -- and instead of
        // testing all LDPC_TOTAL_SIZE_BITS rotations in this single call, which
        // would block this real-time callback for roughly LDPC_TOTAL_SIZE_BITS
        // decode attempts back to back.
        memcpy(obj->rx_sweep_snapshot, window, sizeof(obj->rx_sweep_snapshot));
        obj->rx_sweep_next_rot = 0;
        obj->rx_sweep_num_candidates = 0;
    }

    // The live window is tested on every symbol, sweep or not. When the
    // transmitter cycles through more than one block, the first window
    // straddles two of them, so a block lining up while the sweep runs is
    // in the snapshot only with some of its neighbour's symbols as errors;
    // with noise on top the sweep often can't decode it, and it would then
    // be a whole cycle before it came round again. (The combining
    // accumulators can't hold two copies of anything during the sweep,
    // which only follows the first fill, so this is one more decode attempt
    // per call then.)
    if (rade_text_try_sliding_window_(obj, window))
    {
        // Found from live data, so a sweep still running could only find the
        // same block again (and a one-block message would be delivered
        // twice): it's over. Tested before the sweep for the same reason.
        obj->rx_sweep_next_rot = LDPC_TOTAL_SIZE_BITS;
    }

    if (obj->rx_sweep_next_rot < LDPC_TOTAL_SIZE_BITS)
    {
        // A sweep is in progress: test the next chunk of rotations of the
        // frozen snapshot.
        //
        // Testing this many hypotheses against the same noisy sample set
        // (just spread out over several calls rather than all at once)
        // measurably raises the chance that CRC's ~1/256 false-accept rate
        // lets a wrong rotation slip through somewhere in the sweep
        // (unlike the live window above, which only ever tests one
        // hypothesis at a time on fresh data). Guard against that by requiring a
        // *unique* winner across the *entire* sweep, not just the current
        // chunk -- the accept/reject decision is deferred until all
        // LDPC_TOTAL_SIZE_BITS rotations have been tried.
        float rotated[LDPC_TOTAL_SIZE_BITS];
        int chunkEnd = std::min(obj->rx_sweep_next_rot + ROTATIONS_PER_CALL, LDPC_TOTAL_SIZE_BITS);

        for (; obj->rx_sweep_next_rot < chunkEnd; obj->rx_sweep_next_rot++)
        {
            int rot = obj->rx_sweep_next_rot;
            for (int index = 0; index < LDPC_TOTAL_SIZE_BITS; index++)
            {
                rotated[index] = obj->rx_sweep_snapshot[(index + rot) % LDPC_TOTAL_SIZE_BITS];
            }

            RadeTextBlockFields candidate;
            if (rade_text_try_decode_block_(obj, rotated, &candidate))
            {
                obj->rx_sweep_num_candidates++;
                obj->rx_sweep_winner = candidate;
            }
        }

        if (obj->rx_sweep_next_rot == LDPC_TOTAL_SIZE_BITS)
        {
            // Sweep complete -- ingest only if there was a unique winner
            // across the whole thing.
            if (obj->rx_sweep_num_candidates == 1)
            {
                rade_text_ingest_block_(obj, obj->rx_sweep_winner);
            }
        }
    }
}

// From freedv-backend src/pipeline/rade_text.cpp:1167-1190 [@0612054]
static void rade_text_rx_reset(StreamReceiver::State *obj)
{
    memset(obj->rx_circular_buf, 0, sizeof(obj->rx_circular_buf));
    obj->rx_write_idx = 0;
    obj->rx_filled = 0;
    obj->rx_sweep_next_rot = LDPC_TOTAL_SIZE_BITS;
    obj->rx_sweep_num_candidates = 0;

    memset(obj->rx_combine_acc, 0, sizeof(obj->rx_combine_acc));
    memset(obj->rx_combine_idx, 0, sizeof(obj->rx_combine_idx));
    memset(obj->rx_slip, 0, sizeof(obj->rx_slip));
    memset(obj->rx_recent_syms, 0, sizeof(obj->rx_recent_syms));
    obj->rx_cycle_blocks = 0;
    obj->rx_total_syms = 0;

    memset(obj->rx_asm_received, 0, sizeof(obj->rx_asm_received));
    obj->rx_asm_total_blocks = -1;
    obj->rx_asm_delivered = false;
}

StreamReceiver::StreamReceiver()
    : m_state(std::make_unique<State>())
{
    reset();
}

StreamReceiver::~StreamReceiver() = default;

const char* StreamReceiver::rxSymbol(float sym)
{
    m_state->has_delivered = false;
    // NereusSDR: 0 is a symbol with no information (see
    // rade_text_try_decode_block_). Anything not finite would stay in the
    // combined copies until the next reset.
    rade_text_rx_symbol(m_state.get(), std::isfinite(sym) ? sym : 0.0f);
    return m_state->has_delivered ? m_state->delivered : nullptr;
}

void StreamReceiver::reset()
{
    rade_text_rx_reset(m_state.get());
}

// From freedv-backend src/pipeline/rade_text.cpp:1222-1311 [@0612054]
// (rade_text_generate_tx_string)
void StreamTransmitter::setText(const char *str, int strlength)
{
    uint8_t otaChars[RADE_TEXT_MAX_LENGTH];
    int otaLen = convert_string_to_ota_chars_(str, strlength, otaChars, RADE_TEXT_MAX_LENGTH);

    int numBlocks = std::max(1, (otaLen + RADE_TEXT_CHARS_PER_BLOCK - 1) / RADE_TEXT_CHARS_PER_BLOCK);
    numBlocks = std::min(numBlocks, RADE_TEXT_MAX_BLOCKS);

    // NereusSDR: one thread sets the text and takes the symbols, so there is
    // no lock and no local copy to publish.
    memset(m_txText, 0, sizeof(m_txText));

    for (int block = 0; block < numBlocks; block++)
    {
        uint8_t blockChars[RADE_TEXT_CHARS_PER_BLOCK] = {0};
        for (int i = 0; i < RADE_TEXT_CHARS_PER_BLOCK; i++)
        {
            int srcIndex = block * RADE_TEXT_CHARS_PER_BLOCK + i;
            if (srcIndex < otaLen)
            {
                blockChars[i] = otaChars[srcIndex];
            }
        }

        bool lastBlock = (block == numBlocks - 1);
        uint8_t crc = calculateBlockCRC_(blockChars, (uint8_t)block, lastBlock);

        // Encode block of text using LDPC(112,56).
        std::array<uint8_t, LDPC_PAYLOAD_BITS> ibits{}; // zero-initialize; bits not explicitly set below (the 3 reserved bits) must be 0
        set_bits_lsb_first_(ibits.data(), RADE_TEXT_CRC_BIT_OFFSET, RADE_TEXT_CRC_BITS, crc);
        ibits[RADE_TEXT_LAST_BLOCK_BIT_OFFSET] = lastBlock ? 1 : 0;
        set_bits_lsb_first_(ibits.data(), RADE_TEXT_BLOCK_INDEX_BIT_OFFSET, RADE_TEXT_BLOCK_INDEX_BITS, (uint64_t)block);
        set_bits_lsb_first_(ibits.data(), RADE_TEXT_CHARS_BIT_OFFSET, RADE_TEXT_PACKED_CHAR_BITS, pack_chars_base38_(blockChars));

        // encode() is systematic ([s|p] with s == input), so the
        // returned codeword already has ibits verbatim in its first half.
        auto totalBits = radeldpc::ldpc_encode(ibits);

        char tmpbits[LDPC_TOTAL_SIZE_BITS];
        for (int index = 0; index < LDPC_TOTAL_SIZE_BITS; index++)
        {
            tmpbits[index] = (char)totalBits[index];
        }

        // Interleave the bits together to enhance fading performance.
        interleave_bits(&m_txText[block][0], tmpbits, LDPC_TOTAL_SIZE_BITS);
    }

    // Restarting the streaming cursor so the newly generated message
    // begins cleanly (at block 0) on the next call to nextSymbol().
    m_txNumBlocks = numBlocks;
    restart();
}

void StreamTransmitter::restart()
{
    m_txBlockIndex = 0;
    m_txSymbolIndex = 0;
}

// From freedv-backend src/pipeline/rade_text.cpp:1312-1330 [@0612054]
// (rade_text_tx_next_symbol)
float StreamTransmitter::nextSymbol()
{
    float sym = m_txText[m_txBlockIndex][m_txSymbolIndex] ? -1.0f : 1.0f;

    m_txSymbolIndex++;
    if (m_txSymbolIndex >= LDPC_TOTAL_SIZE_BITS)
    {
        m_txSymbolIndex = 0;
        m_txBlockIndex = (m_txBlockIndex + 1) % m_txNumBlocks;
    }

    return sym;
}

// From freedv-gui src/gui/util/Callsign.cpp:24-41 [v3.0.0]
// (Callsign::FORMAT and Callsign::IsValid)
bool isValidCallsign(const QString& callsign)
{
    // "$" also matches before a newline at the end, so anything a callsign
    // can't contain is ruled out first.
    // [original inline comment from Callsign.cpp:32-33]
    // NereusSDR: anchoredPattern() ends in \z, which does not.
    static const QRegularExpression callsignRegex(QRegularExpression::anchoredPattern(
        QStringLiteral("(([A-Za-z0-9]+/)?[A-Za-z0-9]{1,3}[0-9][A-Za-z0-9]*[A-Za-z](/[A-Za-z0-9]+)?)")));
    return callsignRegex.match(callsign).hasMatch();
}

}  // namespace stream

}  // namespace NereusSDR::radetext
