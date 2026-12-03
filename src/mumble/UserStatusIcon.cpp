// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "UserStatusIcon.h"

namespace UserStatusIcon {

Result evaluate(const State &state) {
	Result result;

	// While a locally muted user talks, the talking indicator shows the
	// "talking but muted" icon instead, so local mute is handled either way.
	const bool localMuteInFront = state.localMuted && !state.selfDeafened;

	if (state.selfDeafened) {
		result.front = Icon::SelfDeafened;
	} else if (state.localMuted) {
		result.front = state.talking ? Icon::None : Icon::LocalMuted;
	} else if (state.selfMuted) {
		result.front = Icon::SelfMuted;
	} else if (state.pushToMuted) {
		result.front = Icon::PushToMuted;
	}

	// Deafening implies muting, and either makes push-to-mute redundant.
	result.listSelfDeafened = state.selfDeafened && result.front != Icon::SelfDeafened;
	result.listSelfMuted    = state.selfMuted && !state.selfDeafened && result.front != Icon::SelfMuted;
	result.listPushToMuted =
		state.pushToMuted && !state.selfMuted && !state.selfDeafened && result.front != Icon::PushToMuted;
	result.listLocalMuted = state.localMuted && !localMuteInFront;

	return result;
}

} // namespace UserStatusIcon
