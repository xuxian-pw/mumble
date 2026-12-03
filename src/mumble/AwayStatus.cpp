// Copyright The Mumble Developers. All rights reserved.
// Use of this source code is governed by a BSD-style license
// that can be found in the LICENSE file at the root of the
// Mumble source tree or at <https://www.mumble.info/LICENSE>.

#include "AwayStatus.h"

const QString AwayStatus::prefix = QStringLiteral("[away]");

namespace {
QString trimmedStart(const QString &str) {
	int i = 0;
	while (i < str.size() && str.at(i).isSpace()) {
		++i;
	}
	return str.mid(i);
}
} // namespace

bool AwayStatus::isAway(const QString &comment) {
	const QString str = trimmedStart(comment);
	if (!str.startsWith(prefix, Qt::CaseSensitive)) {
		return false;
	}
	// "[away]" has to stand on its own: "[away]x" is no away status.
	return str.size() == prefix.size() || str.at(prefix.size()).isSpace();
}

QString AwayStatus::message(const QString &comment) {
	if (!isAway(comment)) {
		return QString();
	}
	return trimmedStart(comment).mid(prefix.size()).trimmed();
}

QString AwayStatus::makeComment(const QString &message) {
	const QString msg = message.trimmed();
	if (msg.isEmpty()) {
		return prefix;
	}
	return prefix + QLatin1Char(' ') + msg;
}

AwayStatus::Display AwayStatus::display(const QString &comment) {
	Display result;
	if (!isAway(comment)) {
		return result;
	}

	result.showAwayIcon    = true;
	result.hideCommentIcon = true;

	const QString msg = message(comment);
	if (!msg.isEmpty()) {
		result.nameSuffix = QLatin1String(" [") + msg + QLatin1Char(']');
	}
	return result;
}

AwayStatus::Command AwayStatus::Command::setSelfMuteDeaf(bool mute, bool deaf) {
	Command cmd;
	cmd.type = Type::SetSelfMuteDeaf;
	cmd.mute = mute;
	cmd.deaf = deaf;
	return cmd;
}

AwayStatus::Command AwayStatus::Command::setComment(const QString &comment) {
	Command cmd;
	cmd.type    = Type::SetComment;
	cmd.comment = comment;
	return cmd;
}

bool AwayStatus::Command::operator==(const Command &other) const {
	if (type != other.type) {
		return false;
	}
	if (type == Type::SetSelfMuteDeaf) {
		return mute == other.mute && deaf == other.deaf;
	}
	return comment == other.comment;
}

bool AwayStatus::SavedState::operator==(const SavedState &other) const {
	return valid == other.valid && mute == other.mute && deaf == other.deaf;
}

AwayStatus::Commands AwayStatus::goAway(const QString &message, bool currentMute, bool currentDeaf) {
	if (m_away) {
		return {};
	}

	m_away        = true;
	m_saved.valid = true;
	m_saved.mute  = currentMute;
	m_saved.deaf  = currentDeaf;

	return { Command::setSelfMuteDeaf(true, true), Command::setComment(makeComment(message)) };
}

AwayStatus::Commands AwayStatus::comeBack() {
	if (!m_away) {
		return {};
	}

	m_away = false;

	const bool mute = m_saved.valid && m_saved.mute;
	const bool deaf = m_saved.valid && m_saved.deaf;
	return { Command::setSelfMuteDeaf(mute, deaf), Command::setComment(QString()) };
}

AwayStatus::Commands AwayStatus::selfMuteDeafChanged(bool mute, bool deaf) {
	if (!m_away || (mute && deaf)) {
		return {};
	}

	// The user unmuted or undeafened themselves: they are back, and keep what they just set.
	m_away = false;
	return { Command::setComment(QString()) };
}

AwayStatus::Commands AwayStatus::ownCommentChanged(const QString &comment) {
	const bool commentAway = isAway(comment);

	if (m_away && !commentAway) {
		// Someone else reset the comment. Leave the microphone alone.
		m_away = false;
	} else if (!m_away && commentAway) {
		// Reconnected while away.
		m_away = true;
	}
	return {};
}

void AwayStatus::disconnected() {
	m_away = false;
}
