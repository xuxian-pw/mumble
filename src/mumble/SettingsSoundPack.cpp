// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "Log.h"
#include "Settings.h"
#include "SoundPackDefaults.h"

void Settings::applySoundPackDefaults() {
	// File names of the TeamSpeak 3 default sound pack.
	const QMap< int, QString > files = {
		{ Log::CriticalError, QLatin1String("error.wav") },
		{ Log::Warning, QLatin1String("error.wav") },
		{ Log::ServerConnected, QLatin1String("connected.wav") },
		{ Log::ServerDisconnected, QLatin1String("disconnected.wav") },
		{ Log::UserKicked, QLatin1String("neutral_kicked_server_currentchannel.wav") },
		{ Log::SelfMute, QLatin1String("mic_muted.wav") },
		{ Log::SelfUnmute, QLatin1String("mic_activated.wav") },
		{ Log::SelfDeaf, QLatin1String("sound_muted.wav") },
		{ Log::SelfUndeaf, QLatin1String("sound_resumed.wav") },
		{ Log::ChannelJoin, QLatin1String("neutral_switched_tocurrentchannel.wav") },
		{ Log::ChannelLeave, QLatin1String("neutral_switched_awayfromcurrentchannel.wav") },
		{ Log::ChannelJoinConnect, QLatin1String("neutral_connection_connected_currentchannel.wav") },
		{ Log::ChannelLeaveDisconnect, QLatin1String("neutral_connection_disconnected_currentchannel.wav") },
		{ Log::SelfChannelJoin, QLatin1String("channel_switched.wav") },
		{ Log::SelfChannelJoinOther, QLatin1String("you_were_moved.wav") },
		{ Log::PermissionDenied, QLatin1String("insufficient_permissions.wav") },
		{ Log::TextMessage, QLatin1String("chat_message_inbound.wav") },
		{ Log::PrivateTextMessage, QLatin1String("chat_message_inbound.wav") },
	};

	const SoundPackDefaults pack(SoundPackDefaults::defaultDirectory());
	pack.apply(files, qmMessageSounds);
	qsTxAudioCueOn  = pack.pick(QLatin1String("mic_click_on.wav"), qsTxAudioCueOn);
	qsTxAudioCueOff = pack.pick(QLatin1String("mic_click_off.wav"), qsTxAudioCueOff);
	qsTxMuteCue     = pack.pick(QLatin1String("stop_talking.wav"), qsTxMuteCue);
}
