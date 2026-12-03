// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#ifndef MUMBLE_MUMBLE_AWAYSTATUS_H_
#define MUMBLE_MUMBLE_AWAYSTATUS_H_

#include <QString>

#include <vector>

/// Away status, stored in the user's comment as "[away] message".
///
/// The static functions encode and decode such comments and decide how a user
/// with such a comment is displayed. An instance tracks whether the local user
/// is away: it only decides, and returns the commands the caller has to carry
/// out.
class AwayStatus {
public:
	/// Not translated, so that clients in different languages recognize each other.
	static const QString prefix;

	static bool isAway(const QString &comment);
	/// The away message, empty if the comment is no away status.
	static QString message(const QString &comment);
	static QString makeComment(const QString &message);

	struct Display {
		/// Show the away icon in front of the name.
		bool showAwayIcon = false;
		/// Appended to the name.
		QString nameSuffix;
		/// Leave out the comment icon after the name.
		bool hideCommentIcon = false;
	};
	static Display display(const QString &comment);

	struct Command {
		enum class Type { SetSelfMuteDeaf, SetComment };

		Type type = Type::SetComment;
		bool mute = false;
		bool deaf = false;
		QString comment;

		static Command setSelfMuteDeaf(bool mute, bool deaf);
		static Command setComment(const QString &comment);

		bool operator==(const Command &other) const;
		bool operator!=(const Command &other) const { return !(*this == other); }
	};
	using Commands = std::vector< Command >;

	/// The self mute/deaf state from before going away.
	struct SavedState {
		bool valid = false;
		bool mute  = false;
		bool deaf  = false;

		bool operator==(const SavedState &other) const;
	};

	bool away() const { return m_away; }

	SavedState savedState() const { return m_saved; }
	void setSavedState(const SavedState &state) { m_saved = state; }

	Commands goAway(const QString &message, bool currentMute, bool currentDeaf);
	Commands comeBack();
	/// The local user's self mute/deaf state as reported by the server.
	Commands selfMuteDeafChanged(bool mute, bool deaf);
	/// The local user's comment as reported by the server.
	Commands ownCommentChanged(const QString &comment);
	void disconnected();

private:
	bool m_away = false;
	SavedState m_saved;
};

#endif // MUMBLE_MUMBLE_AWAYSTATUS_H_
