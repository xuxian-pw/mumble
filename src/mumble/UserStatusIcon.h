// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_USERSTATUSICON_H_
#define MUMBLE_MUMBLE_USERSTATUSICON_H_

/// Decides which self-applied mute/deafen state replaces the talking indicator
/// in front of a user's name, and which of these states are still listed next
/// to it. States applied by the server are not handled here.
namespace UserStatusIcon {

enum class Icon { None, SelfDeafened, LocalMuted, SelfMuted, PushToMuted };

struct State {
	bool selfDeafened = false;
	bool selfMuted    = false;
	/// Only meaningful for the local user.
	bool pushToMuted = false;
	/// Only meaningful for other users.
	bool localMuted = false;
	/// Whether the user's talk state is anything but passive.
	bool talking = false;
};

struct Result {
	/// The icon in front of the name; None keeps the talking indicator.
	Icon front = Icon::None;

	bool listSelfDeafened = false;
	bool listSelfMuted    = false;
	bool listPushToMuted  = false;
	bool listLocalMuted   = false;
};

Result evaluate(const State &state);

} // namespace UserStatusIcon

#endif // MUMBLE_MUMBLE_USERSTATUSICON_H_
