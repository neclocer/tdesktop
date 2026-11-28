/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "data/components/streaks.h"

#include "apiwrap.h"
#include "data/data_session.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_session.h"
#include "storage/storage_account.h"

#include <QtCore/QBuffer>
#include <QtCore/QDataStream>

namespace Data {
namespace {

constexpr auto kPrefKey = "flame_streaks";
constexpr auto kVersion = quint32(1);
constexpr auto kOut = uchar(0x01);
constexpr auto kIn = uchar(0x02);
constexpr auto kBoth = uchar(kOut | kIn);
constexpr auto kRiskHour = 21;
constexpr auto kPageLimit = 100;
constexpr auto kMaxPages = 30;
constexpr auto kSaveDelay = crl::time(2000);
constexpr auto kSyncDelay = crl::time(400);
constexpr auto kTickDelay = 5 * 60 * crl::time(1000);

[[nodiscard]] int DayFromDate(TimeId date) {
	return int(QDateTime::fromSecsSinceEpoch(date).date().toJulianDay());
}

[[nodiscard]] int Today() {
	return int(QDate::currentDate().toJulianDay());
}

[[nodiscard]] bool Full(const base::flat_map<int, uchar> &days, int day) {
	const auto i = days.find(day);
	return (i != end(days)) && (i->second == kBoth);
}

[[nodiscard]] int RunEndingAt(const base::flat_map<int, uchar> &days, int day) {
	auto result = 0;
	while (Full(days, day - result)) {
		++result;
	}
	return result;
}

[[nodiscard]] int RunEnd(const base::flat_map<int, uchar> &days) {
	const auto today = Today();
	return Full(days, today) ? today : (today - 1);
}

} // namespace

Streaks::Streaks(not_null<Main::Session*> session)
: _session(session)
, _api(&session->mtp())
, _saveTimer([=] { save(); })
, _syncTimer([=] { syncNext(); })
, _tickTimer([=] { _updates.fire({}); }) {
	_tickTimer.callEach(kTickDelay);
}

Streaks::~Streaks() {
	if (_saveTimer.isActive()) {
		save();
	}
}

bool Streaks::Eligible(not_null<PeerData*> peer) {
	const auto user = peer->asUser();
	return user
		&& !user->isSelf()
		&& !user->isBot()
		&& !user->isServiceUser()
		&& !user->isNotificationsUser()
		&& !user->isRepliesChat()
		&& !user->isVerifyCodes()
		&& !user->isInaccessible();
}

void Streaks::registerItem(not_null<HistoryItem*> item) {
	const auto peer = item->history()->peer;
	if (!item->isHistoryEntry()
		|| item->isService()
		|| !Eligible(peer)) {
		return;
	}
	ensureLoaded();
	add(_entries[peer->id], item->date(), item->out());
}

StreakInfo Streaks::lookup(not_null<PeerData*> peer) {
	if (!Eligible(peer)) {
		return {};
	}
	ensureLoaded();
	auto &entry = _entries[peer->id];
	queueSync(peer->id, entry);

	const auto today = Today();
	const auto doneToday = Full(entry.days, today);
	const auto days = RunEndingAt(entry.days, doneToday ? today : today - 1);
	if (days > entry.record) {
		entry.record = days;
		_saveTimer.callOnce(kSaveDelay);
	}
	return {
		.days = days,
		.record = entry.record,
		.costume = entry.costume,
		.atRisk = (days > 0
			&& !doneToday
			&& QTime::currentTime().hour() >= kRiskHour),
	};
}

void Streaks::setCostume(not_null<PeerData*> peer, int index) {
	ensureLoaded();
	auto &entry = _entries[peer->id];
	if (entry.costume != index) {
		entry.costume = index;
		changed();
	}
}

rpl::producer<> Streaks::updates() const {
	return _updates.events();
}

void Streaks::ensureLoaded() {
	if (_loaded) {
		return;
	}
	_loaded = true;
	deserialize(_session->local().readPref<QByteArray>(kPrefKey));
}

void Streaks::add(Entry &entry, TimeId date, bool out) {
	if (date <= 0) {
		return;
	}
	auto &bits = entry.days[DayFromDate(date)];
	const auto now = uchar(bits | (out ? kOut : kIn));
	if (bits != now) {
		bits = now;
		changed();
	}
}

void Streaks::changed() {
	if (!_saveTimer.isActive()) {
		_saveTimer.callOnce(kSaveDelay);
	}
}

void Streaks::save() {
	_saveTimer.cancel();
	_session->local().writePref<QByteArray>(kPrefKey, serialize());
	_updates.fire({});
}

QByteArray Streaks::serialize() {
	const auto today = Today();
	auto result = QByteArray();
	{
		auto buffer = QBuffer(&result);
		buffer.open(QIODevice::WriteOnly);
		auto stream = QDataStream(&buffer);
		stream.setVersion(QDataStream::Qt_5_1);
		stream << kVersion << quint32(_entries.size());
		for (auto &[peerId, entry] : _entries) {
			const auto end = RunEnd(entry.days);
			const auto run = RunEndingAt(entry.days, end);
			const auto cut = std::min(today - 1, end - run + 1);
			entry.days.erase(
				entry.days.begin(),
				entry.days.lower_bound(cut));

			stream
				<< quint64(peerId.value)
				<< qint32(entry.record)
				<< qint32(entry.costume)
				<< quint32(entry.days.size());
			for (const auto &[day, bits] : entry.days) {
				stream << qint32(day) << quint8(bits);
			}
		}
	}
	return result;
}

void Streaks::deserialize(const QByteArray &serialized) {
	if (serialized.isEmpty()) {
		return;
	}
	auto stream = QDataStream(serialized);
	stream.setVersion(QDataStream::Qt_5_1);
	auto version = quint32();
	auto count = quint32();
	stream >> version >> count;
	if (version != kVersion) {
		return;
	}
	for (auto i = quint32(); i != count; ++i) {
		auto peerId = quint64();
		auto record = qint32();
		auto costume = qint32();
		auto daysCount = quint32();
		stream >> peerId >> record >> costume >> daysCount;
		if (stream.status() != QDataStream::Ok) {
			return;
		}
		auto &entry = _entries[PeerId(peerId)];
		entry.record = record;
		entry.costume = costume;
		for (auto j = quint32(); j != daysCount; ++j) {
			auto day = qint32();
			auto bits = quint8();
			stream >> day >> bits;
			entry.days[day] = bits;
		}
		if (stream.status() != QDataStream::Ok) {
			return;
		}
	}
}

void Streaks::queueSync(PeerId peerId, Entry &entry) {
	if (entry.synced || entry.queued) {
		return;
	}
	entry.queued = true;
	_syncQueue.push_back(peerId);
	if (!_syncing && !_syncTimer.isActive()) {
		_syncTimer.callOnce(kSyncDelay);
	}
}

void Streaks::syncNext() {
	while (!_syncQueue.empty()) {
		const auto peerId = _syncQueue.front();
		_syncQueue.pop_front();
		if (_session->data().peerLoaded(peerId)) {
			_syncing = peerId;
			_syncKnownFull.clear();
			for (const auto &[day, bits] : _entries[peerId].days) {
				if (bits == kBoth) {
					_syncKnownFull.emplace(day);
				}
			}
			requestPage(peerId, 0, 0);
			return;
		}
		_entries[peerId].queued = false;
	}
}

void Streaks::requestPage(PeerId peerId, MsgId offsetId, int page) {
	const auto peer = _session->data().peerLoaded(peerId);
	const auto finish = [=] {
		auto &entry = _entries[peerId];
		entry.synced = true;
		entry.queued = false;
		_syncing = 0;
		changed();
		_syncTimer.callOnce(kSyncDelay);
	};
	if (!peer) {
		finish();
		return;
	}
	_api.request(MTPmessages_GetHistory(
		peer->input(),
		MTP_int(offsetId.bare),
		MTP_int(0), // offset_date
		MTP_int(0), // add_offset
		MTP_int(kPageLimit),
		MTP_int(0), // max_id
		MTP_int(0), // min_id
		MTP_long(0) // hash
	)).done([=](const MTPmessages_Messages &result) {
		auto &entry = _entries[peerId];
		auto minId = MsgId();
		auto oldestDay = 0;
		auto received = 0;
		const auto handle = [&](const QVector<MTPMessage> &list) {
			for (const auto &message : list) {
				++received;
				message.match([&](const MTPDmessage &data) {
					add(entry, data.vdate().v, data.is_out());
					const auto day = DayFromDate(data.vdate().v);
					if (!oldestDay || day < oldestDay) {
						oldestDay = day;
					}
					if (!minId || MsgId(data.vid().v) < minId) {
						minId = data.vid().v;
					}
				}, [&](const auto &data) {
					if (!minId || MsgId(data.vid().v) < minId) {
						minId = data.vid().v;
					}
				});
			}
		};
		result.match([](const MTPDmessages_messagesNotModified &) {
		}, [&](const auto &data) {
			handle(data.vmessages().v);
		});

		const auto end = RunEnd(entry.days);
		const auto runStart = end - RunEndingAt(entry.days, end) + 1;
		const auto reachedKnown = oldestDay
			&& (oldestDay < Today() - 1)
			&& _syncKnownFull.contains(oldestDay);
		const auto more = (received >= kPageLimit)
			&& minId
			&& oldestDay
			&& (page + 1 < kMaxPages)
			&& !reachedKnown
			&& (runStart <= oldestDay);
		if (more) {
			requestPage(peerId, minId, page + 1);
		} else {
			finish();
		}
	}).fail([=] {
		finish();
	}).send();
}

} // namespace Data
