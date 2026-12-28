/**
 * Copyright (c) 2019 Paul-Louis Ageneau
 *
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

/*
 * The notice above is libdatachannel src/impl/sctptransport.cpp's own,
 * copied byte for byte from v0.24.5 (MPL-2.0 Exhibit A). This change becomes
 * part of that covered file, so under MPL-2.0 section 3.1 it is licensed
 * under the Mozilla Public License 2.0, not under NereusSDR's GPLv3.
 *
 * NereusSDR change to libdatachannel v0.24.5 src/impl/sctptransport.cpp
 * (MPL-2.0), put in after SctpTransport::rtt() by
 * cmake/NereusRemoteMedia.cmake in a copy of the file in the build tree; the
 * fetched source is not modified. 2026-12-28, J.J. Boyd (KG4VCF), with
 * AI-assisted implementation via Anthropic Claude Code.
 *
 * A reader only: rtt()'s own SCTP_STATUS call, keeping the other figures it
 * returns. As with rtt(), usrsctp takes the association's lock for the call
 * and no lock of this library is held, so it may be called wherever rtt()
 * may, and not from inside one of usrsctp's callbacks. sstat_penddata counts
 * received chunks (usrsctp netinet/sctp_usrreq.c, SCTP_STATUS), not chunks
 * waiting to be sent.
 */
optional<SctpLinkState> SctpTransport::linkState() {
	if (state() != State::Connected)
		return nullopt;

	struct sctp_status status = {};
	socklen_t len = sizeof(status);
	if (usrsctp_getsockopt(mSock, IPPROTO_SCTP, SCTP_STATUS, &status, &len))
		return nullopt;

	SctpLinkState link = {};
	link.rtt = milliseconds(status.sstat_primary.spinfo_srtt);
	link.retransmitTimeout = milliseconds(status.sstat_primary.spinfo_rto);
	link.peerWindow = status.sstat_rwnd;
	link.congestionWindow = status.sstat_primary.spinfo_cwnd;
	link.unackedChunks = status.sstat_unackdata;
	link.pendingChunks = status.sstat_penddata;
	return link;
}

void SctpTransport::UpcallCallback(struct socket *, void *arg, int /* flags */) {
