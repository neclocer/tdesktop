/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "base/timer.h"
#include "mtproto/sender.h"

#include <deque>

class HistoryItem;
class PeerData;

namespace Main {
class Session;
} // namespace Main

namespace Data {

struct StreakInfo {
	int days = 0;
	int record = 0;
	int costume = 0;
	bool atRisk = false;
};

class Streaks final {
public:
	explicit Streaks(not_null<Main::Session*> session);
	~Streaks();

	[[nodiscard]] static bool Eligible(not_null<PeerData*> peer);

	void registerItem(not_null<HistoryItem*> item);
	[[nodiscard]] StreakInfo lookup(not_null<PeerData*> peer);
	void setCostume(not_null<PeerData*> peer, int index);

	[[nodiscard]] rpl::producer<> updates() const;

private:
	struct Entry {
		base::flat_map<int, uchar> days;
		int record = 0;
		int costume = 0;
		bool synced = false;
		bool queued = false;
	};

	void ensureLoaded();
	void add(Entry &entry, TimeId date, bool out);
	void changed();
	void save();
	[[nodiscard]] QByteArray serialize();
	void deserialize(const QByteArray &serialized);

	void queueSync(PeerId peerId, Entry &entry);
	void syncNext();
	void requestPage(PeerId peerId, MsgId offsetId, int page);

	const not_null<Main::Session*> _session;
	MTP::Sender _api;

	base::flat_map<PeerId, Entry> _entries;
	bool _loaded = false;

	std::deque<PeerId> _syncQueue;
	PeerId _syncing = 0;
	base::flat_set<int> _syncKnownFull;

	base::Timer _saveTimer;
	base::Timer _syncTimer;
	base::Timer _tickTimer;
	rpl::event_stream<> _updates;

};

} // namespace Data
